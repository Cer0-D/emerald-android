package com.cer0.emerald;

import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.PackageInfo;
import android.content.pm.PackageInstaller;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.net.URLConnection;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;

/**
 * Updates: the newest release on the app's GitHub releases page, looked at
 * as the game starts and from OPTIONS > SYSTEM. A newer one is offered in the
 * bottom screen's window (android_update.c, 3ds_bottom_update.inc); YES
 * downloads its APK, with the window's bar following, and hands it to
 * Android's installer, which asks the player to confirm - and, the first
 * time, to let this app install apps at all.
 *
 * The download must be this app's own package (Android also insists on the
 * same signing key); with GitHub's SHA-256 digest of the asset, it must match.
 *
 * A development install (debuggable) looks only when asked to, with
 * `--es update_source URL` (a releases/latest JSON, file:// too, or the JSON
 * itself) and `--es update_version X` (the version it says it is).
 */
final class Updater {
    static final String TAG = "Emerald";
    static final String RELEASES = "https://api.github.com/repos/Cer0-D/emerald-android/releases/latest";
    static final String TAG_PREFIX = "android-v";
    static final String ACTION_INSTALLED = "com.cer0.emerald.UPDATE_INSTALLED";

    // android_update.h's states, failures and choices.
    static final int NONE = 0, CHECKING = 1, OFFER = 2, LATEST = 3, FAILED = 4, DOWNLOADING = 5, INSTALLING = 6;
    static final int FAIL_NETWORK = 0, FAIL_DOWNLOAD = 1, FAIL_INSTALL = 2, FAIL_OTHER_APP = 3;
    static final int CHOOSE_NO = 0, CHOOSE_YES = 1;

    static native void nativeState(int state, int detail, long done, long total, String version, String current);

    private static MainActivity sActivity;
    private static final Handler sMain = new Handler(Looper.getMainLooper());
    private static final Object sLock = new Object();
    private static int sState = NONE;
    private static int sGeneration;          // a check or download superseded is not shown
    private static volatile boolean sCancel;
    private static boolean sBootChecked, sReceiver;
    private static String sSource = RELEASES, sCurrent = "0";
    private static boolean sEnabledAtStart = true;
    // The release offered.
    private static String sVersion, sUrl, sDigest;
    private static long sSize;
    // The installer's confirmation, while the game is not in front: Android
    // does not let an app in the background open it, so it waits for
    // MainActivity.onResume (resumed()).
    private static Intent sConfirm;
    private static boolean sResumed;

    static void attach(MainActivity a) {
        sActivity = a;
        try {
            PackageInfo p = a.getPackageManager().getPackageInfo(a.getPackageName(), 0);
            sCurrent = p.versionName != null ? p.versionName : "0";
        } catch (Exception e) {
            Log.w(TAG, "update: no version", e);
        }
        if (Languages.isDev(a)) {
            Intent i = a.getIntent();
            String source = i.getStringExtra("update_source");
            String version = i.getStringExtra("update_version");
            sEnabledAtStart = source != null;
            if (source != null) sSource = source;
            if (version != null) sCurrent = version;
        }
        // The APK of an update installed (or given up) is not kept.
        new Thread(() -> {
            File f = apkFile(a), part = new File(f.getPath() + ".part");
            if (f.exists() && f.delete()) Log.i(TAG, "update: last update's APK removed");
            if (part.exists()) part.delete();
        }, "update-clean").start();
        if (!sReceiver) {
            IntentFilter f = new IntentFilter(ACTION_INSTALLED);
            a.getApplicationContext().registerReceiver(new InstallReceiver(), f, Context.RECEIVER_NOT_EXPORTED);
            sReceiver = true;
        }
    }

    /* MainActivity's onResume and onPause: the game in front or not. */
    static void resumed(boolean resumed) {
        sResumed = resumed;
        if (resumed && sConfirm != null && sActivity != null) {
            Intent confirm = sConfirm;
            sConfirm = null;
            Log.i(TAG, "update: the game is back, the installer asks the player");
            sActivity.startActivity(confirm);
        }
    }

    // ── What the window shows ────────────────────────────────────────────

    private static void show(int state, int detail, long done, long total) {
        synchronized (sLock) {
            sState = state;
        }
        try {
            nativeState(state, detail, done, total, sVersion, sCurrent);
        } catch (UnsatisfiedLinkError e) {
            Log.w(TAG, "update: no game library yet");
        }
    }

    // ── Looking ──────────────────────────────────────────────────────────

    /* Once a run, a few seconds after the game started (the title screen
     * up): a newer release offered, nothing said otherwise. Not with
     * OPTIONS > SYSTEM > CHECK AT START off (update_auto=0 in settings.txt). */
    static void checkAtBoot(File settings) {
        if (sBootChecked || !sEnabledAtStart) return;
        sBootChecked = true;
        if (!autoCheck(settings)) {
            Log.i(TAG, "update: not looked for at start (CHECK AT START is off)");
            return;
        }
        sMain.postDelayed(() -> check(false), 4000);
    }

    private static boolean autoCheck(File settings) {
        try (java.io.BufferedReader r = new java.io.BufferedReader(new java.io.FileReader(settings))) {
            for (String line; (line = r.readLine()) != null; )
                if (line.trim().equals("update_auto=0")) return false;
        } catch (IOException e) {
            // No settings yet: the default, on.
        }
        return true;
    }

    /* OPTIONS > SYSTEM > CHECK FOR UPDATES (the game thread). */
    static void checkNow() {
        sMain.post(() -> check(true));
    }

    private static void check(boolean asked) {
        final int generation;
        synchronized (sLock) {
            if (sState == DOWNLOADING || sState == INSTALLING) {
                if (asked) show(sState, 0, 0, 0);
                return;
            }
            generation = ++sGeneration;
        }
        if (asked) show(CHECKING, 0, 0, 0);
        new Thread(() -> {
            try {
                String json = sSource.startsWith("{") ? sSource : new String(get(sSource), StandardCharsets.UTF_8);
                JSONObject release = new JSONObject(json);
                String tag = release.getString("tag_name");
                String version = tag.startsWith(TAG_PREFIX) ? tag.substring(TAG_PREFIX.length()) : tag;
                JSONArray assets = release.optJSONArray("assets");
                String url = null, digest = null;
                long size = 0;
                for (int i = 0; assets != null && i < assets.length(); i++) {
                    JSONObject a = assets.getJSONObject(i);
                    String name = a.optString("name");
                    // emerald-android-<version>.apk, as releases name it; the
                    // build's own name, emerald-android.apk, too.
                    if (name.startsWith("emerald-android") && name.endsWith(".apk")) {
                        url = a.getString("browser_download_url");
                        digest = a.optString("digest", null);
                        size = a.optLong("size", 0);
                        break;
                    }
                }
                boolean newer = url != null && compare(version, sCurrent) > 0;
                Log.i(TAG, "update: latest release " + version + ", this is " + sCurrent
                        + (newer ? ": offered" : url == null ? ": no APK in it" : ": nothing newer"));
                synchronized (sLock) {
                    if (generation != sGeneration) return;
                    if (newer) {
                        sVersion = version;
                        sUrl = url;
                        sDigest = digest;
                        sSize = size;
                    }
                }
                if (newer) show(OFFER, 0, 0, 0);
                else if (asked) show(LATEST, 0, 0, 0);
            } catch (Exception e) {
                Log.w(TAG, "update: check failed", e);
                synchronized (sLock) {
                    if (generation != sGeneration) return;
                }
                if (asked) show(FAILED, FAIL_NETWORK, 0, 0);
            }
        }, "update-check").start();
    }

    /* Versions as numbers, part by part: 0.6.10.0 is after 0.6.9.0. */
    static int compare(String a, String b) {
        String[] x = a.split("\\."), y = b.split("\\.");
        for (int i = 0; i < Math.max(x.length, y.length); i++) {
            long p = i < x.length ? number(x[i]) : 0, q = i < y.length ? number(y[i]) : 0;
            if (p != q) return p < q ? -1 : 1;
        }
        return 0;
    }

    private static long number(String s) {
        int end = 0;
        while (end < s.length() && Character.isDigit(s.charAt(end))) end++;
        try {
            return end == 0 ? 0 : Long.parseLong(s.substring(0, end));
        } catch (NumberFormatException e) {
            return 0;
        }
    }

    private static URLConnection open(String url) throws IOException {
        URLConnection c = new URL(url).openConnection();
        c.setConnectTimeout(15000);
        c.setReadTimeout(30000);
        c.setRequestProperty("User-Agent", "Emerald-for-Android");
        if (c instanceof HttpURLConnection) {
            c.setRequestProperty("Accept", "application/vnd.github+json");
            int code = ((HttpURLConnection) c).getResponseCode();
            if (code != 200) throw new IOException("HTTP " + code + " for " + url);
        }
        return c;
    }

    private static byte[] get(String url) throws IOException {
        try (InputStream in = open(url).getInputStream()) {
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            byte[] b = new byte[8192];
            for (int n; (n = in.read(b)) > 0; ) out.write(b, 0, n);
            return out.toByteArray();
        }
    }

    // ── The player's choice ──────────────────────────────────────────────

    /* From the window (the game thread). */
    static void choose(int choice) {
        sMain.post(() -> {
            int state;
            synchronized (sLock) { state = sState; }
            if (state == OFFER && choice == CHOOSE_YES) {
                download();
            } else if (state == DOWNLOADING) {
                sCancel = true;
            } else {
                synchronized (sLock) {
                    sGeneration++;   // a check under way says nothing
                }
                show(NONE, 0, 0, 0);
            }
        });
    }

    // ── Downloading ──────────────────────────────────────────────────────

    private static File apkFile(Context c) {
        File dir = c.getExternalCacheDir() != null ? c.getExternalCacheDir() : c.getCacheDir();
        return new File(dir, "update.apk");
    }

    private static void download() {
        final MainActivity a = sActivity;
        final String url, digest, version;
        final long size;
        synchronized (sLock) {
            url = sUrl;
            digest = sDigest;
            version = sVersion;
            size = sSize;
        }
        if (a == null || url == null) return;
        sCancel = false;
        show(DOWNLOADING, 0, 0, size);
        new Thread(() -> {
            File file = apkFile(a), part = new File(file.getPath() + ".part");
            try {
                URLConnection c = open(url);
                long total = c.getContentLengthLong() > 0 ? c.getContentLengthLong() : size;
                MessageDigest sha = MessageDigest.getInstance("SHA-256");
                long done = 0, shown = 0, shownAt = 0;
                try (InputStream in = c.getInputStream(); OutputStream out = new FileOutputStream(part)) {
                    byte[] b = new byte[65536];
                    for (int n; (n = in.read(b)) > 0; ) {
                        if (sCancel) break;
                        out.write(b, 0, n);
                        sha.update(b, 0, n);
                        done += n;
                        long now = System.currentTimeMillis();
                        if (now - shownAt > 100 || done - shown > (1 << 20)) {
                            show(DOWNLOADING, 0, done, total);
                            shown = done;
                            shownAt = now;
                        }
                    }
                }
                if (sCancel) {
                    Log.i(TAG, "update: download cancelled");
                    part.delete();
                    show(NONE, 0, 0, 0);
                    return;
                }
                show(DOWNLOADING, 0, done, total);
                if (digest != null && digest.startsWith("sha256:")
                        && !digest.substring(7).equalsIgnoreCase(hex(sha.digest()))) {
                    Log.w(TAG, "update: SHA-256 does not match GitHub's");
                    part.delete();
                    show(FAILED, FAIL_DOWNLOAD, 0, 0);
                    return;
                }
                if (!part.renameTo(file)) throw new IOException("rename " + part);
                PackageInfo p = a.getPackageManager().getPackageArchiveInfo(file.getPath(), 0);
                if (p == null || !a.getPackageName().equals(p.packageName)) {
                    Log.w(TAG, "update: the APK is " + (p == null ? "unreadable" : p.packageName));
                    show(FAILED, FAIL_OTHER_APP, 0, 0);
                    return;
                }
                Log.i(TAG, "update: " + version + " downloaded (" + done + " bytes), to the installer");
                install(a, file);
            } catch (Exception e) {
                Log.w(TAG, "update: download failed", e);
                part.delete();
                show(FAILED, FAIL_DOWNLOAD, 0, 0);
            }
        }, "update-download").start();
    }

    private static String hex(byte[] b) {
        StringBuilder s = new StringBuilder();
        for (byte x : b) s.append(String.format("%02x", x));
        return s.toString();
    }

    // ── Installing ───────────────────────────────────────────────────────

    private static void install(MainActivity a, File apk) throws IOException {
        PackageInstaller installer = a.getPackageManager().getPackageInstaller();
        PackageInstaller.SessionParams params =
                new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
        params.setAppPackageName(a.getPackageName());
        params.setSize(apk.length());
        // Android asks the player every time: installing closes the game, so
        // never without their word.
        int id = installer.createSession(params);
        boolean committed = false;
        try (PackageInstaller.Session session = installer.openSession(id)) {
            try (InputStream in = new FileInputStream(apk);
                 OutputStream out = session.openWrite("base.apk", 0, apk.length())) {
                byte[] b = new byte[65536];
                for (int n; (n = in.read(b)) > 0; ) out.write(b, 0, n);
                session.fsync(out);
            }
            Intent done = new Intent(ACTION_INSTALLED).setPackage(a.getPackageName());
            PendingIntent pi = PendingIntent.getBroadcast(a, id, done,
                    PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_MUTABLE);
            show(INSTALLING, 0, 0, 0);
            session.commit(pi.getIntentSender());
            committed = true;
        } finally {
            // A session that failed before it was handed over is not left behind.
            if (!committed) {
                try {
                    installer.abandonSession(id);
                } catch (Exception e) {
                    Log.w(TAG, "update: session not abandoned", e);
                }
            }
        }
    }

    /* The installer's word: its confirmation to show, or how it went. */
    static final class InstallReceiver extends BroadcastReceiver {
        @Override public void onReceive(Context c, Intent i) {
            int status = i.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
            if (status == PackageInstaller.STATUS_PENDING_USER_ACTION) {
                Intent confirm = Build.VERSION.SDK_INT >= 33
                        ? i.getParcelableExtra(Intent.EXTRA_INTENT, Intent.class)
                        : i.getParcelableExtra(Intent.EXTRA_INTENT);
                if (confirm != null && sActivity != null) {
                    // Its own task: the game's coming to the front again (its
                    // icon, a launcher) does not close it.
                    confirm.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
                    if (!sResumed) {
                        Log.i(TAG, "update: the installer's question waits for the game to be in front");
                        sConfirm = confirm;
                        return;
                    }
                    Log.i(TAG, "update: the installer asks the player");
                    sActivity.startActivity(confirm);
                    return;
                }
                status = PackageInstaller.STATUS_FAILURE;
            }
            if (status == PackageInstaller.STATUS_SUCCESS) {
                Log.i(TAG, "update: installed");
                show(NONE, 0, 0, 0);
                return;
            }
            Log.w(TAG, "update: not installed (" + status + ") "
                    + i.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE));
            show(FAILED, FAIL_INSTALL, 0, 0);
        }
    }
}
