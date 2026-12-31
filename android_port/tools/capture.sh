#!/usr/bin/env bash
# Asks the running app for a capture of both screens and converts it to PNGs.
#   android_port/tools/capture.sh [out-dir] [name]
# Writes <out-dir>/<name>_top.png (the game's width x 240: 432 on the Thor) and <name>_bottom.png (the bottom canvas: 320x280 on the Thor).
# The app overwrites its two capture files each time (nothing accumulates).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
OUT="${1:-$HERE/../build/shots}"
NAME="${2:-shot}"
PY="${PYTHON:-$HERE/../../build/venv/bin/python}"
F=/sdcard/Android/data/com.cer0.emerald.dev/files
# The game writes its captures into the root of the language it plays
# (<files>/<code>/, Languages.java): language.txt names it.
D="$F/$(adb exec-out cat "$F/language.txt" 2>/dev/null | tr -d '[:space:]')"
mkdir -p "$OUT"
adb shell am start -n com.cer0.emerald.dev/com.cer0.emerald.MainActivity --ez capture true >/dev/null
sleep 0.5
adb exec-out cat "$D/capture_top.rgba" > "$OUT/$NAME.top.rgba"
adb exec-out cat "$D/capture_bottom.rgb565cm" > "$OUT/$NAME.bottom.raw"
"$PY" - "$OUT" "$NAME" <<'EOF'
import sys
from PIL import Image
out, name = sys.argv[1], sys.argv[2]
data = open(f"{out}/{name}.top.rgba", "rb").read()
top = Image.frombytes("RGBA", (len(data) // (240 * 4), 240), data)
top.convert("RGB").save(f"{out}/{name}_top.png")
raw = open(f"{out}/{name}.bottom.raw", "rb").read()
w, h = raw[0] | raw[1] << 8, raw[2] | raw[3] << 8
img = Image.new("RGB", (w, h))
px = img.load()
for x in range(w):
    for y in range(h):
        i = 4 + (x * h + h - 1 - y) * 2
        c = raw[i] | (raw[i + 1] << 8)
        px[x, y] = (((c >> 11) & 31) << 3, ((c >> 5) & 63) << 2, (c & 31) << 3)
img.save(f"{out}/{name}_bottom.png")
print(f"{out}/{name}_top.png {out}/{name}_bottom.png")
EOF
