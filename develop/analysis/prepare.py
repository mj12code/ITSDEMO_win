#!/usr/bin/env python3
"""Unpack, extract, lift, and register sources for a user-owned ITSDEMO.EXE.

Place ITSDEMO.EXE in the tree root, then:

    python develop/analysis/prepare.py

The first run needs network once to fetch NASM 3.02 ndisasm.exe into tools/nasm/.
dyn_far_* files are shipped slot dispatchers. This script never lifts a DS slot
address and never overwrites dyn_far_*.cpp. temp_dump.cpp holds the host dump and palette
helpers; a mechanical PageFlip lift cannot emit them. InitGraphMode also
needs DisplaySetGraphMode so the host window follows GraphMode 3. 16-bit
self-patched immediates are read from the CS+SelectorInc alias by
decompile_range.py; prepare fails if the image placeholder 0x56781234 is
still baked into a lift. GetAdr and SetSeg also carry the host LDT seams
that mark a program-unit handle as guest-linear; a mechanical re-lift drops
those calls and the next window access halts.
"""
from __future__ import annotations

import hashlib
import io
import os
import re
import subprocess
import sys
import urllib.request
import zipfile
from pathlib import Path

from write_lifted_filters import write_lifted_filters

ROOT = Path(__file__).resolve().parents[2]
ANALYSIS = Path(__file__).resolve().parent
LIFT = ROOT / "lifted"
TMP = ROOT / "tmp"
NASM_DIR = ROOT / "tools" / "nasm"
NDISASM = NASM_DIR / "ndisasm.exe"
EXE = ROOT / "ITSDEMO.EXE"

NASM_URL = "https://www.nasm.us/pub/nasm/releasebuilds/3.02/win64/nasm-3.02-win64.zip"
NASM_SHA256 = "161d0bfaff53c2f9e9f3e69fd0672323ebabafd1268976a5cec11be92a19aee7"

ENTRY = 0x713C
LIFT32_MODULES = (
    ("WALL_320.32", ["1260", "14A0", "28F0", "3D10", "50F0", "52E0",
                     "54D0", "5790", "5AA0", "5D70", "6010", "6110", "6496"]),
    ("VRFLR320.32", ["3D00", "3F60", "41C0", "4550", "48E0", "4A90", "4C40",
                     "54F0", "614C", "65EC"]),
    ("VRSPR320.32", ["1CC0"]),
    # Header dwords are not code. Seed the far-table / walk entries the header misses.
    ("VRVECLIN.32", ["2190", "79DB", "897A", "8A4D", "8B4E", "8CF7"]),
    ("SND_MASM.32", ["0", "34", "104", "1D0", "46C", "490"]),
)

CALL_RE = re.compile(r"\b([A-Za-z_][A-Za-z0-9_]*)\s*\(\s*\)\s*;")
NOSYM_RE = re.compile(r"\bnosym_([0-9A-Fa-f]+)\b")
FILE_OFF_RE = re.compile(r"file 0x([0-9A-Fa-f]+)")
SLOT_FILE_RE = re.compile(r"^dyn_far_([0-9A-Fa-f]{4})\.cpp$")
DECL_RE = re.compile(
    r"\b(?:FAR\s+)?void\s+([A-Za-z_][A-Za-z0-9_]*)\s*\(",
)
SKIP_CALLS = {
    "if", "for", "while", "switch", "return", "sizeof", "static_cast",
    "const_cast", "reinterpret_cast", "defined",
}


def run(args: list[str], cwd: Path | None = None) -> subprocess.CompletedProcess[str]:
    proc = subprocess.run(
        args,
        cwd=cwd or ROOT,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
    )
    if proc.returncode != 0:
        sys.stderr.write(proc.stdout)
        sys.stderr.write(proc.stderr)
        raise SystemExit(f"command failed ({proc.returncode}): {' '.join(args)}")
    return proc


def fetch_ndisasm() -> None:
    if NDISASM.is_file():
        print(f"ndisasm: {NDISASM}")
        return
    print(f"fetch {NASM_URL}")
    with urllib.request.urlopen(NASM_URL, timeout=120) as resp:
        data = resp.read()
    digest = hashlib.sha256(data).hexdigest()
    if digest != NASM_SHA256:
        raise SystemExit(f"NASM zip SHA-256 mismatch: {digest}")
    NASM_DIR.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(io.BytesIO(data)) as zf:
        wanted = {"ndisasm.exe": None, "LICENSE": None}
        for info in zf.infolist():
            base = Path(info.filename).name
            if base in wanted and not info.is_dir():
                wanted[base] = zf.read(info)
        if wanted["ndisasm.exe"] is None:
            raise SystemExit("nasm zip has no ndisasm.exe")
        NDISASM.write_bytes(wanted["ndisasm.exe"])
        if wanted["LICENSE"] is not None:
            (NASM_DIR / "LICENSE").write_bytes(wanted["LICENSE"])
    print(f"wrote {NDISASM}")


def handwritten(path: Path) -> bool:
    if path.name.startswith("dyn_far_"):
        return True
    if not path.is_file():
        return False
    body = path.read_text(encoding="utf-8")
    low = body.lower()
    if "handwritten" in low or "hand-maintained" in low or "host-side" in low:
        return True
    # Host dump helpers used to live in PageFlip.cpp beside the catalog lift.
    # Re-lifting that file dropped the definitions the host still links.
    if "bool temp_want(" in body or "void note_visible_palette(" in body:
        return True
    if '#include "platform.h"' in body:
        return True
    if "host_ptr32" in body and "Lifted from the 32-bit" not in body:
        return True
    if path.suffix == ".cpp" and "catalog " not in body and "Lifted from the 32-bit" not in body:
        if path.name not in {"runtime.cpp", "global.cpp", "far_targets.cpp", "far32_targets.cpp"}:
            return True
    return False


def load_catalog():
    sys.path.insert(0, str(ANALYSIS))
    from catalog_api import parse

    units, publics = parse()
    data = next(u for u in units if u["name"] == "DATA")
    load_catalog.data_span = (data["start"], data["stop"])
    counts: dict[str, int] = {}
    for p in publics:
        counts[p["name"]] = counts.get(p["name"], 0) + 1
    ident: dict[int, str] = {}
    by_name: dict[str, int] = {}
    for p in publics:
        raw = p["name"]
        if re.match(r"^[A-Za-z_][A-Za-z0-9_]*$", raw) and counts[raw] == 1:
            name = raw
        else:
            name = f"nosym_{p['linear']:x}"
        ident[p["linear"]] = name
        by_name[name] = p["linear"]
        by_name.setdefault(raw, p["linear"])
    ident[0x7875] = "MOVIE_FrameProc"
    by_name["MOVIE_FrameProc"] = 0x7875
    return ident, by_name


def runtime_names() -> set[str]:
    names = set()
    for header in (LIFT / "runtime.h", LIFT / "platform.h"):
        if header.is_file():
            names.update(DECL_RE.findall(header.read_text(encoding="utf-8")))
    # Host stubs for RM-switch helpers the lifter cannot emit (lgdt/lidt/cr0).
    for src in (ROOT / "win").glob("*.cpp"):
        text = src.read_text(encoding="utf-8")
        names.update(re.findall(r"^void (nosym_[0-9A-Fa-f]+)\(void\)", text, re.M))
    return names


def shipped_skip_starts(ident: dict[int, str]) -> set[int]:
    skip = set()
    name_to_start = {name: start for start, name in ident.items()}
    for path in LIFT.glob("*.cpp"):
        if not handwritten(path):
            continue
        stem = path.stem
        if stem in name_to_start:
            skip.add(name_to_start[stem])
        header = "\n".join(path.read_text(encoding="utf-8").splitlines()[:12])
        m = FILE_OFF_RE.search(header)
        if m:
            skip.add(int(m.group(1), 16))
        if stem.startswith("nosym_"):
            skip.add(int(stem.split("_", 1)[1], 16))
    return skip


def lift16(start: int) -> str:
    proc = run([sys.executable, str(ANALYSIS / "decompile_range.py"), hex(start)])
    line = (proc.stdout.strip().splitlines() or [""])[-1]
    print(line)
    if "src=" not in line:
        sys.stderr.write(proc.stdout)
        sys.stderr.write(proc.stderr)
        decomp = sorted(TMP.glob(f"decomp_0x{start:X}_*.c"))
        if decomp:
            for row in decomp[-1].read_text(encoding="utf-8").splitlines():
                if "TBD" in row or "near/far unknown" in row:
                    print(row, file=sys.stderr)
        raise SystemExit(f"lift produced no source at {start:#x}")
    # "src=Name.cpp"
    m = re.search(r"src=(\S+\.cpp)", line)
    if not m:
        raise SystemExit(f"cannot parse lift output at {start:#x}: {line}")
    return m.group(1)[:-4]


def resolve_name(name: str, by_name: dict[str, int]) -> int | None:
    if name.startswith("dyn_far_"):
        return None
    if name.startswith("nosym_"):
        try:
            start = int(name.split("_", 1)[1], 16)
        except ValueError:
            return None
    else:
        start = by_name.get(name)
        if start is None:
            return None
    data_lo, data_hi = getattr(load_catalog, "data_span", (None, None))
    if data_lo is not None and data_lo <= start <= data_hi:
        return None
    return start


def scan_file(path: Path, by_name: dict[str, int], runtime: set[str]) -> set[int]:
    needed: set[int] = set()
    text = path.read_text(encoding="utf-8")
    names = set(CALL_RE.findall(text))
    for raw in NOSYM_RE.findall(text):
        needed.add(int(raw, 16))
    for name in names:
        if name in SKIP_CALLS or name in runtime or name.startswith("dyn_far_"):
            continue
        # Existing named bodies stay in the walk so a later prepare re-lifts
        # them after a lifter fix. close_16bit still skips handwritten files.
        start = resolve_name(name, by_name)
        if start is not None:
            needed.add(start)
    return needed


FAR_NAME_RE = re.compile(r"\{0x[0-9A-Fa-f]+,\s*0x[0-9A-Fa-f]+,\s*([A-Za-z_][A-Za-z0-9_]*)\}")


def scan_needed(by_name: dict[str, int], runtime: set[str]) -> set[int]:
    needed: set[int] = set()
    for path in LIFT.glob("*.cpp"):
        if path.name in {"global.cpp", "far32_targets.cpp"}:
            continue
        needed.update(scan_file(path, by_name, runtime))
    far = LIFT / "far_targets.cpp"
    if far.is_file():
        for name in FAR_NAME_RE.findall(far.read_text(encoding="utf-8")):
            start = resolve_name(name, by_name)
            if start is not None:
                needed.add(start)
    return needed


def close_16bit() -> None:
    ident, by_name = load_catalog()
    runtime = runtime_names()
    skip = shipped_skip_starts(ident)
    pending = {ENTRY}
    # Indirect far targets and dyn_far callees are not always reached by a near call.
    pending.update(scan_needed(by_name, runtime))
    for path in list(LIFT.glob("far_targets.cpp")) + list(LIFT.glob("dyn_far_*.cpp")):
        text = path.read_text(encoding="utf-8")
        for raw in NOSYM_RE.findall(text):
            pending.add(int(raw, 16))
        for name in CALL_RE.findall(text):
            start = resolve_name(name, by_name)
            if start is not None:
                pending.add(start)
    lifted: set[int] = set()
    while pending:
        start = pending.pop()
        if start in lifted or start in skip:
            lifted.add(start)
            continue
        name = ident.get(start, f"nosym_{start:x}")
        if name.startswith("dyn_far_"):
            raise SystemExit(f"refusing to lift DS slot name {name} at {start:#x}")
        data_lo, data_hi = load_catalog.data_span
        if data_lo <= start <= data_hi:
            lifted.add(start)
            continue
        dest = LIFT / f"{name}.cpp"
        if name in runtime:
            lifted.add(start)
            continue
        if dest.is_file() and handwritten(dest):
            lifted.add(start)
            continue
        # Re-lift mechanical bodies so a later prepare.py picks up lifter fixes.
        print(f"lift16 {start:#x} {name}")
        lift16(start)
        lifted.add(start)
        dest_after = LIFT / f"{ident.get(start, f'nosym_{start:x}')}.cpp"
        if dest_after.is_file():
            pending.update(scan_file(dest_after, by_name, runtime) - lifted - skip)
    missing = scan_needed(by_name, runtime) - skip
    leftover = []
    for start in sorted(missing):
        name = ident.get(start, f"nosym_{start:x}")
        if name in runtime:
            continue
        if not (LIFT / f"{name}.cpp").is_file():
            leftover.append(f"{name}@{start:#x}")
    if leftover:
        raise SystemExit("unlifted callees: " + ", ".join(leftover[:20]))
    print(f"16-bit lift closed: {len(lifted)} starts")


def lift32_all() -> list[Path]:
    TMP.mkdir(parents=True, exist_ok=True)
    manifests = []
    mega = ROOT / "data" / "megafile"
    for filename, seeds in LIFT32_MODULES:
        path = mega / filename
        if not path.is_file():
            raise SystemExit(f"missing {path}")
        prefix = "".join(c if c.isalnum() else "_" for c in path.stem.upper())
        for old in LIFT.glob(f"{prefix}_*.cpp"):
            old.unlink()
        header = LIFT / f"{prefix.lower()}.h"
        if header.is_file():
            header.unlink()
        manifest = TMP / f"lift32_{prefix}.txt"
        args = [
            sys.executable,
            str(ANALYSIS / "lift32.py"),
            str(path),
            "--write",
            "--manifest",
            str(manifest),
        ]
        for seed in seeds:
            args.extend(["--seed", seed])
        print("lift32", filename)
        proc = run(args)
        sys.stdout.write(proc.stdout)
        if not manifest.is_file():
            raise SystemExit(f"lift32 wrote no manifest for {filename}")
        manifests.append(manifest)
    merge_wall_4330()
    return manifests


CHAIN_ENTRIES = (
    0x4330, 0x4346, 0x435C, 0x4372, 0x4388, 0x439E, 0x43B4, 0x43CA,
    0x43E0, 0x43F6, 0x440C, 0x4422, 0x4438, 0x444E, 0x4464, 0x447A, 0x4490,
)


def add_chain_labels(chain: str) -> str:
    """The 4330 lift falls through; the computed goto needs a label per table entry."""
    lines = chain.splitlines()
    out: list[str] = []
    wanted = {f"/* {addr:05X} ": f"L_{addr:X}:" for addr in CHAIN_ENTRIES}
    present = {ln.strip() for ln in lines if ln.strip().startswith("L_")}
    for line in lines:
        stripped = line.strip()
        for prefix, label in wanted.items():
            if stripped.startswith(prefix) and label not in present:
                out.append(label)
                present.add(label)
                break
        out.append(line)
    return "\n".join(out) + "\n"


def merge_wall_4330() -> None:
    """Splice the 0x4330..0x44A4 plot chain into WALL_320_3D10.cpp."""
    body_3d10 = LIFT / "WALL_320_3D10.cpp"
    body_4330 = LIFT / "WALL_320_4330.cpp"
    if not body_3d10.is_file():
        raise SystemExit("WALL_320_3D10.cpp missing after lift32")
    text = body_3d10.read_text(encoding="utf-8")
    # The lifter now follows the 0x4321 computed ret, so the chain stays in 3D10.
    # 0x4330 is the loop head, not a table entry; the table cases start at 0x4346.
    if "L_4330:" in text and ("case 0x4330:" in text or "case 0x4346:" in text):
        if body_4330.is_file():
            body_4330.unlink()
        header = LIFT / "wall_320.h"
        if header.is_file():
            lines = [ln for ln in header.read_text(encoding="utf-8").splitlines()
                     if "WALL_320_4330" not in ln]
            header.write_text("\n".join(lines) + "\n", encoding="utf-8")
        return
    if not body_4330.is_file():
        raise SystemExit("WALL_320_4330.cpp missing; cannot merge plot chain")
    chain_src = body_4330.read_text(encoding="utf-8")
    start = chain_src.find("L_4330:")
    end = chain_src.find("    /* falls through")
    if start < 0 or end < 0:
        raise SystemExit("WALL_320_4330.cpp chain bounds not found")
    chain = add_chain_labels(chain_src[start:end].rstrip() + "\n")
    old = (
        "    /* 04321  ret */\n"
        "    ret_near32(0);\n"
        "    return;\n"
        "L_44A5:\n"
    )
    if old not in text:
        raise SystemExit("WALL_320_3D10.cpp has no 0x4321 ret to replace")
    switch = """    /* 04321  ret: computed goto. The 0x4251 push stored the entry address of the
       16-row plot chain. The chain below is the module's own fall-through code
       (0x4330..0x44A4), merged into this body because the lifter cannot follow a
       computed goto. */
    {
        uint32_t entry_addr = pop32();
        switch (entry_addr) {
        case 0x4330: goto L_4330;
        case 0x4346: goto L_4346;
        case 0x435C: goto L_435C;
        case 0x4372: goto L_4372;
        case 0x4388: goto L_4388;
        case 0x439E: goto L_439E;
        case 0x43B4: goto L_43B4;
        case 0x43CA: goto L_43CA;
        case 0x43E0: goto L_43E0;
        case 0x43F6: goto L_43F6;
        case 0x440C: goto L_440C;
        case 0x4422: goto L_4422;
        case 0x4438: goto L_4438;
        case 0x444E: goto L_444E;
        case 0x4464: goto L_4464;
        case 0x447A: goto L_447A;
        case 0x4490: goto L_4490;
        default: int3(); return;
        }
    }
"""
    text = text.replace(old, switch + chain + "L_44A5:\n", 1)
    note = "/* NOTE: 0x4330..0x44A4 plot chain merged from a lift32.py --seed 4330 run. */\n"
    if "NOTE:" not in text.split("{", 1)[0]:
        text = text.replace('#include "wall_320.h"\n', '#include "wall_320.h"\n' + note, 1)
    body_3d10.write_text(text, encoding="utf-8", newline="\n")
    body_4330.unlink()
    header = LIFT / "wall_320.h"
    if header.is_file():
        lines = [ln for ln in header.read_text(encoding="utf-8").splitlines()
                 if "WALL_320_4330" not in ln]
        header.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("merged WALL_320 0x4330..0x44A4 into WALL_320_3D10.cpp")


def strip_manifest_4330(manifests: list[Path]) -> None:
    for path in manifests:
        if path.name != "lift32_WALL_320.txt":
            continue
        lines = [ln for ln in path.read_text(encoding="utf-8").splitlines()
                 if not ln.startswith("WALL_320_4330 ")]
        path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def register_vcxproj() -> None:
    path = LIFT / "itsdemo_lifted.vcxproj"
    data = path.read_bytes()
    names = sorted(p.name for p in LIFT.glob("*.cpp"))
    if "far32_targets.cpp" not in names:
        raise SystemExit("far32_targets.cpp missing")
    # A later lift can drop a split entry (WALL_320 +0x1147). Leaving the old
    # ClCompile line makes the next build fail on a missing source.
    kept = []
    for line in data.splitlines(keepends=True):
        m = re.search(br'<ClCompile Include="([^"]+)"', line)
        if m is not None:
            included = m.group(1).decode("utf-8")
            if included.endswith(".cpp") and included not in names:
                continue
        kept.append(line)
    data = b"".join(kept)
    for name in names:
        marker = f'<ClCompile Include="{name}"'.encode("utf-8")
        if marker in data:
            continue
        lines = data.splitlines(keepends=True)
        last = max(i for i, line in enumerate(lines) if b"<ClCompile Include=" in line)
        prev = lines[last]
        ending = b"\r\n" if prev.endswith(b"\r\n") else b"\n"
        stripped = prev.rstrip(b"\r\n")
        indent = stripped[: len(stripped) - len(stripped.lstrip())]
        lines.insert(last + 1, indent + f'<ClCompile Include="{name}" />'.encode("utf-8") + ending)
        data = b"".join(lines)
    path.write_bytes(data)
    print(f"vcxproj sources: {len(names)}")
    headers = [
        "global.h",
        "runtime.h",
        "platform.h",
        "calls.h",
        "vrveclin.h",
        "snd_masm.h",
        "vrspr320.h",
        "vrflr320.h",
        "wall_320.h",
    ]
    data = path.read_bytes()
    for name in headers:
        if not (LIFT / name).is_file():
            continue
        marker = f'<ClInclude Include="{name}"'.encode("utf-8")
        if marker in data:
            continue
        lines = data.splitlines(keepends=True)
        last = max(i for i, line in enumerate(lines) if b"<ClInclude Include=" in line)
        prev = lines[last]
        ending = b"\r\n" if prev.endswith(b"\r\n") else b"\n"
        stripped = prev.rstrip(b"\r\n")
        indent = stripped[: len(stripped) - len(stripped.lstrip())]
        lines.insert(last + 1, indent + f'<ClInclude Include="{name}" />'.encode("utf-8") + ending)
        data = b"".join(lines)
    path.write_bytes(data)
    write_lifted_filters()


def dyn_far_names() -> list[str]:
    names = sorted(p.stem for p in LIFT.glob("dyn_far_*.cpp"))
    required = ("dyn_far_29912", "dyn_far_5de4_di20", "dyn_far_634b_di20")
    missing = [name for name in required if name not in names]
    if missing:
        raise SystemExit("missing shipped slot dispatcher: " + ", ".join(missing))
    return names


def add_dyn_far_decls(names: list[str]) -> None:
    path = LIFT / "calls.h"
    existing: dict[str, bool] = {}
    if path.is_file():
        for match in re.finditer(r"^(FAR )?void (\w+)\(void\);", path.read_text(encoding="utf-8"), re.M):
            existing[match.group(2)] = bool(match.group(1))
    missing = [name for name in names if name not in existing]
    if not missing:
        return
    for name in missing:
        existing[name] = False
    lines = ["#pragma once", '#include "runtime.h"', ""]
    for call_name in sorted(existing):
        prefix = "FAR " if existing[call_name] else ""
        lines.append(f"{prefix}void {call_name}(void);")
    lines.append("")
    path.write_text("\n".join(lines), encoding="utf-8")


def apply_dyn_far() -> None:
    names = dyn_far_names()
    slots = []
    for name in names:
        m = SLOT_FILE_RE.match(name + ".cpp")
        if m:
            slots.append(m.group(1).lower())
    changed = 0
    for path in LIFT.glob("*.cpp"):
        if path.name.startswith("dyn_far_"):
            continue
        text = path.read_text(encoding="utf-8")
        new = text
        for slot in slots:
            new = new.replace(f"call_far_mem(l_ds, 0x{slot});", f"dyn_far_{slot}();")
            new = new.replace(f"call_far32_mem(l_ds, 0x{slot});", f"dyn_far_{slot}();")
        if path.name == "CharacterDemo1.cpp":
            new = new.replace(
                "call_far_mem(l_ds, (uint16_t)(l_di + 0x20));",
                "dyn_far_634b_di20();",
            )
        if path.name == "D1_TritonLogo.cpp":
            new = new.replace(
                "call_far_mem(l_ds, (uint16_t)(l_di + 0x20));",
                "dyn_far_5de4_di20();",
            )
        if path.name == "nosym_2979c.cpp":
            new = new.replace(
                "jmp_far_mem(l_cs, (uint16_t)(l_si + 0x849));",
                "dyn_far_29912();",
            )
        if new != text:
            path.write_text(new, encoding="utf-8")
            changed += 1
    add_dyn_far_decls(names)
    print(f"dyn_far call sites updated in {changed} files")


def install_host_helpers() -> None:
    """PageFlip is a catalog lift. The host dump helpers are not in the EXE."""
    src = ANALYSIS / "temp_dump.cpp"
    dest = LIFT / "temp_dump.cpp"
    dest.write_text(src.read_text(encoding="utf-8"), encoding="utf-8", newline="\n")
    print("installed host-side temp_dump.cpp")


def apply_floor_de_guard() -> None:
    """DrawCeilingAndFloor clears ZeroDivideException around the floor dispatch."""
    path = LIFT / "DrawCeilingAndFloor.cpp"
    text = path.read_text(encoding="utf-8")
    old = "    nosym_29104();\n"
    new = "    call_far_de_guarded(nosym_29104, 4);\n"
    if new in text:
        print("DrawCeilingAndFloor divide guard already present")
        return
    if old not in text:
        raise SystemExit("DrawCeilingAndFloor floor call missing")
    path.write_text(text.replace(old, new, 1), encoding="utf-8", newline="\n")
    print("patched DrawCeilingAndFloor divide guard")


def audit_selfmod_immediates() -> None:
    """0x56781234 is the linker placeholder in a patched 16-bit dword slot."""
    bad = []
    for path in sorted(LIFT.glob("*.cpp")):
        if "0x56781234" in path.read_text(encoding="utf-8"):
            bad.append(path.name)
    if bad:
        raise SystemExit("image placeholder immediates remain: " + ", ".join(bad))
    print("self-mod immediate audit ok")


def apply_getadr_seam() -> None:
    """Program-unit GetAdr has no LDT entry until the host writes one."""
    path = LIFT / "GetAdr.cpp"
    text = path.read_text(encoding="utf-8")
    if "ldt_shadow_program_desc(l_si);" in text and "getadr_note_unit_lin(" in text:
        print("GetAdr LDT seam already present")
        return
    old_read = (
        "    l_si = a_bp_8;\n"
        "    l_ax = mem16(l_es, (uint16_t)(l_si + 0x2));\n"
    )
    new_read = (
        "    l_si = a_bp_8;\n"
        "    ldt_shadow_program_desc(l_si);\n"
        "    l_ax = mem16(l_es, (uint16_t)(l_si + 0x2));\n"
    )
    old_ret = (
        "    l_dx = adc16(l_dx, 0x0);\n"
        "    goto L_00048efd;\n"
    )
    new_ret = (
        "    l_dx = adc16(l_dx, 0x0);\n"
        "    if (g_seg_linear[l_si])\n"
        "        getadr_note_unit_lin((uint32_t(l_dx) << 16) | l_ax);\n"
        "    goto L_00048efd;\n"
    )
    if old_read not in text or old_ret not in text:
        raise SystemExit("GetAdr LDT seam site missing")
    text = text.replace(old_read, new_read, 1).replace(old_ret, new_ret, 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    print("patched GetAdr LDT seam")


def apply_setseg_seam() -> None:
    """SetSeg labels a handle whose base is the guest-linear GetAdr result."""
    path = LIFT / "SetSeg.cpp"
    text = path.read_text(encoding="utf-8")
    if "setseg_note_desc(l_es, l_di);" in text:
        print("SetSeg LDT seam already present")
        return
    old = (
        "    mem32(l_es, (uint16_t)(l_di)) = l_eax;\n"
        "    mem32(l_es, (uint16_t)(l_di + 0x4)) = l_ebx;\n"
    )
    new = (
        "    mem32(l_es, (uint16_t)(l_di)) = l_eax;\n"
        "    mem32(l_es, (uint16_t)(l_di + 0x4)) = l_ebx;\n"
        "    setseg_note_desc(l_es, l_di);\n"
    )
    if old not in text:
        raise SystemExit("SetSeg LDT seam site missing")
    path.write_text(text.replace(old, new, 1), encoding="utf-8", newline="\n")
    print("patched SetSeg LDT seam")


def apply_display_mode_seam() -> None:
    """The host window geometry follows GraphMode; the EXE lift does not set it."""
    path = LIFT / "InitGraphMode.cpp"
    text = path.read_text(encoding="utf-8")
    old = "    g.GraphMode = l_ax;\n"
    new = "    g.GraphMode = l_ax;\n    DisplaySetGraphMode(l_ax);\n"
    if "DisplaySetGraphMode(l_ax);" in text:
        print("InitGraphMode display seam already present")
        return
    if old not in text:
        raise SystemExit("InitGraphMode GraphMode store missing")
    path.write_text(text.replace(old, new, 1), encoding="utf-8", newline="\n")
    print("patched InitGraphMode display seam")


def main() -> None:
    if not EXE.is_file():
        raise SystemExit("place a user-owned ITSDEMO.EXE in the tree root")
    TMP.mkdir(parents=True, exist_ok=True)
    fetch_ndisasm()
    print("unpack")
    proc = run([sys.executable, str(ANALYSIS / "unpack_pklite.py")])
    sys.stdout.write(proc.stdout)
    print("extract")
    proc = run([sys.executable, str(ANALYSIS / "extract_megafile.py")])
    sys.stdout.write(proc.stdout)
    print("lift 16-bit")
    close_16bit()
    print("lift .32")
    manifests = lift32_all()
    strip_manifest_4330(manifests)
    print("far32 table")
    proc = run([sys.executable, str(ANALYSIS / "gen_far32.py"), *[str(p) for p in manifests]])
    sys.stdout.write(proc.stdout)
    install_host_helpers()
    register_vcxproj()
    apply_dyn_far()
    apply_floor_de_guard()
    apply_display_mode_seam()
    apply_getadr_seam()
    apply_setseg_seam()
    audit_selfmod_immediates()
    print("prepare done")


if __name__ == "__main__":
    main()
