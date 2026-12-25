"""Decode the MegaFile at the end of ITSDEMO.EXE and extract it.

The index layout is the one used on 2026-10-14 in Copilot session
8860eda1 (events.jsonl in that session):

  count word at FileSize-2-4-0x7CA, XOR 0xABAB
  table at that address minus count*0x15+0x11
  byte[i] ^= (i + 0x0C) & 0xFF
  entry is 21 bytes: len, name, offset dword, size dword
  exe_offset = FileSize - stored offset

Two inline scripts ran back to back. The first wrote each payload to
data/megafile/<name>, then raised TypeError: json.dump called
Path.write_text() with no data (exit 1, files already written). The
second wrote the manifest and tmp/megafile_entries.json. The manifest
now lives at
develop/megafile_manifest.txt. The header line is the second script's
format string, including the index-table address in the "trailer count"
slot.

Usage:  python develop/analysis/extract_megafile.py
"""
import json
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
EXE = ROOT / "ITSDEMO.EXE"
OUT_DIR = ROOT / "data" / "megafile"
MANIFEST = ROOT / "develop" / "megafile_manifest.txt"
ENTRIES = ROOT / "tmp" / "megafile_entries.json"
ENTRY = 0x15


def rows_of(exe):
    n = len(exe)
    cnt = struct.unpack_from("<H", exe, n - 2 - 4 - 0x7CA)[0] ^ 0xABAB
    ts = n - 2 - 4 - 0x7CA - cnt * ENTRY - 0x11
    buf = bytearray(exe[ts:ts + cnt * ENTRY])
    for i in range(len(buf)):
        buf[i] ^= (i + 0xC) & 0xFF
    rows = []
    for i in range(cnt):
        e = buf[i * ENTRY:(i + 1) * ENTRY]
        ln = e[0]
        nm = e[1:1 + ln].decode("latin1")
        off, sz = struct.unpack_from("<II", e, 0xD)
        rows.append((i, nm, off, sz, n - off))
    return n, cnt, ts, rows


def manifest_text(n, cnt, ts, rows):
    lines = [
        "# ITSDEMO.EXE MegaFile index (proven).  FileSize=0x%x  count=%d  index_table=0x%x" % (n, cnt, ts),
        "# entry = 21 bytes at table+idx*0x15, XOR-decrypted with byte[i] ^= (i+0xC)&0xFF",
        "#   +0x00 len(1) +0x01 name(12) +0x0D offset dword  +0x11 size dword",
        "#   stored offset is measured from EOF: exe_offset = FileSize - offset ; data = [exe_offset, exe_offset+size)",
        "# body 0x3192f..0x555272 contiguous in index order; trailer count at 0x%x, 0x7CA-byte block after index+0x11" % ts,
        "# idx name            exe_offset  size     end",
    ]
    for i, nm, off, sz, real in rows:
        lines.append("%3d  %-14s 0x%06X  %8d  0x%06X" % (i, nm, real, sz, real + sz))
    return "\n".join(lines) + "\n"


def main():
    exe = EXE.read_bytes()
    n, cnt, ts, rows = rows_of(exe)
    tot = sum(sz for _i, _nm, _off, sz, _real in rows)
    if not rows or rows[0][4] + tot != ts:
        raise SystemExit("body does not meet the index table")
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    for i, nm, off, sz, real in rows:
        (OUT_DIR / nm).write_bytes(exe[real:real + sz])
    MANIFEST.write_text(manifest_text(n, cnt, ts, rows), encoding="utf-8")
    ENTRIES.parent.mkdir(parents=True, exist_ok=True)
    ENTRIES.write_text(json.dumps(
        [{"idx": i, "name": nm, "exe_off": real, "size": sz, "stored_off": off}
         for i, nm, off, sz, real in rows],
        indent=1,
    ), encoding="utf-8")
    print("entries=%d manifest=%s dir=%s" % (cnt, MANIFEST.relative_to(ROOT), OUT_DIR.relative_to(ROOT)))


if __name__ == "__main__":
    main()
