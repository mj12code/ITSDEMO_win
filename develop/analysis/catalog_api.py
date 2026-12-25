"""Classify linker publics and sample far calls in the unpacked image."""

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MAP = ROOT / "data" / "megafile" / "TVR.MAP"
IMG_PATH = ROOT / "data" / "bin" / "unpacked_image.bin"
LOAD = 0x0810
_IMG = None


def image_bytes():
    global _IMG
    if _IMG is None:
        _IMG = IMG_PATH.read_bytes()
    return _IMG

# Explicit platform replacements. Anything in a platform unit not listed
# here is reported as unclassified.
DROP = {
    "GoProtected", "Switch2Prot_SetupStack", "Switch2Real_RestoreStack",
    "Real2ProtPtr", "RealHalt", "InitSegmentNotPresentHandler", "SetLDT",
    "SetSeg", "SetSegLenType", "FreeSeg", "GetNewSeg", "GetSegAdr", "GetSegLen",
    "SafeGetSegAdrLenType", "GetAdr", "GetRealPtr", "GetRealSeg",
    "MsDos", "Intr", "CallRM", "DoBIOSInt", "GetIntVec", "SetIntVec",
    "D_GetIntVec", "D_SetIntVec", "GetRealIntVec", "SetRealIntVec",
    "GetProtSoftwareInt", "GetRealSoftwareInt", "InitHardwareInt",
    "CloseHardwareInt", "InitDualHardwareInt", "CloseDualHardwareInt",
    "PushIRQState", "PopIRQState", "ExceptIntProc", "NoIntProc", "NoFarProc",
    "DivideByZeroHandler", "StartDMA", "StopDMA", "DMAPos",
    "VESA_SetBank", "VESA_SetBankOptimal", "PMVG_AutoBankOn", "PMVG_AutoBankOff",
    "VMMHandler", "SetVMMBank", "Int10",
}
WIN32 = {
    "GetDOSMem", "ShrinkDOSMem", "FreeDOSMem", "ResizeDOSMem", "DOSMemAvail",
    "DOSMaxAvail", "MaximumHeapSize", "InitDOSHeapManager",
    "Keypressed", "Scankey", "Convkey", "Readkey", "InitMouse", "RestoreMouse",
    "DetectJoystick", "ReadJoystickButton", "ReadJoystickAxesDigital",
    "AddTimerProc", "RemoveTimerProc", "EnterTimerCritical", "LeaveTimerCritical",
    "GetCPUTicks", "StartVertInt", "StopVertInt", "WaitVBL",
    "Reset", "Rewrite", "Close", "BlockRead", "BlockWrite", "FilePos", "Seek",
    "RelSeek", "SeekIFFBlock", "FileSize", "FindFirst", "FindNext", "FileExist",
    "ChDir", "GetDir", "IOResult", "GetParamCount", "GetParamStr", "GetEnv",
    "Halt", "HaltMsg", "AddStartupProc", "AddExitProc", "DosErrorStr", "ShowError",
    "ClrScr", "GotoXY", "WhereY",
    "InitVMM", "ClearVMM", "AddVMMFile", "RefreshVMM", "ReadAllVMMMem",
}
DIRECTX = {
    "VESA_GetModeInfo", "VESA_SetMode", "VESA_Init", "VESA_Present",
    "GetLinearScreen", "KillLinearScreen", "InitGraphMode", "SetScreenSize",
    "UpdateScreenSize", "SetPage", "SetPal256", "FadePal", "SetMode", "SetWidth",
    "DebugColor",
}
AUDIO = {
    "InitDevice", "CloseDevice", "AllocateInstr", "FreeInstr", "UpdateInstrs",
    "SetStdEnvelope", "FreeMusic", "LoadMusic", "StartMusic", "StopMusic",
    "SetPos", "SetAntChn", "SetFrqTab", "SetMasterVol", "SetMixerMode",
    "PlaySFX", "SetSFXVol", "SetSFXPan",
}
TRANSLATE = {
    "Move32", "Fill32", "Fill32W", "Fill32D", "Memory",
    "Load32BitCode",
    "LZWPackBlock", "LZWUnpackBlock", "LZWInitPack", "LZWClosePack",
    "LZWInitUnpack", "LZWCloseUnpack", "LZWBlockWrite", "LZWBlockRead",
    "Min", "Max", "MulDiv64", "Shr32", "Value", "HexValue", "SwapLong", "Comp",
    "AddPtr", "Filled", "Ltrim", "Rtrim", "NoExtension", "KillComment",
    "FindKeyword", "Versaler", "Strint", "Strreal", "Hex", "ClearStringZ",
    "GetStr", "GetStrSep", "FastSqrt32", "FastSqrt64",
    "LoadIFF256", "LoadPal", "SaveIFF256", "SetPolyWM",
    "TextWidth", "DrawTextInBuffer", "FastText", "FastClipText",
    "GetOptimalColorRGB", "PMVG_AddFont", "PMVG_MoveArea",
}

PLATFORM_UNITS = {
    "PM", "PMUtil", "PM_VESA", "PMVMM", "PMPlay", "PMSound", "PM_VGrph",
    "PMIMath", "PMVMB", "System",
}

def classify(name, unit):
    if name in DROP:
        return "drop"
    if name in WIN32:
        return "win32"
    if name in DIRECTX:
        return "directx"
    if name in AUDIO:
        return "audio"
    if name in TRANSLATE or unit == "PMIMath":
        return "translate"
    if unit in PLATFORM_UNITS:
        return "unclassified"
    return "game"


def parse():
    if not MAP.is_file():
        raise FileNotFoundError(f"linker map not found: {MAP} (run extract_megafile.py first)")
    blob = MAP.read_bytes()
    text_start = blob.find(b"Start  Stop   Length Name")
    pub = blob.find(b"Publics by Value", text_start)
    lines_at = blob.find(b"Line numbers for ", pub)
    units = []
    for m in re.finditer(
        rb"([0-9A-F]+)H\s+([0-9A-F]+)H\s+([0-9A-F]+)H\s+(\S+)\s+(\S+)",
        blob[text_start:pub],
    ):
        start, stop, length, name, klass = m.groups()
        units.append(
            {
                "start": int(start, 16),
                "stop": int(stop, 16),
                "length": int(length, 16),
                "name": name.decode(),
                "class": klass.decode(),
            }
        )

    def unit_of(linear):
        for u in units:
            if u["start"] <= linear <= u["stop"]:
                return u["name"]
        return "?"

    publics = []
    for m in re.finditer(
        rb"([0-9A-F]{4}):([0-9A-F]{4})\s+(\S+)",
        blob[pub:lines_at],
    ):
        seg, off, name = m.groups()
        seg_i, off_i = int(seg, 16), int(off, 16)
        linear = (seg_i << 4) + off_i
        unit = unit_of(linear)
        publics.append(
            {
                "seg": seg_i,
                "off": off_i,
                "linear": linear,
                "name": name.decode("ascii", "replace"),
                "unit": unit,
                "kind": classify(name.decode("ascii", "replace"), unit),
            }
        )
    return units, publics


def far_calls(fn, nxt_linear):
    start = fn["linear"]
    end = min(nxt_linear, start + 0x4000)
    img = image_bytes()
    if end <= start or end > len(img):
        return []
    blob = img[start:end]
    found = []
    i = 0
    while i + 5 <= len(blob):
        if blob[i] == 0x9A:
            ofs = blob[i + 1] | (blob[i + 2] << 8)
            seg = blob[i + 3] | (blob[i + 4] << 8)
            found.append((start + i, (seg - LOAD) & 0xFFFF, ofs))
            i += 5
        else:
            i += 1
    return found


def main():
    units, publics = parse()
    by_lin = {p["linear"]: p for p in publics}
    ordered = sorted(publics, key=lambda p: p["linear"])
    name_at = {(p["seg"], p["off"]): p for p in publics}

    lines = []
    lines.append("# Platform API classification")
    lines.append("")
    lines.append("Load base used by unpack_pklite.py is segment 0x0810. Far pointers in unpacked_image.bin are absolute (unit segment + 0x0810). file is the linker linear address, catalog segment * 16 + offset.")
    lines.append("")
    lines.append("Kinds: drop = disappears in flat C, win32 = file/input/timer/heap, directx = framebuffer present, audio = mixer output, translate = keep the logic in C, game = not an OS call.")
    lines.append("")
    counts = {}
    for p in publics:
        counts[p["kind"]] = counts.get(p["kind"], 0) + 1
    lines.append("Public counts: " + ", ".join(f"{k}={v}" for k, v in sorted(counts.items())))
    lines.append("")

    for kind, title in (
        ("drop", "Drop (CPU mode, banks, DMA, interrupts)"),
        ("win32", "Replace with Win32"),
        ("directx", "Replace with DirectX framebuffer"),
        ("audio", "Replace with an audio device"),
        ("translate", "Translate the routine into C"),
        ("unclassified", "Platform unit, not yet classified"),
    ):
        rows = [p for p in ordered if p["kind"] == kind]
        lines.append(f"## {title} ({len(rows)})")
        lines.append("")
        for p in rows:
            lines.append(
                f"- `{p['name']}`  {p['unit']}  {p['seg']:04X}:{p['off']:04X}  file 0x{p['linear']:X}"
            )
        lines.append("")

    game_units = {}
    for p in publics:
        if p["kind"] == "game":
            game_units.setdefault(p["unit"], 0)
            game_units[p["unit"]] += 1
    lines.append("## Game units (translate, not OS)")
    lines.append("")
    for name, n in game_units.items():
        lines.append(f"- {name}: {n} publics")
    lines.append("")

    # Far calls from a few entry functions, resolved when the target matches a public.
    watch = [
        "TVR_Init", "InitGraphMode", "GetLinearScreen", "RenderFrame",
        "CharacterDemo1", "VESA_SetMode", "VESA_Init", "GoProtected",
        "Load32BitCode", "InitVMM",
    ]
    lines.append("## Far calls from selected functions")
    lines.append("")
    lines.append("Only calls whose target segment is a linked unit are listed. Bytes that look like CALL FAR but land outside the map are omitted.")
    lines.append("")
    unit_by_seg = {u["start"] >> 4: u["name"] for u in units}
    index = {p["name"]: i for i, p in enumerate(ordered)}
    for name in watch:
        hits = [i for i, p in enumerate(ordered) if p["name"] == name]
        if not hits:
            lines.append(f"### {name}")
            lines.append("")
            lines.append("not in publics")
            lines.append("")
            continue
        i = hits[0]
        fn = ordered[i]
        nxt = ordered[i + 1]["linear"] if i + 1 < len(ordered) else fn["linear"] + 0x200
        calls = far_calls(fn, nxt)
        lines.append(
            f"### {name}  {fn['unit']} {fn['seg']:04X}:{fn['off']:04X}  "
            f"file 0x{fn['linear']:X}  span={nxt - fn['linear']} bytes"
        )
        lines.append("")
        kept = 0
        for at, seg, ofs in calls:
            unit = unit_by_seg.get(seg)
            if unit is None:
                continue
            kept += 1
            target = name_at.get((seg, ofs))
            if target:
                label = f"{target['name']} ({target['unit']}, {target['kind']})"
            else:
                label = f"inside {unit}"
            file_lin = (seg << 4) + ofs
            lines.append(f"- at image+{at:05X} -> {seg:04X}:{ofs:04X}  file 0x{file_lin:X}  {label}")
        if kept == 0:
            lines.append("(no far call into a known unit in this span)")
        lines.append("")

    out = ROOT / "develop" / "analysis" / "platform_api.md"
    out.write_text("\n".join(lines), encoding="utf-8")
    print(f"wrote {out} publics={len(publics)} units={len(units)}")
    print("counts", counts)


if __name__ == "__main__":
    main()
