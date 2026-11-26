#!/usr/bin/env python3
"""gen_link_id.py: the link ID of a language's build, for local wireless play.

    gen_link_id.py --object build/link_abi.o --objcopy LLVM_OBJCOPY \
        --root CHECKOUT --out romfs/engine/build_id.bin --table build/link_abi.txt

Two games link only when their IDs are the same (3ds_port/src/3ds_local.c).
The ID is a SHA-256 of
  - the checkout's sources: the game's patches and pin, the port's code, its
    build files and tools (every file git knows, or would, under SOURCES).
    Every language of a build is made from one checkout, so they share it;
    a change anywhere in the code is another ID, as before;
  - the link layout (android_port/link/link_abi.c, compiled with this
    language's headers): the size of every structure the link exchanges and
    the counts that index the data both sides look up.
What it leaves out is what makes languages differ: their text, and the
graphics, fonts, sounds and script bytes built from it (the language's ROM).

--table writes the layout as text, one "tag value" per line: what
android_port/tools/build.sh compares between languages when their IDs differ.
"""
from __future__ import annotations

import argparse
import hashlib
import os
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

SOURCES = [
    "upstream.lock", "patches", "tools", "builder",
    "3ds_port/src", "3ds_port/include", "3ds_port/compat", "3ds_port/scripts",
    "3ds_port/Makefile", "3ds_port/full.mk", "3ds_port/emerald3ds.ld.in",
    "android_port/src", "android_port/include", "android_port/boot", "android_port/link",
    "android_port/third_party", "android_port/tools", "android_port/android.mk",
    "android_port/emerald_android.ld", "android_port/subversion.txt",
]
SKIP_PARTS = {"__pycache__", "build", "dist"}
ENTRY = struct.Struct("<40sI")


def source_files(root: Path) -> list[str]:
    try:
        out = subprocess.run(["git", "-C", str(root), "ls-files", "-z", "--cached", "--others",
                              "--exclude-standard", "--", *SOURCES],
                             check=True, capture_output=True).stdout
        names = [n for n in out.decode().split("\0") if n]
    except (OSError, subprocess.CalledProcessError):
        names = []
        for top in SOURCES:
            base = root / top
            if base.is_file():
                names.append(top)
            for dirpath, dirs, files in os.walk(base):
                dirs[:] = [d for d in dirs if d not in SKIP_PARTS]
                names += [str(Path(dirpath, f).relative_to(root)) for f in files]
    names = [n for n in names
             if not SKIP_PARTS.intersection(Path(n).parts) and not n.endswith(".pyc")
             and (root / n).is_file()]
    return sorted(set(names))


def source_digest(root: Path) -> bytes:
    digest = hashlib.sha256()
    for name in source_files(root):
        data = (root / name).read_bytes()
        digest.update(name.encode() + b"\0" + struct.pack("<Q", len(data)) + data)
    return digest.digest()


def layout(obj: Path, objcopy: str) -> list[tuple[str, int]]:
    with tempfile.TemporaryDirectory() as tmp:
        raw = Path(tmp) / "abi.bin"
        subprocess.run([objcopy, "-O", "binary", "--only-section=ctr_link_abi", str(obj), str(raw)],
                       check=True)
        blob = raw.read_bytes()
    if not blob or len(blob) % ENTRY.size:
        sys.exit("gen_link_id: %s has no link layout (section ctr_link_abi, %d bytes)" % (obj, len(blob)))
    entries = {}
    for off in range(0, len(blob), ENTRY.size):
        tag, value = ENTRY.unpack_from(blob, off)
        entries[tag.rstrip(b"\0").decode()] = value
    return sorted(entries.items())


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--object", type=Path, required=True)
    ap.add_argument("--objcopy", required=True)
    ap.add_argument("--root", type=Path, required=True)
    ap.add_argument("--out", type=Path, required=True)
    ap.add_argument("--table", type=Path)
    args = ap.parse_args()

    table = "".join("%s %u\n" % entry for entry in layout(args.object, args.objcopy))
    digest = hashlib.sha256()
    digest.update(b"emerald link id 1\0")
    digest.update(source_digest(args.root.resolve()))
    digest.update(table.encode())
    data = digest.digest()
    args.out.parent.mkdir(parents=True, exist_ok=True)
    if not args.out.exists() or args.out.read_bytes() != data:
        args.out.write_bytes(data)
    if args.table:
        if not args.table.exists() or args.table.read_text() != table:
            args.table.write_text(table)
    print("link id: %s (%d layout entries)" % (data.hex()[:16], table.count("\n")))
    return 0


if __name__ == "__main__":
    sys.exit(main())
