#!/usr/bin/env bash
# The one Emerald for Android APK, every supported cartridge language in it:
#
#   android_port/tools/build.sh [--release] [--roms DIR] [--no-install]
#
# LANGS=en,fr,it,de,es narrows the languages (default: every supported one whose
# clean ROM is in DIR - default $EMERALD_ROMS or ~/Documents/gba_roms - found
# by SHA-1). A development build (the default) skips a language without its
# ROM, is debuggable, installs as com.cer0.emerald.dev ("Emerald Dev") and is
# installed with adb (ADB_SERIAL picks the device); its ROMs are pushed with
# tools/dev_rom.sh. --release needs every language, builds com.cer0.emerald
# and audits the APK against each ROM. The app picks the language from the
# player's ROM (Languages.java, Setup.java).
#
# Per language, the steps tools/build_release.py takes for the 3DS:
#  1. its tree: English is the development tree, build/upstream; another
#     language is bootstrapped and localized in build/release-<code>
#     (tools/bootstrap.py, reset when the patches or the pin change); both
#     get this checkout's 3ds_port/, builder/ and tools/;
#  2. the library and the staged romfs/ (android.mk lib romfs-data);
#  3. the engine files of that staging (staging.py engine)
#     -> assets/lang/<code>/engine;
#  4. the recipe (tools/gen_recipe.py) from the staging and the ROM, with the
#     original game's symbols (build/gba-elf for English, the localization's
#     reference for another language);
#  5. the voxel programs (tools/voxel_precompile.py) in the pinned Python
#     (upstream.lock [python]) through podman, or build/venv with VOXEL_LOCAL=1;
#  6. the recipe unpacked for the app (export_recipe.py) and rom.txt
#     -> assets/lang/<code>/builder.
# Steps 3-6 are skipped for a language whose library, staging, ROM and tools
# are what they were when they last ran (build/android-<mode>/stamps).
# The languages build side by side (all at once; PARALLEL=n caps it), each
# with its log in build/android-<mode>/logs/;
# their steps show on the console prefixed by their code.
# Then one APK (build_apk.sh) with every language's library and assets.
#
# The ROMs are read, never copied: into the container they go read-only.
set -euo pipefail

HERE="$(cd "$(dirname "$0")/.." && pwd)"
REPO="$(cd "$HERE/.." && pwd)"
MODE=dev
INSTALL=1
ROMS="${EMERALD_ROMS:-$HOME/Documents/gba_roms}"
while [[ $# -gt 0 ]]; do
    case "$1" in
        --release) MODE=release; INSTALL=0; shift ;;
        --roms) ROMS="${2:?--roms needs a directory}"; shift 2 ;;
        --no-install) INSTALL=0; shift ;;
        -h|--help) sed -n '2,32p' "$0"; exit 0 ;;
        *) echo "build: unknown argument: $1" >&2; exit 2 ;;
    esac
done

# The supported cartridges: code, clean ROM SHA-1, the name the app shows.
SUPPORTED=(en fr it de es)
declare -A SHA1=(
    [en]=f3ae088181bf583e55daf962a92bb46f4f1d07b7
    [fr]=ca666651374d89ca439007bed54d839eb7bd14d0
    [it]=1692db322400c3141c5de2db38469913ceb1f4d4
    [de]=61c2eb2b380b1a75f0c94b767a2d4c26cd7ce4e3
    [es]=fe1558a3dcb0360ab558969e09b690888b846dd9
)
declare -A LABEL=(
    [en]="Pokémon Emerald (USA, Europe)"
    [fr]="Pokémon Émeraude (France)"
    [it]="Pokémon Smeraldo (Italia)"
    [de]="Pokémon Smaragd (Deutschland)"
    [es]="Pokémon Esmeralda (España)"
)
declare -A STEM=([fr]=french [it]=italian [de]=german [es]=spanish)
declare -A FLAG=([fr]=--french-rom [it]=--italian-rom [de]=--german-rom [es]=--spanish-rom)
declare -A GAME=([fr]=BPEF [it]=BPEI [de]=BPED [es]=BPES)

OUT="$REPO/build/android-$MODE"
GBA_ELF="${GBA_ELF:-$REPO/build/gba-elf/pokeemerald/pokeemerald.elf}"
PY="${PYTHON:-$REPO/build/venv/bin/python}"
NDK_BIN="${NDK_BIN:-$(ls -d "${ANDROID_HOME:-$HOME/Android/Sdk}"/ndk/*/toolchains/llvm/prebuilt/*/bin 2>/dev/null | sort -V | tail -1)}"
NM="${NM:-$NDK_BIN/llvm-nm}"
JOBS="${JOBS:-$( (nproc 2>/dev/null || sysctl -n hw.ncpu) )}"
IMAGE="docker.io/library/$(sed -n 's/^image = "\(python:[^"]*\)"/\1/p' "$REPO/upstream.lock")"
PILLOW="$(sed -n 's/^pillow = "\([^"]*\)"/\1/p' "$REPO/upstream.lock")"
ADB=(adb ${ADB_SERIAL:+-s "$ADB_SERIAL"})
[[ -x "$NM" ]] || { echo "build: no nm tool at $NM (NM=...)" >&2; exit 1; }

export PYTHONUNBUFFERED=1
STEP=""
STEP_START=$SECONDS
# A step's line and its time when it ends: into the output, and from a
# language's job (whose output is its log) onto the console too (fd 3).
step() {
    local line
    if [[ -n "$STEP" ]]; then
        line="$(printf '   (%s: %s)' "$STEP" "$(elapsed $((SECONDS - STEP_START)))")"
        echo "$line"
        [[ -z "${CONSOLE:-}" ]] || echo "$line" >&3
    fi
    STEP="$1"
    STEP_START=$SECONDS
    if [[ -n "$1" ]]; then
        echo "== $1"
        [[ -z "${CONSOLE:-}" ]] || echo "== $1" >&3
    fi
}
elapsed() { printf '%dm%02ds' $(($1 / 60)) $(($1 % 60)); }

# The ROMs in $ROMS, by SHA-1.
declare -A ROM=()
if [[ -d "$ROMS" ]]; then
    while IFS= read -r -d '' f; do
        sum=$(sha1sum "$f" | cut -d' ' -f1)
        for code in "${SUPPORTED[@]}"; do
            [[ "$sum" == "${SHA1[$code]}" ]] && ROM[$code]="$(realpath "$f")"
        done
    done < <(find "$ROMS" -maxdepth 1 -type f -iname '*.gba' -print0)
fi
IFS=, read -r -a WANT <<< "${LANGS:-$(IFS=,; echo "${SUPPORTED[*]}")}"
CODES=()
for code in "${WANT[@]}"; do
    [[ -n "${SHA1[$code]:-}" ]] || { echo "build: unsupported language: $code (${SUPPORTED[*]})" >&2; exit 2; }
    if [[ -z "${ROM[$code]:-}" ]]; then
        [[ "$MODE" == dev ]] || { echo "build: no clean ${LABEL[$code]} ROM in $ROMS" >&2; exit 1; }
        echo "build: no ${LABEL[$code]} ROM in $ROMS: $code left out"
        continue
    fi
    CODES+=("$code")
done
[[ ${#CODES[@]} -gt 0 ]] || { echo "build: no language to build (ROMs in $ROMS?)" >&2; exit 1; }
# The languages build side by side, each in its own job: their trees, logs,
# stamps and outputs are their own, and most of a language's time is
# single-threaded Python (the voxel world's generators, the recipe, the voxel
# programs). All of them at once by default (PARALLEL=n caps it): measured
# with three at once, a language took ~600 MiB at its peak. The cores are
# shared out between the jobs running together.
MEM_FREE=$(( $(sed -n 's/^MemAvailable: *\([0-9]*\) kB/\1/p' /proc/meminfo 2>/dev/null || echo 0) / 1024 ))
PARALLEL="${PARALLEL:-${#CODES[@]}}"
(( PARALLEL >= 1 )) || PARALLEL=1
(( PARALLEL <= ${#CODES[@]} )) || PARALLEL=${#CODES[@]}
LANG_JOBS=$(( JOBS / PARALLEL ))
(( LANG_JOBS >= 2 )) || LANG_JOBS=2
# The voxel generators' own worker processes (the buildings' proofs, the
# relief's groups and mountain solves): each language its share of the cores,
# as make's -j, so that the languages together start no more workers than
# there are cores.
export VOXEL_JOBS="${VOXEL_JOBS:-$LANG_JOBS}"
# Upstream's own worker counts for the same generators (3ds_port/full.mk):
# the buildings' rooms and the relief's terraces.
export VOXEL_BUILDING_JOBS="${VOXEL_BUILDING_JOBS:-$VOXEL_JOBS}" VOXEL_TERRACE_JOBS="${VOXEL_TERRACE_JOBS:-$VOXEL_JOBS}"
# The other languages' relief is English's when everything it reads is
# (3ds_port/scripts/inherit_relief.py): with English in this run, theirs waits
# for English's tree, which says so in VOXEL_READY - this run's token once it
# is built, "failed" and the token if it is not - and is copied from it.
VOXEL_READY="$OUT/stamps/en.voxel"
VOXEL_TOKEN="$(date +%s%N)-$$"
echo "build: $MODE, languages ${CODES[*]}, $PARALLEL at once (${MEM_FREE} MiB free, make -j$LANG_JOBS each)"
mkdir -p "$OUT/stamps" "$OUT/logs"
# A language's stamp says what its files in assets/ were made from: written
# beside assets.new/ and kept only when that becomes assets/ (a build that
# fails elsewhere throws its files away, and must not leave them "made").
rm -rf "$OUT/assets.new" "$OUT/stamps.new"
mkdir -p "$OUT/stamps.new"

# This checkout's 3ds_port/, builder/ and tools/ into a tree (bootstrap.py's
# last step): every build builds what is checked out, not a stale copy.
sync_tree() {
    "$PY" - "$REPO" "$1" <<'PY'
import pathlib, shutil, sys
root, tree = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
for name in ("3ds_port", "builder", "tools"):
    if (root / name).is_dir():
        shutil.copytree(root / name, tree / name, dirs_exist_ok=True,
                        ignore=shutil.ignore_patterns("__pycache__", "*.pyc", "build", "dist"))
PY
}

# A language's tree, bootstrapped and localized unless it is current.
bootstrap_language() {
    local code="$1" root="$2" rom="$3" pin head marker digest
    pin=$("$PY" -c 'import sys,tomllib;print(tomllib.load(open(sys.argv[1],"rb"))["pokeemerald"]["commit"])' \
        "$REPO/upstream.lock")
    head=$(git -C "$root" rev-parse HEAD 2>/dev/null || true)
    marker=$(cat "$root/.emerald3ds-patches" 2>/dev/null || true)
    digest=$("$PY" - "$REPO" <<'PY'
import pathlib, sys
sys.path.insert(0, str(pathlib.Path(sys.argv[1]) / "tools"))
import bootstrap
print(bootstrap.patch_digest(sorted((pathlib.Path(sys.argv[1]) / "patches" / "pokeemerald").glob("*.patch"))))
PY
)
    if ! [[ "$head" == "$pin" && "$marker" == "$digest" && -f "$root/.emerald3ds-locale" ]] \
        || ! grep -qs "${GAME[$code]}" "$root/.emerald3ds-locale"; then
        echo "build: staging the $code tree in $root"
        "$PY" "$REPO/tools/bootstrap.py" --dir "$root" "${FLAG[$code]}" "$rom" --python "$PY" -j"$LANG_JOBS"
    fi
}

# What a language's steps 3-6 were made from.
stamp_of() {
    local code="$1" tree="$2"
    {
        echo "$MODE ${ROM[$code]##*/} ${SHA1[$code]}"
        sha256sum "$tree/build/libemerald-stripped.so" "$tree/emerald3ds.elf" \
            "$REPO/tools/gen_recipe.py" "$REPO/tools/voxel_precompile.py" "$HERE/tools/export_recipe.py" \
            "$REPO/tools/port_common/staging.py" | cut -d' ' -f1
        ( cd "$tree/romfs" && find . -type f -print0 | sort -z | xargs -0 sha256sum )
    } | sha256sum | cut -d' ' -f1
}

build_language() {
    local code="$1" rom="${ROM[$1]}" root tree work dest reference extra=()
    if [[ "$code" == en ]]; then root="$REPO/build/upstream"; else root="$REPO/build/release-$code"; fi
    tree="$root/3ds_port"
    work="$OUT/work/$code"
    dest="$OUT/assets.new/lang/$code"
    mkdir -p "$work"

    step "$code: tree"
    [[ "$code" == en ]] || bootstrap_language "$code" "$root" "$rom"
    sync_tree "$root"
    reference="$GBA_ELF"
    if [[ "$code" != en ]]; then
        reference="$work/${STEM[$code]}-reference.o"
        [[ -f "$root/build/${STEM[$code]}-reference.s" ]] \
            || { echo "build: $root/build/${STEM[$code]}-reference.s is missing" >&2; exit 1; }
        "${REF_AS:-$(command -v arm-none-eabi-as || echo "${DEVKITARM:-/opt/devkitpro/devkitARM}/bin/arm-none-eabi-as")}" \
            -o "$reference" "$root/build/${STEM[$code]}-reference.s"
        extra=(--image-elf "$tree/build/gamedata_image.elf" --image-map "$tree/build/gamedata_image.map")
    fi
    [[ -f "$reference" ]] || { echo "build: no original game ELF at $reference (GBA_ELF=...)" >&2; exit 1; }

    step "$code: library and staging"
    make -C "$tree" -f "$HERE/android.mk" -j"$LANG_JOBS" lib romfs-data build/libemerald-stripped.so build/libemeraldboot.so
    # English's voxel world is built: the other languages may take theirs from
    # it (its rooms are said ready by its buildings' generator, or here when
    # they were up to date and it did not run)
    if [[ "$code" == en ]]; then
        echo "$VOXEL_TOKEN" > "$VOXEL_READY"
        echo "$VOXEL_TOKEN" > "$tree/build/buildings.ready"
    fi
    [[ "$code" == en ]] || make -C "$tree" -f "$HERE/android.mk" build/gamedata_image.map

    local stamp
    stamp=$(stamp_of "$code" "$tree")
    if [[ "$stamp" == "$(cat "$OUT/stamps/$code" 2>/dev/null)" && -d "$OUT/assets/lang/$code/builder" ]]; then
        step "$code: engine files, recipe and voxel programs unchanged"
        mkdir -p "$(dirname "$dest")"
        cp -r "$OUT/assets/lang/$code" "$dest"
        cp "$OUT/stamps/$code" "$OUT/stamps.new/$code"
        return
    fi

    step "$code: engine files"
    "$PY" "$REPO/tools/port_common/staging.py" engine --romfs "$tree/romfs" --out "$dest/engine"
    # The app reads its game data from the pack: no embedded-data marker.
    rm -f "$dest/engine/data.embedded"

    step "$code: recipe"
    "$PY" "$REPO/tools/gen_recipe.py" --romfs "$tree/romfs" --rom "$rom" --out "$work/emerald3ds.recipe" \
        --release "android-$(git -C "$REPO" rev-parse --short HEAD)" --elf "$tree/emerald3ds.elf" \
        --gba-elf "$reference" --nm "$NM" --decomp "$root" --report "$work/recipe-report.txt" \
        ${extra[@]+"${extra[@]}"}

    step "$code: voxel programs"
    if [[ "${VOXEL_LOCAL:-0}" == 1 ]]; then
        "$PY" "$REPO/tools/voxel_precompile.py" --recipe "$work/emerald3ds.recipe" --rom "$rom" \
            --port "$tree" --outputs "$tree/romfs" --report "$work/precompile.json"
    else
        podman run --rm --userns=keep-id -e HOME=/tmp -w "$REPO" \
            -v "$REPO:$REPO:Z" -v "$rom:/rom.gba:ro" "$IMAGE" sh -c \
            "pip install -q --user --disable-pip-version-check pillow==$PILLOW && \
             python tools/voxel_precompile.py --recipe '$work/emerald3ds.recipe' --rom /rom.gba --port '$tree' \
                 --outputs '$tree/romfs' --report '$work/precompile.json'"
    fi

    step "$code: recipe for the app"
    "$PY" "$HERE/tools/export_recipe.py" "$work/emerald3ds.recipe" "$dest/builder"
    # What Languages.java knows of this language's cartridge.
    printf '%s\n%s\n%s\n' "$code" "${LABEL[$code]}" "${SHA1[$code]}" > "$dest/builder/rom.txt"
    stamp_of "$code" "$tree" > "$OUT/stamps.new/$code"
}

# Each language's job, its output into its log, its steps on the console.
exec 3>&1
declare -A JOB=() STARTED=()
FAILED=()
run_language() {
    local code="$1"
    (
        CONSOLE=1
        STEP=""
        exec >"$OUT/logs/$code.log" 2>&1
        if [[ "$code" == en ]]; then
            # a failure says so to the languages waiting for English's tree
            trap 'rc=$?; [[ $rc == 0 ]] || { echo "failed $VOXEL_TOKEN" > "$VOXEL_READY";
                  echo "failed $VOXEL_TOKEN" > "$REPO/build/upstream/3ds_port/build/buildings.ready"; }' EXIT
            export VOXEL_BUILT_TOKEN="$VOXEL_TOKEN"
        elif [[ " ${CODES[*]} " == *" en "* ]]; then
            export VOXEL_INHERIT_FROM="$REPO/build/upstream/3ds_port"
            export VOXEL_INHERIT_READY="$VOXEL_READY" VOXEL_INHERIT_TOKEN="$VOXEL_TOKEN"
            export VOXEL_INHERIT_WAIT="${VOXEL_INHERIT_WAIT:-3600}"
        fi
        build_language "$code"
        step ""
    ) &
    JOB[$!]="$code"
    STARTED[$code]=$SECONDS
}
finished() {
    local code="${JOB[$1]}"
    unset "JOB[$1]"
    if [[ "$2" == 0 ]]; then
        echo "build: $code done ($(elapsed $((SECONDS - STARTED[$code]))))"
    else
        FAILED+=("$code")
        echo "build: $code FAILED (exit $2) - its log, build/android-$MODE/logs/$code.log, ends:" >&2
        tail -15 "$OUT/logs/$code.log" | sed 's/^/    /' >&2
    fi
}
for code in "${CODES[@]}"; do
    while (( ${#JOB[@]} >= PARALLEL )); do
        status=0
        wait -n -p pid "${!JOB[@]}" || status=$?
        finished "$pid" "$status"
    done
    [[ ${#FAILED[@]} -eq 0 ]] || break
    run_language "$code"
done
while (( ${#JOB[@]} > 0 )); do
    status=0
    wait -n -p pid "${!JOB[@]}" || status=$?
    finished "$pid" "$status"
done
[[ ${#FAILED[@]} -eq 0 ]] || { echo "build: failed: ${FAILED[*]}" >&2; exit 1; }

# Every language links with the others: one link ID for all of them
# (tools/gen_link_id.py), which they share unless a language's headers lay a
# structure the link exchanges out otherwise - then the build stops here,
# saying which, rather than ship games that silently never find each other.
tree_of() { if [[ "$1" == en ]]; then echo "$REPO/build/upstream/3ds_port"; else echo "$REPO/build/release-$1/3ds_port"; fi; }
FIRST="${CODES[0]}"
LINK_ID="$(xxd -p -c 64 "$(tree_of "$FIRST")/romfs/engine/build_id.bin")"
for code in "${CODES[@]}"; do
    id="$(xxd -p -c 64 "$(tree_of "$code")/romfs/engine/build_id.bin")"
    if [[ "$id" != "$LINK_ID" ]]; then
        echo "build: $code's link ID differs from $FIRST's: the languages would not link." >&2
        echo "build: their link layouts (android_port/link/link_abi.c), $FIRST then $code:" >&2
        diff "$(tree_of "$FIRST")/build/link_abi.txt" "$(tree_of "$code")/build/link_abi.txt" | sed 's/^/    /' >&2 \
            || true
        exit 1
    fi
done
echo "build: link ID ${LINK_ID:0:16}, the same for ${CODES[*]}"

rm -rf "$OUT/assets"
mv "$OUT/assets.new" "$OUT/assets"
for code in "${CODES[@]}"; do
    mv "$OUT/stamps.new/$code" "$OUT/stamps/$code"
done
rm -rf "$OUT/stamps.new"

step "APK"
LIBS=()
for code in "${CODES[@]}"; do
    if [[ "$code" == en ]]; then tree="$REPO/build/upstream/3ds_port"; else tree="$REPO/build/release-$code/3ds_port"; fi
    LIBS+=("$code=$tree/build/libemerald-stripped.so")
done
BOOT="$REPO/build/upstream/3ds_port/build/libemeraldboot.so"
[[ -f "$BOOT" ]] || BOOT="$(dirname "${LIBS[0]#*=}")/libemeraldboot.so"
if [[ "$MODE" == release ]]; then
    # Named as the release's asset is (emerald-android-<version>.apk), the
    # name the app's updater looks for (Updater.java).
    VERSION="$(sed -n 's/^APP_VERSION := //p' "$REPO/3ds_port/Makefile").$(tr -d '[:space:]' < "$HERE/subversion.txt")"
    APK="$OUT/emerald-android-$VERSION.apk"
    APK_OUT="$APK" ASSETS="$OUT/assets" RELEASE=1 bash "$HERE/build_apk.sh" "$BOOT" "${LIBS[@]}"
else
    APK="$OUT/emerald-android-dev.apk"
    APK_OUT="$APK" ASSETS="$OUT/assets" bash "$HERE/build_apk.sh" "$BOOT" "${LIBS[@]}"
fi

if [[ "$MODE" == release ]]; then
    step "audit"
    for code in "${CODES[@]}"; do
        "$PY" "$REPO/tools/release_audit.py" --zip "$APK" --rom "${ROM[$code]}" --strict \
            || { echo "build: the audit failed ($code): do not publish this APK" >&2; exit 1; }
    done
fi
if [[ "$INSTALL" == 1 ]]; then
    step "install"
    "${ADB[@]}" install -r "$APK"
fi
step ""
echo "build: $APK (${CODES[*]}, $(elapsed $SECONDS) in all)"
if [[ "$MODE" == release && -z "${KEYSTORE:-}" ]]; then
    echo "build: $APK is signed with the DEBUG key: for testing only." >&2
    echo "build: publish only an APK built with KEYSTORE=... KEYSTORE_PASS=... (build_apk.sh)" >&2
    exit 2
fi
