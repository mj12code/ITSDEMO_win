#!/usr/bin/env python3
"""Disassemble a byte range of data/bin/unpacked_image.bin with ndisasm.

On success prints exactly ``ok`` (stdout) and writes the listing to a .lst file.
On failure prints a short diagnosis derived from the redirected listing/stderr files.
"""

from __future__ import annotations

import argparse
import os
import subprocess
import sys
from pathlib import Path
from shutil import which

REPO_ROOT = Path(__file__).resolve().parent.parent.parent
DEFAULT_IMAGE = REPO_ROOT / "data" / "bin" / "unpacked_image.bin"
TMP_DIR = REPO_ROOT / "tmp"


def find_ndisasm() -> Path:
    env = os.environ.get("NDISASM")
    if env:
        return Path(env)
    local = REPO_ROOT / "tools" / "nasm" / "ndisasm.exe"
    if local.is_file():
        return local
    found = which("ndisasm") or which("ndisasm.exe")
    if found:
        return Path(found)
    return local


def _read_text(path: Path, limit: int = 4000) -> str:
    if not path.is_file():
        return ""
    data = path.read_bytes()
    text = data.decode("utf-8", errors="replace")
    if len(text) > limit:
        return text[:limit] + "\n... (truncated)"
    return text


def _fail(list_path: Path, err_path: Path, message: str, code: int = 1) -> None:
    parts = [message]
    err_text = _read_text(err_path).strip()
    if err_text:
        parts.append(f"stderr:\n{err_text}")
    list_text = _read_text(list_path).strip()
    if list_text:
        parts.append(f"listing:\n{list_text}")
    elif list_path.is_file() and list_path.stat().st_size == 0:
        parts.append("listing: (empty file)")
    print("\n".join(parts), file=sys.stderr)
    raise SystemExit(code)


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Disassemble unpacked_image.bin [start, start+length) to tmp/*.lst",
    )
    parser.add_argument(
        "start",
        type=int,
        help="File offset for ndisasm -o (decimal; do not use 0x here)",
    )
    parser.add_argument("length", type=int, help="Number of bytes to disassemble")
    parser.add_argument(
        "-o",
        "--output",
        type=Path,
        help="Listing path (default: tmp/disasm_0x<start>_0x<length>.lst, uppercase hex)",
    )
    parser.add_argument("--image", type=Path, default=DEFAULT_IMAGE)
    args = parser.parse_args()

    if args.length <= 0:
        _fail(Path(), Path(), "length must be positive")

    ndisasm = find_ndisasm()
    if not ndisasm.is_file():
        print(f"ndisasm not found: {ndisasm}", file=sys.stderr)
        raise SystemExit(1)

    image = args.image
    if not image.is_file():
        print(f"image not found: {image}", file=sys.stderr)
        raise SystemExit(1)

    data = image.read_bytes()
    end = args.start + args.length
    if args.start < 0 or end > len(data):
        print(
            f"range [{args.start}, {end}) out of image size {len(data)}",
            file=sys.stderr,
        )
        raise SystemExit(1)

    TMP_DIR.mkdir(parents=True, exist_ok=True)
    tag = f"0x{args.start:X}_0x{args.length:X}"
    slice_path = TMP_DIR / f"disasm_{tag}.bin"
    list_path = args.output or (TMP_DIR / f"disasm_{tag}.lst")
    err_path = TMP_DIR / f"disasm_{tag}.err"

    slice_path.write_bytes(data[args.start : end])

    with list_path.open("wb") as list_f, err_path.open("wb") as err_f:
        proc = subprocess.run(
            [str(ndisasm), "-b", "16", "-o", str(args.start), str(slice_path)],
            stdout=list_f,
            stderr=err_f,
            cwd=REPO_ROOT,
        )

    if proc.returncode != 0:
        _fail(list_path, err_path, f"ndisasm exited with code {proc.returncode}")

    if not list_path.is_file() or list_path.stat().st_size == 0:
        _fail(
            list_path,
            err_path,
            "ndisasm produced an empty listing (check -o is decimal, not 0x)",
        )

    # The slice and the stderr capture are scratch; only the listing is read
    # again. One lift writes one listing per jump target, so leaving them behind
    # multiplies tmp/ by three.
    for scratch in (slice_path, err_path):
        scratch.unlink(missing_ok=True)

    print("ok")


if __name__ == "__main__":
    main()
