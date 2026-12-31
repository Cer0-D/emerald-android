package com.cer0.emerald;

import android.app.Activity;
import android.app.Presentation;
import android.content.Context;
import android.hardware.display.DisplayManager;
import android.os.Bundle;
import android.util.Log;
import android.view.Display;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;

/**
 * Hosts the two screens: the top (game) screen is this activity's SurfaceView on
 * the default display; the bottom (touch UI) screen is a Presentation on the
 * Thor's second display. Both surfaces go to native code, which owns one EGL
 * context and draws them from its own thread.
 */
public class MainActivity extends Activity {
    static final String TAG = "Emerald";
    // The boot library (android_port/boot/emerald_boot.c) loads one
    // language's game library, libemerald_<code>.so, below 4 GiB on request
    // (nativeLoadGame), and that one registers the methods below.
    static { System.loadLibrary("emeraldboot"); }

    static native boolean nativeLoadGame(String code);

    // topW x topH: the window the top screen is shown in, whose shape picks
    // the game's width (AndroidVideo_ChooseWidth).
    static native void nativeInit(String filesDir, String romfsDir, int topW, int topH);
    static native void nativeSurface(int screen, Object surface); // surface null = gone
    static native void nativeKey(int keyCode, boolean down);
    static native void nativeAxis(float x, float y);
    static native void nativeTouch(int action, float x, float y, int w, int h);
    static native void nativePause(boolean paused);
    // No second display: the bottom screen is a window on the top one,
    // shown with START, and its touches come from the top (nativeTouchTop).
    static native void nativeSetSingleScreen(boolean single);
    // The bottom display's size, which its menus are laid out for; forced
    // (development): as if it were w x h (AndroidVideo_BottomDisplay).
    static native void nativeBottomDisplay(int w, int h, boolean forced);
    static native void nativeTouchTop(int action, float x, float y, int w, int h);
    static native void nativeCapture();
    static native void nativeMenu(String name);

    public static final int SCREEN_TOP = 0, SCREEN_BOTTOM = 1;

    private BottomPresentation mBottom;
    private TouchControls mControls;

    /* A gamepad or joystick (the Thor's own buttons are one), not a keyboard. */
    static boolean controllerConnected() {
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice d = InputDevice.getDevice(id);
            if (d == null || d.isVirtual()) continue;
            int s = d.getSources();
            if ((s & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
                    || (s & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK)
                return true;
        }
        return false;
    }

    /*
     * The on-screen controls follow what the player uses. A controller
     * connected or disconnected decides first (shown while there is none);
     * then a touch on the top screen shows them, and a controller's button,
     * d-pad or stick hides them, whatever was detected. Some phones list a
     * part of their own as a gamepad (a fingerprint reader, a key-mapping
     * service's virtual pad), so only the standard buttons count, from a
     * device that calls itself a controller.
     */
    private boolean mControlsShown;

    private void setControlsShown(boolean show, String why) {
        if (mControls == null || show == mControlsShown) return;
        mControlsShown = show;
        if (!show) mControls.releaseAll();
        mControls.setVisibility(show ? View.VISIBLE : View.GONE);
        Log.i(TAG, "on-screen controls " + (show ? "shown" : "hidden") + " (" + why + ")");
    }

    private void updateControls() {
        boolean pad = controllerConnected();
        setControlsShown(!pad, pad ? "controller connected" : "no controller");
    }

    /* Every input device, for a report from a phone we do not have. */
    static void logInputDevices() {
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice d = InputDevice.getDevice(id);
            if (d == null) continue;
            Log.i(TAG, "input device " + id + " '" + d.getName() + "' sources 0x"
                    + Integer.toHexString(d.getSources()) + (d.isVirtual() ? " virtual" : "")
                    + (d.isExternal() ? " external" : ""));
        }
    }

    private static boolean fromController(InputDevice d, int source) {
        if (d == null || d.isVirtual()) return false;
        int s = d.getSources() | source;
        return (s & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
                || (s & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK;
    }

    private static boolean standardButton(int k) {
        switch (k) {
            case KeyEvent.KEYCODE_BUTTON_A: case KeyEvent.KEYCODE_BUTTON_B:
            case KeyEvent.KEYCODE_BUTTON_X: case KeyEvent.KEYCODE_BUTTON_Y:
            case KeyEvent.KEYCODE_BUTTON_L1: case KeyEvent.KEYCODE_BUTTON_R1:
            case KeyEvent.KEYCODE_BUTTON_L2: case KeyEvent.KEYCODE_BUTTON_R2:
            case KeyEvent.KEYCODE_BUTTON_THUMBL: case KeyEvent.KEYCODE_BUTTON_THUMBR:
            case KeyEvent.KEYCODE_BUTTON_START: case KeyEvent.KEYCODE_BUTTON_SELECT:
            case KeyEvent.KEYCODE_DPAD_UP: case KeyEvent.KEYCODE_DPAD_DOWN:
            case KeyEvent.KEYCODE_DPAD_LEFT: case KeyEvent.KEYCODE_DPAD_RIGHT:
            case KeyEvent.KEYCODE_DPAD_CENTER:
                return true;
        }
        return false;
    }

    /* The game runs (nativeInit): until then the first-boot setup has the
     * screen (Setup), and nothing native is touched but the library. */
    private boolean mStarted;
    // Development: `--ez single true` plays as on a phone with one screen,
    // the second display left unused.
    private boolean mForceSingle;
    private Setup mSetup;
    private boolean mResumed;
    static final int REQUEST_ROM = 1;

    final class ScreenCallback implements SurfaceHolder.Callback {
        final int screen;
        ScreenCallback(int s) { screen = s; }
        @Override public void surfaceCreated(SurfaceHolder h) {}
        @Override public void surfaceChanged(SurfaceHolder h, int f, int w, int hh) {
            Log.i(TAG, "surface " + screen + " " + w + "x" + hh);
            nativeSurface(screen, h.getSurface());
        }
        @Override public void surfaceDestroyed(SurfaceHolder h) { nativeSurface(screen, null); }
    }

    final class BottomPresentation extends Presentation {
        BottomPresentation(Context c, Display d) { super(c, d); }
        @Override protected void onCreate(Bundle b) {
            super.onCreate(b);
            SurfaceView v = new SurfaceView(getContext());
            v.getHolder().addCallback(new ScreenCallback(SCREEN_BOTTOM));
            v.setOnTouchListener((view, e) -> {
                int a = e.getActionMasked();
                nativeTouch(a, e.getX(), e.getY(), view.getWidth(), view.getHeight());
                return true;
            });
            setContentView(v);
            hideBars(getWindow().getDecorView());
        }
        // Buttons pressed while the presentation has focus still drive the game.
        @Override public boolean dispatchKeyEvent(KeyEvent e) {
            return MainActivity.this.handleKey(e) || super.dispatchKeyEvent(e);
        }
        @Override public boolean dispatchGenericMotionEvent(MotionEvent e) {
            return MainActivity.this.handleMotion(e) || super.dispatchGenericMotionEvent(e);
        }
    }

    static void hideBars(View v) {
        WindowInsetsController c = v.getWindowInsetsController();
        if (c != null) {
            c.hide(WindowInsets.Type.systemBars());
            c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
        }
    }

    static java.io.File filesDir(Context c) {
        java.io.File dir = c.getExternalFilesDir(null);
        return dir != null ? dir : c.getFilesDir();
    }

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        // The whole display, a camera hole's edge too: the top picture is
        // centred on the screen, not on what is left beside the hole (the
        // Flip7's 109px strip), and a hole falls in its bars when it has any.
        android.view.WindowManager.LayoutParams lp = getWindow().getAttributes();
        lp.layoutInDisplayCutoutMode =
                android.view.WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS;
        getWindow().setAttributes(lp);
        getWindow().setDecorFitsSystemWindows(false);
        hideBars(getWindow().getDecorView());
        getWindow().addFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        // Local wireless play's radio (Bluetooth LE) asks through this activity.
        LocalBluetooth.attach(this);
        // Updates from the app's GitHub releases (Updater).
        Updater.attach(this);
        /*
         * The APK carries every supported language (Languages); each plays
         * from its own root. The one played last starts at once when its data
         * pack was built for this APK; otherwise the setup screen asks for a
         * ROM, and the ROM's language is the one built and played (Setup).
         * A development install takes its ROMs from <files>/roms/ instead,
         * the one named by `--es rom NAME` first (tools/dev_rom.sh).
         */
        Languages.migrate(this);
        String code = Languages.active(this);
        String devRom = Languages.isDev(this) ? getIntent().getStringExtra("rom") : null;
        if (devRom == null && Languages.carries(this, code) && Languages.packReady(this, code)) {
            startGame(code);
            return;
        }
        mSetup = new Setup(this);
        mSetup.show();
        if (Languages.isDev(this))
            mSetup.devRom(devRom, Languages.carries(this, code) ? code : null);
        else if (Languages.carries(this, code))
            mSetup.autoRom(code);
    }

    /* A language's game: its library loaded, its engine files extracted,
     * and its root - engine/ (romfs:/) and sdmc/ (save, settings, log, data
     * pack, follower files), in the app's external files dir: reachable over
     * adb, removed with the app - handed to it. */
    void startGame(String code) {
        if (mStarted) return;
        if (!nativeLoadGame(code)) {
            // Another language's library is in this process: a fresh process
            // for this one. Once - a library that does not load at all says so.
            if (!getIntent().getBooleanExtra("restarted", false)) {
                Log.w(TAG, "restarting for " + code);
                restart();
                return;
            }
            android.widget.TextView t = new android.widget.TextView(this);
            t.setText("The game library for \"" + code + "\" did not load (see logcat).");
            t.setTextSize(20);
            setContentView(t);
            return;
        }
        try {
            Setup.extractEngine(this, code);
        } catch (java.io.IOException e) {
            Log.e(TAG, "engine files", e);
        }
        // The follower Pokémon's sprites and texts, downloaded in the
        // background until they are all there (FollowerFetcher).
        FollowerFetcher.start(this, code);
        mStarted = true;
        mSetup = null;
        Log.i(TAG, "playing " + code);
        android.graphics.Rect bounds = getWindowManager().getCurrentWindowMetrics().getBounds();
        int topW = bounds.width(), topH = bounds.height();
        Log.i(TAG, "top window " + topW + "x" + topH);
        // Development: `--ei width N` plays as if the window asked for N
        // columns (a multiple of 8), e.g. the Thor's 432 on another device.
        int forced = Languages.isDev(this) ? getIntent().getIntExtra("width", 0) : 0;
        mForceSingle = Languages.isDev(this) && getIntent().getBooleanExtra("single", false);
        if (forced > 0) { topW = forced * 4; topH = 960; }
        Display bottom = bottomDisplay();
        if (bottom != null) {
            android.graphics.Point size = new android.graphics.Point();
            bottom.getRealSize(size);
            nativeBottomDisplay(size.x, size.y, false);
        }
        forceBottom(getIntent());
        nativeSetSingleScreen(bottom == null);
        nativeInit(Languages.root(this, code).getAbsolutePath(), Setup.ENGINE_DIR, topW, topH);
        handleIntent(getIntent());
        SurfaceView top = new SurfaceView(this);
        top.getHolder().addCallback(new ScreenCallback(SCREEN_TOP));
        // Touches the on-screen controls do not take (or all of them, with a
        // controller connected): the bottom screen's window's, if it is up.
        top.setOnTouchListener((view, e) -> {
            if (e.getActionMasked() == MotionEvent.ACTION_DOWN) setControlsShown(true, "screen touched");
            nativeTouchTop(e.getActionMasked(), e.getX(), e.getY(), view.getWidth(), view.getHeight());
            return true;
        });
        android.widget.FrameLayout frame = new android.widget.FrameLayout(this);
        frame.addView(top);
        mControls = new TouchControls(this);
        frame.addView(mControls);
        setContentView(frame);
        // On-screen buttons while no controller is connected.
        android.hardware.input.InputManager im =
                (android.hardware.input.InputManager) getSystemService(INPUT_SERVICE);
        im.registerInputDeviceListener(new android.hardware.input.InputManager.InputDeviceListener() {
            @Override public void onInputDeviceAdded(int id) { updateControls(); }
            @Override public void onInputDeviceRemoved(int id) { updateControls(); }
            // A device's details changing (a battery level, a key layout)
            // is no reason to undo what the player chose by touch.
            @Override public void onInputDeviceChanged(int id) {}
        }, null);
        logInputDevices();
        mControlsShown = true; // as the view starts
        updateControls();
        hideBars(getWindow().getDecorView());
        if (mResumed) {
            showBottom();
            nativePause(false);
        }
        Updater.checkAtBoot(new java.io.File(Languages.root(this, code), "sdmc/3ds/emerald3ds/settings.txt"));
    }

    /* This activity again in a new process (language.txt says which). */
    private void restart() {
        android.content.Intent i = new android.content.Intent(this, MainActivity.class);
        i.putExtra("restarted", true);
        android.app.PendingIntent p = android.app.PendingIntent.getActivity(this, 0, i,
                android.app.PendingIntent.FLAG_IMMUTABLE | android.app.PendingIntent.FLAG_CANCEL_CURRENT);
        android.app.AlarmManager am = (android.app.AlarmManager) getSystemService(ALARM_SERVICE);
        am.set(android.app.AlarmManager.RTC, System.currentTimeMillis() + 300, p);
        finishAffinity();
        android.os.Process.killProcess(android.os.Process.myPid());
    }

    @Override protected void onActivityResult(int request, int result, android.content.Intent data) {
        super.onActivityResult(request, result, data);
        if (request == REQUEST_ROM && mSetup != null)
            mSetup.onRom(result == RESULT_OK && data != null ? data.getData() : null);
        if (request == LocalBluetooth.REQUEST_ENABLE)
            LocalBluetooth.answered(request, result == RESULT_OK);
    }

    @Override public void onRequestPermissionsResult(int request, String[] permissions, int[] results) {
        super.onRequestPermissionsResult(request, permissions, results);
        // Whether they were granted, LocalBluetooth.start asks Android itself;
        // here only that the player answered (none, when the question was
        // cancelled).
        if (request == LocalBluetooth.REQUEST_PERMISSIONS)
            LocalBluetooth.answered(request, results.length > 0);
    }

    // Debug: `am start -n com.cer0.emerald.dev/com.cer0.emerald.MainActivity --ez capture true`
    // writes both screens to <external files>/capture_{top,bottom}.raw.
    private void handleIntent(android.content.Intent i) {
        if (mStarted && i != null && i.getBooleanExtra("capture", false)) nativeCapture();
        // Development: `--es menu NAME` opens a menu where the player stands
        // (3ds_bottom_devmenu.inc has the names).
        String menu = mStarted && i != null && Languages.isDev(this) ? i.getStringExtra("menu") : null;
        if (menu != null) nativeMenu(menu);
        forceBottom(i);
    }

    /* Development: `--es bottom 1280x960` lays the bottom screen out as on a
     * display of that size (or shape: 4x3), whole inside this one with black
     * bars; at launch or while playing, `--es bottom off` to go back. */
    private void forceBottom(android.content.Intent i) {
        String s = mStarted && i != null && Languages.isDev(this) ? i.getStringExtra("bottom") : null;
        if (s == null) return;
        java.util.regex.Matcher m = java.util.regex.Pattern.compile("(\\d{1,5})[x:](\\d{1,5})").matcher(s);
        boolean size = m.matches();
        nativeBottomDisplay(size ? Integer.parseInt(m.group(1)) : 0, size ? Integer.parseInt(m.group(2)) : 0, true);
        Log.i(TAG, "bottom screen as " + (size ? s : "the display's own"));
    }

    @Override protected void onNewIntent(android.content.Intent i) {
        super.onNewIntent(i);
        handleIntent(i);
    }

    /* A second display for the bottom screen (the Thor's), or null. */
    private Display bottomDisplay() {
        if (mForceSingle) return null;
        DisplayManager dm = (DisplayManager) getSystemService(DISPLAY_SERVICE);
        Display[] ds = dm.getDisplays(DisplayManager.DISPLAY_CATEGORY_PRESENTATION);
        return ds.length > 0 ? ds[0] : null;
    }

    private void showBottom() {
        if (mBottom != null) return;
        Display d = bottomDisplay();
        nativeSetSingleScreen(d == null);
        if (d == null) { Log.w(TAG, "no second display: single screen"); return; }
        Log.i(TAG, "bottom display " + d.getDisplayId() + " " + d.getName());
        mBottom = new BottomPresentation(this, d);
        mBottom.show();
    }

    @Override protected void onResume() {
        super.onResume();
        mResumed = true;
        Updater.resumed(true);
        if (!mStarted) return;
        showBottom();
        nativePause(false);
    }

    @Override protected void onPause() {
        mResumed = false;
        Updater.resumed(false);
        if (mControls != null) mControls.releaseAll();
        if (mStarted) nativePause(true);
        super.onPause();
    }

    @Override protected void onDestroy() {
        if (mBottom != null) { mBottom.dismiss(); mBottom = null; }
        super.onDestroy();
    }

    boolean handleKey(KeyEvent e) {
        if (!mStarted) return false;
        int a = e.getAction();
        if (a != KeyEvent.ACTION_DOWN && a != KeyEvent.ACTION_UP) return false;
        int k = e.getKeyCode();
        if (k == KeyEvent.KEYCODE_VOLUME_UP || k == KeyEvent.KEYCODE_VOLUME_DOWN) return false;
        if (k == KeyEvent.KEYCODE_BACK && (e.getSource() & InputDevice.SOURCE_GAMEPAD) == 0) {
            // keep the system back from closing the app; map to B
            k = KeyEvent.KEYCODE_BUTTON_B;
        }
        if (a == KeyEvent.ACTION_DOWN && standardButton(e.getKeyCode())
                && fromController(e.getDevice(), e.getSource()))
            setControlsShown(false, "controller used");
        if (e.getRepeatCount() == 0) nativeKey(k, a == KeyEvent.ACTION_DOWN);
        return true;
    }

    boolean handleMotion(MotionEvent e) {
        if (!mStarted) return false;
        if ((e.getSource() & InputDevice.SOURCE_JOYSTICK) == 0) return false;
        if (e.getAction() != MotionEvent.ACTION_MOVE) return false;
        float x = e.getAxisValue(MotionEvent.AXIS_X), y = e.getAxisValue(MotionEvent.AXIS_Y);
        float hx = e.getAxisValue(MotionEvent.AXIS_HAT_X), hy = e.getAxisValue(MotionEvent.AXIS_HAT_Y);
        if (Math.abs(hx) > Math.abs(x)) x = hx;
        if (Math.abs(hy) > Math.abs(y)) y = hy;
        // A stick pushed well over, or the d-pad as a hat: the player's.
        if ((Math.abs(x) > 0.5f || Math.abs(y) > 0.5f) && fromController(e.getDevice(), e.getSource()))
            setControlsShown(false, "controller used");
        nativeAxis(x, y);
        return true;
    }

    @Override public boolean dispatchKeyEvent(KeyEvent e) {
        return handleKey(e) || super.dispatchKeyEvent(e);
    }

    @Override public boolean dispatchGenericMotionEvent(MotionEvent e) {
        return handleMotion(e) || super.dispatchGenericMotionEvent(e);
    }
}
