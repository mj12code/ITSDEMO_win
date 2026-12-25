#!/usr/bin/env python3
"""Lift one ndisasm listing to mechanical C.

On success prints one line:
    ok  tmp/decomp_0x<start>_0x<length>.c  TBD=<n>  tbd_=<n>  [src=<name>.cpp  vcxproj=added]
Start is a file offset, decimal or 0x hex. The end is the last reached ret or
retf before the next public, or the next public when no return is reached
(trailing zero padding is dropped).
A TBD-free function whose far/near kind is known is also written under lifted/,
and its <ClCompile> entry is added to lifted/itsdemo_lifted.vcxproj and
lifted/itsdemo_lifted.vcxproj.filters.
"""

from __future__ import annotations

import argparse
import keyword
import os
import re
import subprocess
import sys
from pathlib import Path

from write_lifted_filters import write_lifted_filters

REPO_ROOT = Path(__file__).resolve().parent.parent.parent
TMP_DIR = REPO_ROOT / "tmp"
DISASM = Path(__file__).resolve().parent / "disasm_range.py"
LOAD_SEG = 0x0810

PREFIXES = {0x26, 0x2E, 0x36, 0x3E, 0x64, 0x65, 0x66, 0x67, 0xF0, 0xF2, 0xF3}
REGS = {
    "ax", "bx", "cx", "dx", "si", "di", "bp", "sp",
    "al", "ah", "bl", "bh", "cl", "ch", "dl", "dh",
    "eax", "ebx", "ecx", "edx", "esi", "edi", "ebp", "esp", "ds", "es", "cs", "ss", "fs", "gs",
}
LINE_RE = re.compile(r"^([0-9A-Fa-f]+)\s+([0-9A-Fa-f]+)\s+(\S.*)$")


class Ins:
    def __init__(self, addr: int, raw: bytes, text: str) -> None:
        self.addr = addr
        self.raw = raw
        self.text = text.strip()
        pieces = self.text.split(None, 1)
        self.mnem = pieces[0].lower()
        self.rest = pieces[1] if len(pieces) > 1 else ""


def fail(message: str) -> None:
    print(message, file=sys.stderr)
    raise SystemExit(1)


LISTINGS = 0
LISTINGS_CAP = int(os.environ.get("ITSDEMO_LISTINGS_CAP", "400"))
# The TP runtime error exit (file 0x4DB0F, emitted as RealHalt() by lift()).
# It is a shared leaf: the walker must not descend into it (its error-printing
# tail pulls in hundreds of re-decode targets and explodes the listing cap).
ERROR_EXIT = 0x4DB0F


def ensure_listing(start: int, length: int) -> Path:
    """Disassemble [start, start+length) and return the listing path.

    function_listing re-decodes from every jump target, so a range that is not
    code (a data symbol lifted by mistake) desyncs into thousands of targets and
    each one re-disassembles the rest of the span. LISTINGS caps that.
    """
    global LISTINGS
    LISTINGS += 1
    if LISTINGS > LISTINGS_CAP:
        fail(f"listing explosion at {start:#x}: over {LISTINGS_CAP} re-decodes (not code?)")
    path = TMP_DIR / f"disasm_0x{start:X}_0x{length:X}.lst"
    if path.is_file() and path.stat().st_size > 0:
        return path
    proc = subprocess.run(
        [sys.executable, str(DISASM), str(start), str(length)],
        cwd=REPO_ROOT,
        capture_output=True,
        text=True,
    )
    if proc.returncode != 0 or not path.is_file():
        detail = (proc.stderr or proc.stdout or "").strip()
        fail(detail or f"disasm failed for {start} {length}")
    return path


_IMAGE: bytes | None = None


def _image_bytes() -> bytes:
    global _IMAGE
    if _IMAGE is None:
        _IMAGE = (REPO_ROOT / "data" / "bin" / "unpacked_image.bin").read_bytes()
    return _IMAGE


def normalize_listing_text(text: str) -> str:
    """NDISASM 3.02 prints address-size before REP (`a32 rep stosd`).

    The lifter matches the older order `rep a32 stosd`.
    """
    text = re.sub(
        r"^(cs|ds|es|ss|fs|gs) a32 (rep(?:e|ne)?)\s+",
        r"\1 \2 a32 ",
        text,
    )
    text = re.sub(r"^a32 (rep(?:e|ne)?)\s+", r"\1 a32 ", text)
    text = re.sub(r"^o32 (rep(?:e|ne)?)\s+", r"\1 o32 ", text)
    return text


def parse_listing(path: Path) -> list[Ins]:
    out: list[Ins] = []
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        match = LINE_RE.match(line.strip())
        if not match:
            continue
        addr = int(match.group(1), 16)
        raw = bytes.fromhex(match.group(2))
        out.append(Ins(addr, raw, normalize_listing_text(match.group(3))))
    if not out:
        fail(f"no instructions in {path}")
    # ndisasm's byte column is capped at 8 bytes, but its address column is exact.
    # Rebuild the missing opcode bytes from the image so len(raw) is the real length
    # (9-byte forms such as "mov dword [0x3946],0x7fffffff" otherwise desync the walk).
    image = _image_bytes()
    for i, ins in enumerate(out):
        want = out[i + 1].addr - ins.addr if i + 1 < len(out) else len(ins.raw)
        if 0 < want - len(ins.raw) and ins.addr + want <= len(image):
            ins.raw = image[ins.addr:ins.addr + want]
    return out


def split_ops(text: str) -> list[str]:
    parts: list[str] = []
    buf: list[str] = []
    depth = 0
    for ch in text:
        if ch == "[":
            depth += 1
        elif ch == "]":
            depth -= 1
        if ch == "," and depth == 0:
            parts.append("".join(buf).strip())
            buf = []
        else:
            buf.append(ch)
    tail = "".join(buf).strip()
    if tail:
        parts.append(tail)
    return parts


def imm(text: str) -> str | None:
    body = re.sub(r"^(?:byte|word|dword)\s+", "", text.strip())
    match = re.fullmatch(r"([+-])?0x([0-9A-Fa-f]+)", body)
    if match:
        value = int(match.group(2), 16)
        if match.group(1) == "-":
            value = -value
        if value < 0:
            return f"-0x{-value:x}"
        return f"0x{value:x}"
    if re.fullmatch(r"[+-]?\d+", body):
        return body
    return None


def bp_name(value: int, far: bool) -> str:
    if value < 0:
        return f"l_bp_{-value:x}"
    if value == 0:
        return "l_saved_bp"
    if value == 2:
        return "l_ret_ip"
    if far:
        if value == 4:
            return "l_ret_cs"
        return f"a_bp_{value:x}"
    return f"a_bp_{value:x}"


def note_bp(name: str, value: int, width: int) -> str:
    fn = {1: "mem8", 2: "mem16", 4: "mem32"}.get(width)
    if fn is None:
        return None
    if value < 0:
        expr = f"{fn}(l_ss, (uint16_t)(l_bp - 0x{-value:x}))"
    else:
        expr = f"{fn}(l_ss, (uint16_t)(l_bp + 0x{value:x}))"
    # One BP offset read at two widths needs two macros; otherwise the last width silently wins.
    if name in BP_MACROS and BP_MACROS[name] != expr:
        name = f"{name}_{ {1: 'b', 2: 'w', 4: 'd'}[width] }"
    BP_MACROS[name] = expr
    return name


def mem_expr(inner: str, far: bool, width: int = 2) -> str | None:
    seg: str | None = None
    if ":" in inner:
        seg_name, inner = inner.split(":", 1)
        if seg_name not in REGS:
            return None
        seg = f"l_{seg_name}"
    inner = inner.replace(" ", "")
    if re.fullmatch(r"0x[0-9A-Fa-f]+", inner):
        rendered = imm(inner)
        if rendered is None:
            return None
        fn = {1: "mem8", 2: "mem16", 4: "mem32"}.get(width, "mem16")
        if seg:
            return f"{fn}({seg}, {rendered})"
        return None
    plain = re.fullmatch(r"bp([+-])0x([0-9A-Fa-f]+)", inner)
    if plain and seg in (None, "l_ss"):
        value = int(plain.group(2), 16)
        if plain.group(1) == "-":
            value = -value
        return note_bp(bp_name(value, far), value, width)
    terms: list[str] = []
    addr32 = False
    for piece in re.findall(r"[+-]?[^+\-]+", inner):
        if not piece:
            continue
        sign = "-" if piece.startswith("-") else "+"
        token = piece[1:] if piece[0] in "+-" else piece
        factor = None
        if "*" in token:
            token, scale_text = token.split("*", 1)
            factor = imm(scale_text)
            if factor is None:
                return None
        if token in EREGS:
            addr32 = True
            rendered = f"l_{token}"
        elif token in REGS:
            rendered = f"l_{token}"
        else:
            rendered = imm(token)
            if rendered is None:
                return None
        if factor is not None:
            rendered = f"{rendered} * {factor}"
            addr32 = True
        if not terms:
            terms.append(rendered if sign == "+" else f"-{rendered}")
        else:
            terms.append(f" {sign} {rendered}")
    if not terms:
        return None
    total = "".join(terms)
    if addr32:
        # 67-prefixed [edi]/[ebx+disp32] (nosym_1dc28 menu blit). mem8 truncates
        # the offset to 16 bits; a 640x480 page is 307200 bytes.
        if seg is None:
            seg = "l_ss" if ("l_ebp" in total or "l_esp" in total) else "l_ds"
        fn = {1: "fm8", 2: "fm16", 4: "fm32"}.get(width, "fm16")
        return f"{fn}({seg}, (uint32_t)({total}))"
    if seg is None:
        seg = "l_ss" if "l_bp" in total else "l_ds"
    fn = {1: "mem8", 2: "mem16", 4: "mem32"}.get(width, "mem16")
    return f"{fn}({seg}, (uint16_t)({total}))"


def ea_offset(text: str) -> str | None:
    body = strip_size(text)
    if not (body.startswith("[") and body.endswith("]")):
        return None
    inner = body[1:-1].replace(" ", "")
    if ":" in inner:
        seg_name, inner = inner.split(":", 1)
        if seg_name not in REGS:
            return None
    if re.fullmatch(r"0x[0-9A-Fa-f]+", inner):
        rendered = imm(inner)
        return rendered
    terms: list[str] = []
    for piece in re.findall(r"[+-]?[^+\-]+", inner):
        if not piece:
            continue
        sign = "-" if piece.startswith("-") else "+"
        token = piece[1:] if piece[0] in "+-" else piece
        if token in REGS:
            rendered = f"l_{token}"
        else:
            rendered = imm(token)
            if rendered is None:
                return None
        if not terms:
            terms.append(rendered if sign == "+" else f"-{rendered}")
        else:
            terms.append(f" {sign} {rendered}")
    if not terms:
        return None
    return f"(uint16_t)({''.join(terms)})"


EREGS = {"eax", "ebx", "ecx", "edx", "esi", "edi", "ebp", "esp"}


def ea32_offset(text: str) -> str | None:
    """32-bit lea address under a 0x67 prefix: [reg32 + reg32*scale + disp], no segment. The uint32 wrap is added by the caller."""
    body = strip_size(text)
    if not (body.startswith("[") and body.endswith("]")):
        return None
    inner = re.sub(r"^(?:byte|word|dword)\s+", "", body[1:-1].strip()).replace(" ", "")
    if ":" in inner:
        return None
    terms: list[str] = []
    for piece in re.findall(r"[+-]?[^+\-]+", inner):
        sign = "-" if piece.startswith("-") else "+"
        token = piece[1:] if piece[0] in "+-" else piece
        factor = None
        if "*" in token:
            token, scale_text = token.split("*", 1)
            factor = imm(scale_text)
            if factor is None:
                return None
        if token in EREGS:
            rendered = f"l_{token}"
        else:
            rendered = imm(token)
            if rendered is None:
                return None
        if factor is not None:
            rendered = f"{rendered} * {factor}"
        if not terms:
            terms.append(rendered if sign == "+" else f"-{rendered}")
        else:
            terms.append(f" {sign} {rendered}")
    if not terms:
        return None
    return "".join(terms)


def ea_seg_off(text: str) -> tuple[str, str] | None:
    body = strip_size(text)
    if not (body.startswith("[") and body.endswith("]")):
        return None
    inner = body[1:-1].replace(" ", "")
    seg: str | None = None
    if ":" in inner:
        seg_name, inner = inner.split(":", 1)
        if seg_name not in REGS:
            return None
        seg = f"l_{seg_name}"
    if seg is None:
        # BP-based addresses default to SS; everything else defaults to DS.
        seg = "l_ss" if re.search(r"\bbp\b", inner) else "l_ds"
    off = ea_offset("[" + inner + "]")
    if off is None:
        return None
    return seg, off


# 16-bit functions patch their own immediates through a CS alias (FS/GS =
# CS+SelectorInc). The store offset is the catalog address of the immediate
# field. FS/GS may be retargeted afterwards, and host_ptr32 can resolve
# CS+SelectorInc differently from CS (VR_ObjDr alias 0x1144 collides with a
# PMVMM block selector), so the lift reads the same alias the store used.
class _PatchCtx:
    ins: Ins | None = None
    slots: dict[int, str] = {}
    start: int = 0
    cat: int = 0


_PATCH = _PatchCtx()
_CODE_STORE_RE = re.compile(r"^\[(cs|fs|gs):0x([0-9A-Fa-f]+)\]$", re.I)


def _parse_imm_int(text: str) -> int | None:
    body = re.sub(r"^(?:byte|word|dword)\s+", "", text.strip())
    match = re.fullmatch(r"([+-])?0x([0-9A-Fa-f]+)", body)
    if match:
        value = int(match.group(2), 16)
        return -value if match.group(1) == "-" else value
    if re.fullmatch(r"[+-]?\d+", body):
        return int(body, 10)
    return None


def encoded_imm_size(ins: Ins, value: int, width: int | None) -> int | None:
    raw = ins.raw
    order: list[int] = []
    if width in (1, 2, 4):
        order.append(width)
    for size in (1, 2, 4):
        if size not in order:
            order.append(size)
    for size in order:
        if size > len(raw):
            continue
        tail = int.from_bytes(raw[-size:], "little")
        mask = (1 << (8 * size)) - 1
        if (value & mask) == tail:
            return size
    return None


def opcode_after_prefixes(ins: Ins) -> int | None:
    index = 0
    while index < len(ins.raw) and ins.raw[index] in PREFIXES:
        index += 1
    if index >= len(ins.raw):
        return None
    return ins.raw[index]


def collect_patched_slots(insns: list[Ins], start: int, cat_off: int) -> dict[int, str]:
    if not insns:
        return {}
    span_end = cat_off + (max(ins.addr + len(ins.raw) for ins in insns) - start)
    slots: dict[int, str] = {}
    for ins in insns:
        if ins.mnem != "mov":
            continue
        ops = split_ops(ins.rest)
        if len(ops) != 2:
            continue
        dest = re.sub(r"^(?:byte|word|dword)\s+", "", ops[0].strip(), flags=re.I)
        match = _CODE_STORE_RE.match(dest.replace(" ", ""))
        if match is None:
            continue
        off = int(match.group(2), 16)
        if cat_off <= off < span_end:
            slots[off] = match.group(1).lower()
    return slots


def live_patched_imm(text: str, width: int | None) -> str | None:
    ins = _PATCH.ins
    if ins is None or not _PATCH.slots:
        return None
    value = _parse_imm_int(text)
    if value is None:
        return None
    size = encoded_imm_size(ins, value, width)
    if size is None:
        return None
    field = (_PATCH.cat + (ins.addr - _PATCH.start) + len(ins.raw) - size) & 0xFFFF
    store_seg = _PATCH.slots.get(field)
    if store_seg is None:
        return None
    sel = "l_cs" if store_seg == "cs" else "(uint16_t)(l_cs + g.SelectorInc)"
    if size == 1:
        expr = f"mem8({sel}, 0x{field:x})"
        used = width or 1
        op = opcode_after_prefixes(ins)
        if used > 1 and op in (0x83, 0x6B):
            if used == 2:
                return f"(uint16_t)(int16_t)(int8_t){expr}"
            return f"(uint32_t)(int32_t)(int8_t){expr}"
        return expr
    if size == 2:
        return f"mem16({sel}, 0x{field:x})"
    return f"mem32({sel}, 0x{field:x})"


def operand(text: str, far: bool, width: int | None = None) -> str | None:
    body = re.sub(r"^(?:byte|word|dword)\s+", "", text.strip())
    if body in REGS:
        return f"l_{body}"
    number = imm(text.strip())
    if number is not None and not body.startswith("["):
        live = live_patched_imm(text, width)
        if live is not None:
            return live
        return number
    off = ds_off(body)
    if off is not None:
        used = width or text_width(text)
        if used is None:
            return None
        field = FIELD.get((off, used)) if FIELD_ENABLED else None
        if field is None and used == 4:
            # Unnamed dword in DS: mechanical absolute access, as the 32-bit raw cases did.
            return f"mem32(l_ds, 0x{off:x})"
        if field is None and used == 1:
            return f"mem8(l_ds, 0x{off:x})"
        if field is None and used == 2:
            return f"mem16(l_ds, 0x{off:x})"
        return field
    if body.startswith("[") and body.endswith("]"):
        return mem_expr(body[1:-1], far, width or text_width(text) or 2)
    return None


def rel_target(ins: Ins) -> int | None:
    raw = ins.raw
    index = 0
    while index < len(raw) and raw[index] in PREFIXES:
        index += 1
    if index >= len(raw):
        return None
    op = raw[index]
    nxt = ins.addr + len(raw)
    if op == 0xEB or 0x70 <= op <= 0x7F or op in (0xE0, 0xE1, 0xE2, 0xE3):
        # Capstone keeps the displacement width it consumed in raw; size it from the rest.
        if len(raw) - (index + 1) >= 2:
            if index + 2 >= len(raw):
                return None
            disp = raw[index + 1] | (raw[index + 2] << 8)
            if disp >= 0x8000:
                disp -= 0x10000
        else:
            if index + 1 >= len(raw):
                return None
            disp = raw[index + 1]
            if disp >= 0x80:
                disp -= 0x100
        return nxt + disp
    if op in (0xE8, 0xE9):
        if index + 2 >= len(raw):
            return None
        disp = raw[index + 1] | (raw[index + 2] << 8)
        if disp >= 0x8000:
            disp -= 0x10000
        return nxt + disp
    if op == 0x0F and index + 1 < len(raw) and 0x80 <= raw[index + 1] <= 0x8F:
        if index + 3 >= len(raw):
            return None
        disp = raw[index + 2] | (raw[index + 3] << 8)
        if disp >= 0x8000:
            disp -= 0x10000
        return nxt + disp
    return None


def label(addr: int) -> str:
    return f"L_{addr:08x}"


TABLE_JUMP_PREFIX = bytes.fromhex("2effa5")  # jmp word [cs:di+disp16]
TABLE_JUMP_COUNT = 16  # `and di,0xf` then `add di,di` (01 ff) bound di to 0..30 step 2
FAR_TABLE_JUMP_PREFIX = bytes.fromhex("2effad")  # jmp far [cs:di+disp16]; 4-byte entries
FAR_TABLE_AND = bytes.fromhex("81e70300")  # and di,0x3
FAR_TABLE_SHL = bytes.fromhex("c1e702")  # shl di,2 (di = 0..12 step 4)
FAR_TABLE_COUNT = 4
BX_TABLE_JUMP_PREFIX = bytes.fromhex("2effa7")  # jmp word [cs:bx+disp16]
BX_TABLE_CALL_PREFIX = bytes.fromhex("2eff97")  # call word [cs:bx+disp16] (FF /2: near)
BX_TABLE_ADD_BX = bytes.fromhex("01db")  # add bx,bx
BX_TABLE_ADD_BL = bytes.fromhex("00db")  # add bl,bl (bh stays 0; index = byte*2 mod 256)

# Proven entry lists for tables whose end the in-range heuristic cannot see.
JUMP_TABLE_OVERRIDE: dict[int, list[int]] = {
    # SB driver IRQ handler (0x3D41B): mov bx,[0xa1fa]; add bx,bx; jmp [cs:bx+0x2ab].
    # Table at 0x3D42B has 5 entries; the word at 0x3D435 is code (mov ah,0x14)
    # and stays in range, so the scan would over-read.
    0x3D426: [0x3D491, 0x3D435, 0x3D44E, 0x3D467, 0x3D471],
    # PMPlay song-effect dispatch (near call tables, 16 entries each: the index is
    # a byte shr 4 (0x3B8C2, 0x3BC09) or a small enum (0x3B572); the word after
    # each table stays in range, so the scan would over-read).
    0x3B572: [0x3B5B4, 0x3B5B5, 0x3B5BC, 0x3B5C3, 0x3B5CA, 0x3B5D1, 0x3B5D8, 0x3B5E6,
              0x3B5B4, 0x3B5EC, 0x3B5F3, 0x3B5FA, 0x3B601, 0x3B608, 0x3B60F, 0x3B61A],
    0x3B8C2: [0x3B95E, 0x3B98D, 0x3B98D, 0x3B98D, 0x3B98D, 0x3B98D, 0x3B95E, 0x3B95E,
              0x3B9A0, 0x3B9B6, 0x3B97F, 0x3B95E, 0x3B9CC, 0x3B95E, 0x3B95E, 0x3B95E],
    0x3BC09: [0x3BC24, 0x3BC24, 0x3BC24, 0x3BC24, 0x3BC24, 0x3BC24, 0x3BFA6, 0x3BFBC,
              0x3BC24, 0x3BC24, 0x3BC24, 0x3BFD2, 0x3BC24, 0x3BFDC, 0x3BFEF, 0x3BD79],
}
BX_TABLE_AND = bytes.fromhex("81e3fe00")  # and bx,0xfe (bx = byte offset, 0..254 step 2)
BX_TABLE_MAX = 128  # 0xfe mask allows 128 word indexes; entries past the proven end are not decoded

# Near call tables: the handler `ret` returns to the instruction after the call,
# so the switch dispatches with push(0) + goto/call and the handler rets become
# gotos to the continuation label (call site -> continuation).
CALL_TABLE_CONT: dict[int, int] = {
    0x3B572: 0x3B577,  # song channel volume-curve op on AL
    0x3B8C2: 0x3B8C7,  # song effect dispatch on [di+0x36]>>4
    0x3BC09: 0x3BC0E,  # song effect dispatch on [di+0x36]>>4 (3bbf8 copy)
}
# Call-table targets that are a bare `ret` shared with a jmp table or an exit
# branch: emit the pop+goto inline instead of a goto to the shared label.
CALL_TABLE_INLINE_RET = {0x3B95E, 0x3BC24}
# Call-table targets whose handler is shared with a jmp table and ends in a
# non-trivial ret: lift as its own near function so its ret is a C return.
CALL_TABLE_AS_FUNC = {0x3BD79}
# ret inside a call-table handler -> continuation label (ret_near + goto, not return).
RET_CONT: dict[int, int] = {
    # 0x1431 handlers (volume curve ops, all end in ret; shared rets 0x3B5B4, 0x3B5E9)
    0x3B5B4: 0x3B577, 0x3B5BB: 0x3B577, 0x3B5C2: 0x3B577, 0x3B5C9: 0x3B577,
    0x3B5D0: 0x3B577, 0x3B5D7: 0x3B577, 0x3B5E5: 0x3B577, 0x3B5E8: 0x3B577,
    0x3B5EB: 0x3B577, 0x3B5F2: 0x3B577, 0x3B5F9: 0x3B577, 0x3B600: 0x3B577,
    0x3B607: 0x3B577, 0x3B60E: 0x3B577, 0x3B619: 0x3B577, 0x3B620: 0x3B577,
    # 0x176f handlers
    0x3B98C: 0x3B8C7, 0x3B99F: 0x3B8C7, 0x3B9B5: 0x3B8C7, 0x3B9CB: 0x3B8C7,
    0x3B9D6: 0x3B8C7,  # handler at 0x3B9CC; ret returns to the 0x176f call
    # 0x1a35 handlers
    0x3BFBB: 0x3BC0E, 0x3BFD1: 0x3BC0E, 0x3BFEE: 0x3BC0E, 0x3BFFF: 0x3BC0E,
}
# `jmp` inside a call-table handler that leaves the call's pushed return on the
# stack: the EXE lets a later function ret pop it (running the tail twice); the
# host pops it here and runs the tail once (the tail's writes are idempotent).
JMP_POP_CONT: dict[int, int] = {
    0x3B986: 0x3B8C7,  # 0x3B97F handler else path
    0x3BFD9: 0x3BDDC,  # 0x3BFD2 handler tail
}


# A near callee runs in its caller's CS. The catalog's label segment (for example 2A6D:0000)
# is not a real segment. `e8 0b 00` at 0x2A6C2 in VRWD_DrawListManager (2A6A:0000) lands at
# offset 0x30 of segment 2A6A, so CS:0 is 0x2A6A0 for nosym_2a6d0.
CODE_BASE_OVERRIDE = {
    0x2A6D0: 0x2A6A0,
    # e8 07 00 at 0x2F26B in ForAllWallsDo (2BEC:337C) lands on offset 0x33B5 of segment 2BEC,
    # so CS:0 is 0x2BEC0 for nosym_2f275.
    0x2F275: 0x2BEC0,
}


def code_base(start: int, symbols: "Symbols") -> int:
    # Linear address of CS:0, the same split address_comment uses.
    if start in CODE_BASE_OVERRIDE:
        return CODE_BASE_OVERRIDE[start]
    # The enclosing CODE unit row is the segment base; the previous public can
    # belong to the *prior* unit (PMSound 0x3D180.. sits after `@ PMPlay`).
    for ustart, ustop, u in symbols.units:
        if ustart <= start <= ustop and u["class"] == "CODE":
            return ustart
    public = symbols.by_linear.get(start)
    if public is None:
        # Non-public entry inside a unit: the enclosing code public gives the unit base.
        public = symbols.by_linear.get(lower_bound(start, symbols))
    if public is None:
        return start - (start & 0xF)
    return public["linear"] - public["off"]


def jump_table_map(
    insns: list[Ins], start: int, symbols: "Symbols", image: bytes
) -> dict[int, list[int]]:
    """Map each `jmp [cs:di+disp16]` address to its table targets, linear.

    Entry k is the CS-relative word at disp16 + 2*k, and the index is 0..15 by
    the masked `add di,di`.
    """
    base = code_base(start, symbols)
    by_addr = {ins.addr: ins for ins in insns}
    out: dict[int, list[int]] = {}
    for ins in insns:
        if ins.addr in JUMP_TABLE_OVERRIDE:
            out[ins.addr] = JUMP_TABLE_OVERRIDE[ins.addr]
            continue
        if ins.raw[:3] == FAR_TABLE_JUMP_PREFIX and len(ins.raw) == 5:
            prev = by_addr.get(ins.addr - 3)
            prev2 = by_addr.get(ins.addr - 7)
            if prev is None or prev.raw != FAR_TABLE_SHL or prev2 is None or prev2.raw != FAR_TABLE_AND:
                fail(f"far table jump {ins.addr:#x} is not preceded by and di,3 / shl di,2")
            disp = int.from_bytes(ins.raw[3:5], "little")
            targets = []
            for index in range(FAR_TABLE_COUNT):
                entry = base + disp + 4 * index
                off = int.from_bytes(image[entry:entry + 2], "little")
                seg = int.from_bytes(image[entry + 2:entry + 4], "little")
                if base & 0xF or (seg - LOAD_SEG) & 0xFFFF != base >> 4:
                    fail(f"far table jump {ins.addr:#x} entry {index} is not in CS")
                targets.append(base + off)
            out[ins.addr] = targets
            continue
        if ins.raw[:3] in (BX_TABLE_JUMP_PREFIX, BX_TABLE_CALL_PREFIX) and len(ins.raw) == 5:
            prev = by_addr.get(ins.addr - 4)
            prev2 = by_addr.get(ins.addr - 2)
            if prev is None or prev.raw != BX_TABLE_AND:
                # variant (LoadMusic 0x3B929): xor bx,bx / mov bl,dl / add bx,bx;
                # the 0x3B572 call table uses add bl,bl (bh stays 0)
                if prev2 is None or prev2.raw not in (BX_TABLE_ADD_BX, BX_TABLE_ADD_BL):
                    fail(f"bx table jump {ins.addr:#x} is not preceded by and bx,0xfe or add bx,bx")
            disp = int.from_bytes(ins.raw[3:5], "little")
            limit = next_public_linear(start, symbols, len(image))
            lo = lower_bound(start, symbols)
            targets = []
            # The table ends at the first word whose target leaves [lo, limit). lo admits the
            # pre-entry tail (nosym_2f275: entry 7 is 0x33b1, the `add si,[gs:si+2]` at 0x2F271).
            for index in range(BX_TABLE_MAX):
                entry = base + disp + 2 * index
                dest = base + int.from_bytes(image[entry:entry + 2], "little")
                if not lo <= dest < limit:
                    break
                targets.append(dest)
            if not targets:
                fail(f"bx table jump {ins.addr:#x} has no in-function entry")
            out[ins.addr] = targets
            continue
        if ins.raw[:3] != TABLE_JUMP_PREFIX or len(ins.raw) != 5:
            continue
        prev = by_addr.get(ins.addr - 2)
        if prev is None or prev.raw != bytes.fromhex("01ff"):
            fail(f"table jump {ins.addr:#x} is not preceded by add di,di")
        disp = int.from_bytes(ins.raw[3:5], "little")
        out[ins.addr] = [
            base + int.from_bytes(image[base + disp + 2 * index:base + disp + 2 * index + 2], "little")
            for index in range(TABLE_JUMP_COUNT)
        ]
    return out


def function_listing(
    start: int, symbols: Symbols, image: bytes
) -> tuple[int, list[Ins], dict[int, list[int]]]:
    """Return (limit, instructions, jump tables) for the function at start.

    The linear sweep from start can desync on inline jump tables, so each
    table target is decoded from its own address and merged by address.
    """
    if start < 0 or start >= len(image):
        fail(f"start {start:#x} outside image")
    limit = next_public_linear(start, symbols, len(image))
    if limit <= start:
        fail(f"no end after {start:#x}")
    lo = lower_bound(start, symbols)
    insns = parse_listing(ensure_listing(start, limit - start))
    decoded = {start}
    while True:
        tables = jump_table_map(insns, start, symbols, image)
        # Backward jumps (not calls) may land in the tail before the entry.
        # Forward jumps can land mid-instruction in an inline data island; the
        # linear sweep desyncs there, so re-decode from such targets too.
        back = set()
        fwd = set()
        covered = {ins.addr for ins in insns}
        for ins in insns:
            if ins.mnem != "call" and is_near_call_or_jmp(ins):
                rel = rel_target(ins)
                if rel is None:
                    continue
                if lo <= rel < start:
                    back.add(rel)
                elif start <= rel < limit and rel not in covered:
                    fwd.add(rel)
        fresh = sorted(({dest for dests in tables.values() for dest in dests} | back | fwd) - decoded)
        fresh = [dest for dest in fresh if dest != ERROR_EXIT]
        if not fresh:
            break
        for dest in fresh:
            if not lo <= dest < limit:
                fail(f"jump target {dest:#x} is outside [{lo:#x}, {limit:#x})")
            decoded.add(dest)
            insns.extend(parse_listing(ensure_listing(dest, limit - dest)))
    by_addr = {ins.addr: ins for ins in insns}
    return limit, [by_addr[addr] for addr in sorted(by_addr)], tables


def is_far_call(ins: Ins) -> bool:
    raw = ins.raw
    index = 0
    while index < len(raw) and raw[index] in PREFIXES:
        index += 1
    return index < len(raw) and raw[index] == 0x9A


def far_imm(ins: Ins) -> tuple[int, int] | None:
    """Segment:offset of a 9A/EA far immediate, decoded from the opcode bytes.

    NDISASM 3.02 prints `call word 0x55b0:word 0x0`, so the listing text is not
    a stable source for the pointer.
    """
    raw = ins.raw
    index = 0
    while index < len(raw) and raw[index] in PREFIXES:
        index += 1
    if index + 5 > len(raw) or raw[index] not in (0x9A, 0xEA):
        return None
    off = raw[index + 1] | (raw[index + 2] << 8)
    seg = raw[index + 3] | (raw[index + 4] << 8)
    return seg, off


SIZE_PREFIX_TOKENS = ("o32", "o16", "a32", "a16")


def eff_mnem(ins: Ins) -> str:
    """Mnemonic with ndisasm size-override prefixes unwrapped ("o32 jns" -> "jns")."""
    mnem = ins.mnem
    if mnem in SIZE_PREFIX_TOKENS:
        sub = ins.rest.split(None, 1)
        if sub and sub[0].lower() in BRANCH_TOKENS:
            return sub[0].lower()
    return mnem


def is_near_call_or_jmp(ins: Ins) -> bool:
    # BRANCH_TOKENS is the single source of truth for "this transfers control",
    # so a mnemonic cannot be missing here and silently drop a target from the
    # listing (loope/loopne were, and every loop built on them was cut short).
    return rel_target(ins) is not None and eff_mnem(ins) in BRANCH_TOKENS


JCC = {
    "jz": "==", "je": "==", "jnz": "!=", "jne": "!=",
    "jl": "<", "jnge": "<", "jge": ">=", "jnl": ">=",
    "jle": "<=", "jng": "<=", "jg": ">", "jnle": ">",
    "jb": "<u", "jnae": "<u", "jc": "<u",
    "jae": ">=u", "jnb": ">=u", "jnc": ">=u",
    "jbe": "<=u", "jna": "<=u", "ja": ">u", "jnbe": ">u",
    "js": "<0", "jns": ">=0",
}

BRANCH_TOKENS = set(JCC) | {
    "jmp", "call", "ret", "retf", "loop",
    "loope", "loopz", "loopne", "loopnz", "jcxz", "jecxz",
    "jo", "jno", "jp", "jpe", "jnp", "jpo",
}


def jcc_test(mnem: str, flags: tuple) -> str:
    op = JCC.get(mnem)
    if op is None or not flags:
        return f"tbd_{mnem}"
    kind = flags[0]
    # flags carries the operand width as its last element. Missing means 2 bytes.
    if kind == "val":
        value = flags[1]
        bits = 32 if len(flags) > 2 and flags[2] == 4 else 16
        if op == "==":
            return f"{value} == 0"
        if op == "!=":
            return f"{value} != 0"
        if op == "<0":
            return f"(int{bits}_t)({value}) < 0"
        if op == ">=0":
            return f"(int{bits}_t)({value}) >= 0"
        return f"tbd_{mnem}"
    left, right = flags[1], flags[2]
    bits = 32 if len(flags) > 3 and flags[3] == 4 else 16
    signed = f"(int{bits}_t)"
    unsigned = f"(uint{bits}_t)"
    cast = unsigned if op.endswith("u") else signed
    rel = op[:-1] if op.endswith("u") else op
    return f"{cast}({left}) {rel} {cast}({right})"


ENTRY = 0x713C
DATA_SEG = 0x4FAC
SRC_DIR = REPO_ROOT / "lifted"
# --no-src clears this: a survey pass writes only tmp/decomp_*.c and never
# touches lifted/global.h, lifted/calls.h, lifted/<name>.cpp or itsdemo_lifted.vcxproj.
WRITE_SRC = True
BYTE_REGS = {"al", "ah", "bl", "bh", "cl", "ch", "dl", "dh"}
WORD_REGS = {
    "ax", "bx", "cx", "dx", "si", "di", "bp", "sp", "ds", "es", "cs", "ss",
}
DWORD_REGS = {"eax", "ebx", "ecx", "edx", "esi", "edi", "ebp", "esp"}
CPP_WORDS = {
    "alignas", "alignof", "and", "and_eq", "asm", "auto", "bitand", "bitor",
    "bool", "break", "case", "catch", "char", "char8_t", "char16_t", "char32_t",
    "class", "compl", "concept", "const", "consteval", "constexpr", "constinit",
    "const_cast", "continue", "co_await", "co_return", "co_yield", "decltype",
    "default", "delete", "do", "double", "dynamic_cast", "else", "enum",
    "explicit", "export", "extern", "false", "float", "for", "friend", "goto",
    "if", "inline", "int", "long", "mutable", "namespace", "new", "noexcept",
    "not", "not_eq", "nullptr", "operator", "or", "or_eq", "private",
    "protected", "public", "register", "reinterpret_cast", "requires", "return",
    "short", "signed", "sizeof", "static", "static_assert", "static_cast",
    "struct", "switch", "template", "this", "thread_local", "throw", "true",
    "try", "typedef", "typeid", "typename", "union", "unsigned", "using",
    "virtual", "void", "volatile", "wchar_t", "while", "xor", "xor_eq",
    "enter", "leave", "push", "pop", "mem8", "mem16", "ds16", "add8", "add16",
    "adc8", "adc16", "sub8", "sub16", "sbb8", "sbb16", "neg8", "neg16",
    "inc8", "inc16", "dec8", "dec16", "imul16", "flags_log8", "flags_log16",
    "flags_sub8", "flags_sub16", "rep_movsb", "rep_movsb_a32", "rep_movsw_a32", "rep_stosb", "rep_stosb32", "repne_scasb", "repe_scasb", "repne_movsb_a32", "repne_movsw_a32", "int4b", "FAR", "DataSeg", "g", "cpu",
    "tmp", "tmp2", "arena",
    "mem32", "add32", "adc32", "sub32", "sbb32", "flags_sub32", "flags_log32", "store32",
    "fm8", "fm16", "fm32",
}
# Call-site comments already named in develop/analysis/tp_abi.md and develop/analysis/tp_runtime.md.
CALL_NOTES = {
    0x4E7F1: "source, destination, count",
    0x4E91E: "earlier far, later far",
    0x4E938: "earlier far, next far, count",
    0x4E99D: "earlier far, later far",
    0x4EA0F: "earlier far, later far",
    0x4E809: "dx:ax, bx:cx",
    0x4E846: "dx:ax, bx:cx",
    0x4522A: "earlier far, later far",
    0x44AEF: "earlier dword, later dword",
    0x44B0B: "earlier dword, later dword",
}
# bp slots for unpacked 0x4E7F1, from the retf 0xA order in develop/analysis/tp_runtime.md.
SLOT_NOTES = {
    0x4E7F1: {
        0x6: "count",
        0x8: "destination offset",
        0xA: "destination segment",
        0xC: "source offset",
        0xE: "source segment",
    },
}
JCC_COND = {
    "jz": "l_zf", "je": "l_zf",
    "jnz": "!l_zf", "jne": "!l_zf",
    "js": "l_sf", "jns": "!l_sf",
    "jb": "l_cf", "jnae": "l_cf", "jc": "l_cf",
    "jae": "!l_cf", "jnb": "!l_cf", "jnc": "!l_cf",
    "jbe": "(l_cf || l_zf)", "jna": "(l_cf || l_zf)",
    "ja": "(!l_cf && !l_zf)", "jnbe": "(!l_cf && !l_zf)",
    "jl": "(l_sf != l_of)", "jnge": "(l_sf != l_of)",
    "jge": "(l_sf == l_of)", "jnl": "(l_sf == l_of)",
    "jle": "(l_zf || (l_sf != l_of))", "jng": "(l_zf || (l_sf != l_of))",
    "jg": "(!l_zf && (l_sf == l_of))", "jnle": "(!l_zf && (l_sf == l_of))",
}
BRANCH_FALL = set(JCC_COND) | {
    "jo", "jno", "jp", "jpe", "jnp", "jpo",
    "loop", "loope", "loopz", "loopne", "loopnz",
    "jcxz", "jecxz",
}
FIELD: dict[tuple[int, int], str] = {}
# Functions that run with DS != DATA: the PMPlay song service (422F:25F2) does
# `mov ds,[0xa1da]` (DS := the Song block segment) and its callees inherit it.
# For these, absolute DS operands must lift as mem*(l_ds, off); g.<name> would
# hardcode the DATA segment and read the wrong block (the song channel count
# at Song+0x14 vs DATA+0x14 drove the service loop past the Song block).
DSREL_FUNCS = {0x3C7E2, 0x3C09C, 0x3BBF8, 0x3B776, 0x3C498, 0x3C589, 0x3C6A2,
               0x3B391}
FIELD_ENABLED = True
BP_MACROS: dict[str, str] = {}
CALLS: list[tuple[str, bool]] = []


def valid_ident(name: str) -> bool:
    if not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", name):
        return False
    if keyword.iskeyword(name) or name in CPP_WORDS:
        return False
    return True


class Symbols:
    def __init__(self) -> None:
        from catalog_api import parse

        units, publics = parse()
        self.by_linear = {p["linear"]: p for p in publics}
        # Segment table rows: a unit's catalog segment is start >> 4 and every
        # address in [start, stop] belongs to that unit.
        self.units = sorted((u["start"], u["stop"], u) for u in units)
        counts: dict[str, int] = {}
        for p in publics:
            counts[p["name"]] = counts.get(p["name"], 0) + 1
        self.counts = counts
        self.ident: dict[int, str] = {}
        for p in publics:
            self.ident[p["linear"]] = self._ident(p)
        # Code at 0x7875 is the MOVIE frame proc; the MAP name MOVIE_FrameProc is the DATA slot.
        self.ident[0x7875] = "MOVIE_FrameProc"
        data = next(u for u in units if u["name"] == "DATA")
        self.data_size = data["length"]
        self.data_pubs = sorted(
            (p["off"], p["name"]) for p in publics if p["unit"] == "DATA"
        )
        image = (REPO_ROOT / "data" / "bin" / "unpacked_image.bin").read_bytes()
        targets = set()
        i = 0
        while i + 5 <= len(image):
            if image[i] == 0x9A:
                off = image[i + 1] | (image[i + 2] << 8)
                seg = image[i + 3] | (image[i + 4] << 8)
                cat = (seg - LOAD_SEG) & 0xFFFF
                targets.add((cat << 4) + off)
                i += 5
            else:
                i += 1
        self.far_targets = targets
        # e8 rel16 target is linear i + 3 + rel: the caller's CS base cancels in the image.
        self.near_targets = {
            i + 3 + int.from_bytes(image[i + 1:i + 3], "little", signed=True)
            for i in range(len(image) - 2)
            if image[i] == 0xE8
        }

    def _ident(self, public: dict) -> str:
        raw = public["name"]
        if not valid_ident(raw) or self.counts[raw] > 1:
            return f"nosym_{public['linear']:x}"
        return raw

    def raw_comment(self, linear: int) -> str | None:
        public = self.by_linear.get(linear)
        if public is None:
            return None
        if self.ident[linear] == public["name"]:
            return None
        return public["name"]

    def unit_at(self, linear: int) -> dict | None:
        """The segment-table row that contains this catalog address."""
        best = None
        for start, stop, unit in self.units:
            if start <= linear <= stop:
                best = unit
            elif start > linear:
                break
        return best


def far_linear(seg: int, off: int) -> int:
    cat = (seg - LOAD_SEG) & 0xFFFF
    return (cat << 4) + off


def strip_size(text: str) -> str:
    return re.sub(r"^(?:byte|word|dword)\s+", "", text.strip())


def text_width(text: str) -> int | None:
    body = text.strip()
    if body.startswith("byte"):
        return 1
    if body.startswith("word"):
        return 2
    if body.startswith("dword"):
        return 4
    plain = strip_size(body)
    if plain in BYTE_REGS:
        return 1
    if plain in WORD_REGS:
        return 2
    if plain in DWORD_REGS:
        return 4
    return None


def leading_prefixes(ins: Ins) -> set[int]:
    found: set[int] = set()
    for byte in ins.raw:
        if byte not in PREFIXES:
            break
        found.add(byte)
    return found


def op_width(ins: Ins, texts: list[str]) -> int | None:
    """Operand width in bytes. Immediates are skipped. A byte operand stays 1. Otherwise a 0x66 prefix makes it 4."""
    found: list[int] = []
    for text in texts:
        if imm(text) is not None:
            continue
        width = text_width(text)
        if width:
            found.append(width)
    if 1 in found:
        return 1
    if 0x66 in leading_prefixes(ins):
        return 4
    return found[0] if found else None


def ds_off(text: str) -> int | None:
    body = strip_size(text)
    match = re.fullmatch(r"\[(0x[0-9A-Fa-f]+)\]", body)
    if not match:
        return None
    return int(match.group(1), 16)


def collect_accesses(insns: list[Ins]) -> dict[int, set[int]]:
    found: dict[int, set[int]] = {}

    def add(text: str, width: int | None) -> None:
        off = ds_off(text)
        if off is None or width not in (1, 2, 4):
            return
        found.setdefault(off, set()).add(width)

    for ins in insns:
        ops = split_ops(ins.rest) if ins.rest else []
        mnem = ins.mnem
        if mnem == "imul" and len(ops) >= 2:
            add(ops[1], text_width(ops[0]) or text_width(ops[1]))
            continue
        if mnem in ("inc", "dec", "not", "neg", "push", "pop") and len(ops) == 1:
            add(ops[0], text_width(ops[0]))
            continue
        if mnem in ("mov", "xor", "or", "and", "add", "sub", "adc", "sbb", "cmp") and len(ops) == 2:
            width = text_width(ops[0]) or text_width(ops[1])
            add(ops[0], width)
            add(ops[1], width)
    return found


def load_saved_accesses(path: Path) -> dict[int, set[int]]:
    found: dict[int, set[int]] = {}
    if not path.is_file():
        return found
    for match in re.finditer(
        r"/\* w ([0-9A-Fa-f]+) ([124]) \*/",
        path.read_text(encoding="utf-8"),
    ):
        found.setdefault(int(match.group(1), 16), set()).add(int(match.group(2)))
    return found


def load_saved_fields(path: Path) -> dict[int, tuple[int, str, bool]]:
    """offset -> (width, name, is_array) for the fields already declared in global.h.

    The struct is packed and the fields are emitted in increasing offset order
    from 0, so the offsets follow from the declaration order. The layout is
    monotone: a field that is already declared keeps its offset, width and name,
    because other lifted files reference that name. A new access that is narrower
    or wider, or that starts inside the field, is emitted as a cast into it.
    """
    fields: dict[int, tuple[int, str, bool]] = {}
    if not path.is_file():
        return fields
    base_types = {"uint8_t": 1, "uint16_t": 2, "uint32_t": 4}
    off = 0
    for line in path.read_text(encoding="utf-8").splitlines():
        match = re.match(
            r"    (uint8_t|uint16_t|uint32_t) ([A-Za-z_][A-Za-z0-9_]*)(?:\[(0x[0-9A-Fa-f]+|\d+)\])?;",
            line,
        )
        if not match:
            continue
        is_array = match.group(3) is not None
        count = int(match.group(3), 0) if is_array else base_types[match.group(1)]
        fields[off] = (count, match.group(2), is_array)
        off += count
    return fields


def merge_access(dest: dict[int, set[int]], src: dict[int, set[int]]) -> None:
    for off, widths in src.items():
        dest.setdefault(off, set()).update(widths)


def ret_imm(text: str) -> int | None:
    body = text.strip()
    if not body:
        return 0
    rendered = imm(body)
    if rendered is None or rendered.startswith("-"):
        return None
    return int(rendered, 16) if rendered.startswith("0x") else int(rendered, 10)


def function_kind(insns: list[Ins], start: int, symbols: Symbols) -> tuple[bool | None, str, int | None]:
    for ins in insns:
        if ins.mnem == "retfd":
            return True, "far retfd", 0
        if ins.mnem == "retf":
            extra = ins.rest.strip()
            note = f"far retf {extra}".strip()
            return True, note, ret_imm(ins.rest)
        if ins.mnem == "ret":
            extra = ins.rest.strip()
            note = f"near ret {extra}".strip()
            return False, note, ret_imm(ins.rest)
    if start == ENTRY or start in symbols.far_targets:
        return True, "far", 0
    if start in symbols.near_targets:
        return False, "near call (e8 evidence, no ret)", 0
    return None, "near/far unknown", 0


def arg_line(start: int, far: bool | None, ret_n: int | None) -> str | None:
    if far is None or not ret_n:
        return None
    base = 6 if far else 4
    notes = SLOT_NOTES.get(start, {})
    parts = []
    off = base
    while off < base + ret_n:
        slot = f"a_bp_{off:x}"
        if off in notes:
            slot = f"{slot} {notes[off]}"
        parts.append(slot)
        off += 2
    return "args " + ", ".join(parts)


def hide_check(accesses: dict[int, set[int]], pubs: list[tuple[int, str]]) -> str | None:
    pub_offs = [off for off, _name in pubs]
    for off, widths in accesses.items():
        for width in widths:
            for pub in pub_offs:
                if off < pub < off + width:
                    return f"access {off:#x} width {width} covers public {pub:#x}"
    # One field per offset, sized by its widest access; narrower accesses at
    # the same offset read or write the low bytes of that field.
    # A field is sized by the widest access that fits before the next offset.
    # A wider access at the same offset reads the bytes after it through a cast.
    starts = sorted(off for off, widths in accesses.items() if widths)
    for off, nxt in zip(starts, starts[1:]):
        if off + min(accesses[off]) <= nxt:
            continue
        # A wide access that runs past the next offset is allowed only when the
        # next access lies wholly inside it (the segment word of a far pointer).
        if off + max(accesses[off]) >= nxt + max(accesses[nxt]):
            continue
        return f"overlapping accesses {off:#x} and {nxt:#x}"
    return None


def take_name(used: set[str], off: int, width: int | None, pubs: dict[int, str]) -> tuple[str, str | None]:
    raw = pubs.get(off)
    if width == 1:
        auto = f"b_{off:04x}"
    elif width == 2:
        auto = f"w_{off:04x}"
    elif width == 4:
        auto = f"d_{off:04x}"
    else:
        auto = f"unknown_{off:04x}"
    if raw and valid_ident(raw) and raw not in used:
        used.add(raw)
        return raw, None
    name = auto
    while name in used:
        name += "_"
    used.add(name)
    return name, raw


def build_globals(
    accesses: dict[int, set[int]],
    symbols: Symbols,
) -> dict[tuple[int, int], str]:
    hidden = hide_check(accesses, symbols.data_pubs)
    if hidden:
        fail(hidden)
    pubs = {off: name for off, name in symbols.data_pubs}
    prot = load_saved_fields(SRC_DIR / "global.h")
    used: set[str] = set(CPP_WORDS) | {name for _width, name, _arr in prot.values()}
    lines = [
        "#pragma once",
        "#include <stddef.h>",
        "#include <stdint.h>",
        "/* DATA catalog 4FAC, file 0x4FAC0, pack 1 */",
        "#pragma pack(push, 1)",
        "struct DataSeg {",
    ]
    asserts = [f"static_assert(sizeof(DataSeg) == 0x{symbols.data_size:x}, \"DATA span\");"]
    expr: dict[tuple[int, int], str] = {}
    pos = 0
    end = symbols.data_size
    events = set(pubs) | set(accesses) | set(prot) | {end}
    # A public symbol, an already declared field, or the DATA end bounds a new
    # field: an access that starts inside a field is emitted as a cast into it,
    # so it must not split the field and drop the name other lifts use.
    pub_events = set(pubs) | set(prot) | {end}

    def c_type(width: int) -> str:
        return {1: "uint8_t", 2: "uint16_t", 4: "uint32_t"}[width]

    def emit_field(pos: int, width: int, name: str, raw: str | None, array: bool = False) -> None:
        covered = [o for o in sorted(accesses) if pos <= o < pos + width]
        comment = "".join(f" /* w {o:x} {w} */" for o in covered for w in sorted(accesses[o]))
        if raw and raw != name:
            comment = f" /* symbol {raw} */" + comment
        if array or width > 4:
            lines.append(f"    uint8_t {name}[{width}];{comment}")
        else:
            lines.append(f"    {c_type(width)} {name};{comment}")
        for o in covered:
            for w in sorted(accesses[o]):
                if o == pos and w == width and not array:
                    expr[(o, w)] = f"g.{name}"
                elif w == 1 and (array or o > pos):
                    expr[(o, w)] = f"g.{name}[{o - pos}]"
                elif o == pos:
                    expr[(o, w)] = f"(*({c_type(w)} *)&g.{name})"
                else:
                    expr[(o, w)] = f"(*({c_type(w)} *)((uint8_t *)&g.{name} + {o - pos}))"
        asserts.append(f"static_assert(offsetof(DataSeg, {name}) == 0x{pos:x}, \"{name}\");")

    while pos < end:
        saved = prot.get(pos)
        if saved:
            width, name, is_array = saved
            emit_field(pos, width, name, pubs.get(pos), is_array)
            pos += width
            continue
        inside = [o for o in prot if o < pos < o + prot[o][0]]
        if inside:
            pos = inside[0] + prot[inside[0]][0]
            continue
        widths = accesses.get(pos)
        if widths:
            pub_next = min(o for o in pub_events if o > pos)
            width = max((w for w in widths if pos + w <= pub_next), default=max(widths))
            name, raw = take_name(used, pos, width, pubs)
            emit_field(pos, width, name, raw)
            pos += width
            continue
        nxt = min(o for o in events if o > pos)
        name, raw = take_name(used, pos, None, pubs)
        emit_field(pos, nxt - pos, name, raw, True)
        pos = nxt
    lines.extend([
        "};",
        "#pragma pack(pop)",
        "extern DataSeg g;",
        "",
    ])
    header = "\n".join(lines)
    body = "\n".join([
        "#include \"global.h\"",
        "",
        "DataSeg g;",
        "",
        *asserts,
        "",
    ])
    if WRITE_SRC:
        SRC_DIR.mkdir(parents=True, exist_ok=True)
        write_if_changed(SRC_DIR / "global.h", header)
        write_if_changed(SRC_DIR / "global.cpp", body)
    return expr


def sized_src(op_text: str, rendered: str, width: int) -> str:
    if op_text.strip().startswith("byte") and width == 2:
        return f"(uint16_t)(int16_t)({rendered})"
    if op_text.strip().startswith("byte") and width == 1:
        return f"(uint8_t)({rendered})"
    return rendered


def lift(
    insns: list[Ins], start: int, symbols: Symbols, jump_tables: dict[int, list[int]]
) -> str:
    far, kind_note, ret_n = function_kind(insns, start, symbols)
    BP_MACROS.clear()
    CALLS.clear()
    targets = set()
    for ins in insns:
        if is_near_call_or_jmp(ins) and ins.mnem != "call":
            dest = rel_target(ins)
            if dest is not None:
                targets.add(dest)
    for dests in jump_tables.values():
        targets.update(dests)
    # Synthetic gotos (call-table handler rets / jmps) need their label emitted.
    targets.update(RET_CONT.values())
    targets.update(JMP_POP_CONT.values())
    targets.update(CALL_TABLE_CONT.values())
    by_addr = {ins.addr: ins for ins in insns}
    for ins in insns:
        cont = retf_call_continuation(ins, by_addr, start, symbols)
        if cont is not None:
            targets.add(cont)
    # The body may start with a tail below the entry; the C body enters at the entry label.
    enters_later = min(ins.addr for ins in insns) < start
    if enters_later:
        targets.add(start)
    lines: list[str] = []
    flags: tuple = ()
    flags_from_call = False
    _PATCH.ins = None
    _PATCH.start = start
    _PATCH.cat = catalog_pair(start, symbols)[1]
    _PATCH.slots = collect_patched_slots(insns, start, _PATCH.cat)

    def emit(stmt: str) -> None:
        lines.append(f"    {stmt}")

    def emit_hi_note(ops: list[str], width: int | None) -> None:
        # Only esp is low-word in the runtime (see Lo16Ref in runtime.h);
        # esi/edi/ebp are full Reg32, so a 32-bit op on them needs no note.
        if width == 4 and any(strip_size(op).lower() == "esp" for op in ops):
            emit("/* esp: high word not modeled; low word is used */")

    def tbd(ins: Ins) -> None:
        if ins.raw[:2] == bytes.fromhex("668b"):
            ops = split_ops(ins.rest)
            if len(ops) == 2 and strip_size(ops[0]).lower() in ("ecx", "edi"):
                source = strip_size(ops[1])
                if source.startswith("[") and source.endswith("]"):
                    inner = source[1:-1]
                    if re.fullmatch(r"0x[0-9A-Fa-f]+", inner.replace(" ", "")):
                        inner = f"ds:{inner}"
                    src = mem_expr(inner, far, 2)
                else:
                    src = operand(ops[1], far, 2)
                if src is not None:
                    emit(f"l_{strip_size(ops[0]).lower()[1:]} = {src};")
                    return
        if ins.raw == bytes.fromhex("6652"):
            emit("push32(l_edx);")
            return
        if ins.raw == bytes.fromhex("6657"):
            emit("push32_di();")
            return
        if ins.raw == bytes.fromhex("665a"):
            emit("l_edx = pop32();")
            return
        if ins.raw == bytes.fromhex("665f"):
            emit("pop32_di();")
            return
        if ins.raw == bytes.fromhex("60"):
            emit("pusha16();")
            return
        if ins.raw == bytes.fromhex("61"):
            emit("popa16();")
            return
        if ins.raw == bytes.fromhex("6660"):
            emit("pushad32();")
            return
        if ins.raw == bytes.fromhex("6661"):
            emit("popad32();")
            return
        if ins.raw == bytes.fromhex("66262b7f2c"):
            emit("sub32_di_mem(l_es, (uint16_t)(l_bx + 0x2c));")
            return
        if ins.raw == bytes.fromhex("6631d2"):
            emit("l_edx = 0;")
            emit("flags_log32(0);")
            return
        if ins.raw == bytes.fromhex("6689db"):
            emit("/* mov ebx,ebx: ebx high word is not modeled; low word unchanged */")
            return
        if ins.raw == bytes.fromhex("6689fb"):
            emit("/* mov ebx,edi: ebx and edi high words are not modeled; low word copied */")
            emit("l_bx = l_di;")
            return
        if ins.raw == bytes.fromhex("99"):
            emit("l_dx = (l_ax & 0x8000) ? 0xFFFFu : 0x0000u;")
            return
        if ins.raw == bytes.fromhex("6689c1"):
            emit("l_cx = l_ax;")
            return
        if ins.raw == bytes.fromhex("6689c3"):
            emit("/* mov ebx,eax: ebx and eax high words are not modeled; low word copied */")
            emit("l_bx = l_ax;")
            return
        if ins.raw == bytes.fromhex("6629c8"):
            emit("l_ax = sub16(l_ax, l_cx);")
            return
        if ins.raw == bytes.fromhex("6629d3"):
            emit("l_bx = sub16(l_bx, l_dx);")
            return
        if ins.raw == bytes.fromhex("66f7df"):
            emit("/* neg edi: high word of EDI is not modeled; low word negated with neg16. 32-bit CF/ZF/SF/OF (bit 31) are not modeled */")
            emit("l_di = neg16(l_di);")
            return
        if ins.raw == bytes.fromhex("6689d7"):
            emit("l_di = l_dx;")
            return
        if ins.raw == bytes.fromhex("6689d8"):
            emit("l_ax = l_bx;")
            return
        if ins.raw == bytes.fromhex("66c1e010"):
            emit("l_eax = (uint32_t)(l_eax << 0x10);")
            emit("flags_log32(l_eax);")
            return
        if ins.raw == bytes.fromhex("660facd010"):
            emit("l_eax = (uint32_t)((l_eax << 0x10) | (l_edx >> 0x10));")
            emit("flags_log32(l_eax);")
            return
        if ins.raw == bytes.fromhex("660fa4c210"):
            emit("l_edx = (uint32_t)((l_edx << 0x10) | (l_eax >> 0x10));")
            emit("flags_log32(l_edx);")
            return
        if ins.raw == bytes.fromhex("660facd00f"):
            emit("shrd32_eax_edx(l_eax, l_edx, 0xf);")
            return
        if ins.raw == bytes.fromhex("660fa4c20f"):
            emit("shld32_edx_eax(l_edx, l_eax, 0xf);")
            return
        if ins.raw == bytes.fromhex("6689f8"):
            emit("/* mov eax,edi: eax and edi high words are not modeled; low word copied */")
            emit("l_ax = l_di;")
            return
        if ins.raw == bytes.fromhex("6699"):
            emit("l_edx = (uint32_t)((int32_t)l_eax >> 31);")
            return
        if ins.raw == bytes.fromhex("66f73eb438"):
            emit("idiv32_edx_eax(l_edx, l_eax, mem32(l_ds, 0x38b4));")
            return
        if ins.raw == bytes.fromhex("66f72eb438"):
            emit("imul32_edx_eax(l_edx, l_eax, mem32(l_ds, 0x38b4));")
            return
        if ins.raw == bytes.fromhex("6626f76f04"):
            emit("imul32_edx_eax(l_edx, l_eax, mem32(l_es, (uint16_t)(l_bx + 0x4)));")
            return
        if ins.raw == bytes.fromhex("6626f76f1c"):
            emit("imul32_edx_eax(l_edx, l_eax, mem32(l_es, (uint16_t)(l_bx + 0x1c)));")
            return
        if ins.raw == bytes.fromhex("6626f76f10"):
            emit("imul32_edx_eax(l_edx, l_eax, mem32(l_es, (uint16_t)(l_bx + 0x10)));")
            return
        if ins.raw == bytes.fromhex("6626f77f10"):
            emit("idiv32_edx_eax(l_edx, l_eax, mem32(l_es, (uint16_t)(l_bx + 0x10)));")
            return
        if ins.raw == bytes.fromhex("66f7f9"):
            emit("idiv32_dxax_bxcx(l_dx, l_ax, l_bx, l_cx);")
            return
        if ins.raw == bytes.fromhex("66f7e9"):
            emit("imul32_dxax_bxcx(l_dx, l_ax, l_bx, l_cx);")
            return
        if ins.raw == bytes.fromhex("668bca"):
            emit("l_cx = l_dx;")
            return
        if ins.raw == bytes.fromhex("d1d2"):
            emit("l_dx = rcl16(l_dx, 1);")
            return
        if ins.raw == bytes.fromhex("d1d1"):
            emit("l_cx = rcl16(l_cx, 1);")
            return
        if ins.raw == bytes.fromhex("d1d3"):
            emit("l_bx = rcl16(l_bx, 1);")
            return
        if ins.raw == bytes.fromhex("d1d5"):
            emit("l_bp = rcl16(l_bp, 1);")
            return
        if ins.raw == bytes.fromhex("d1d0"):
            emit("l_ax = rcl16(l_ax, 1);")
            return
        if ins.raw == bytes.fromhex("d1da"):
            emit("l_dx = rcr16(l_dx, 1);")
            return
        if ins.raw == bytes.fromhex("d1db"):
            emit("l_bx = rcr16(l_bx, 1);")
            return
        if ins.raw == bytes.fromhex("d1d8"):
            emit("l_ax = rcr16(l_ax, 1);")
            return
        if ins.raw == bytes.fromhex("d0dc"):
            emit("l_ah = rcr8(l_ah, 1);")
            return
        if ins.raw in (bytes.fromhex("f7f1"),):
            emit("div16_dxax(l_dx, l_ax, l_cx);")
            return
        if ins.raw == bytes.fromhex("f6f1"):
            emit("div8_ax_cl(l_ax, l_cx);")
            return
        if ins.raw == bytes.fromhex("0f02c1"):
            emit("lar16(l_ax, l_cx);")
            return
        if ins.raw == bytes.fromhex("f6c401"):
            emit("flags_log8((uint8_t)(l_ah & 0x1));")
            return
        if ins.raw == bytes.fromhex("a90040"):
            emit("flags_log16((uint16_t)(l_ax & 0x4000));")
            return
        if ins.raw == bytes.fromhex("f7c20040"):
            emit("flags_log16((uint16_t)(l_dx & 0x4000));")
            return
        if ins.raw == bytes.fromhex("8ee8"):
            emit("l_gs = l_ax;")
            return
        # 8E /5: mov fs, word ptr [di+disp16] (record field holds a selector)
        if ins.raw[:2] == bytes.fromhex("8ea5") and len(ins.raw) >= 4:
            disp = ins.raw[2] | (ins.raw[3] << 8)
            emit(f"l_fs = mem16(l_ds, (uint16_t)(l_di + 0x{disp:04x}));")
            return
        if ins.raw == bytes.fromhex("66260fbfbc0a00") and len(split_ops(ins.rest)) == 2:
            src = operand(split_ops(ins.rest)[1], far, 2)
            if src is not None:
                emit(f"l_edi = (uint32_t)(int32_t)(int16_t){src};")
                return
        if ins.raw == bytes.fromhex("66260fbfb40800") and len(split_ops(ins.rest)) == 2:
            src = operand(split_ops(ins.rest)[1], far, 2)
            if src is not None:
                emit(f"l_esi = (uint32_t)(int32_t)(int16_t){src};")
                return
        emit(f"/* TBD: {ins.raw.hex()} {ins.text} */")

    def emit_call(linear: int, is_far_call: bool) -> None:
        name = symbols.ident.get(linear, f"nosym_{linear:x}")
        raw = symbols.raw_comment(linear)
        note = CALL_NOTES.get(linear)
        bits = [part for part in (raw, note) if part]
        stmt = f"{name}();"
        if bits:
            stmt += " /* " + "; ".join(bits) + " */"
        # The EXE call pushes the return address; the callee reads its arguments above it
        # and retf/ret pops it with them (see ret_far / ret_near in runtime.h). The return
        # ip is not modeled, so it is pushed as 0.
        if is_far_call:
            emit("push(l_cs);")
            emit("push(0);")
        else:
            emit("push(0);")
        emit(stmt)
        CALLS.append((name, is_far_call))

    if enters_later:
        lines.append(f"    goto {label(start)};")
    for ins in insns:
        _PATCH.ins = ins
        if ins.addr in targets:
            lines.append(f"{label(ins.addr)}:")
        from_call = flags_from_call
        flags_from_call = False
        if ins.addr in jump_tables:
            if ins.raw[:3] == BX_TABLE_CALL_PREFIX:
                # Near call table: push the return, dispatch, and the handler
                # rets (RET_CONT / inline / separate function) come back here.
                cont = label(CALL_TABLE_CONT[ins.addr])
                emit("push(0);")
                emit("switch ((uint16_t)(l_bx >> 1)) {")
                for index, dest in enumerate(jump_tables[ins.addr]):
                    if dest in CALL_TABLE_INLINE_RET:
                        emit(f"case {index}: ret_near(0); goto {cont};")
                    elif dest in CALL_TABLE_AS_FUNC:
                        name = symbols.ident.get(dest, f"nosym_{dest:x}")
                        emit(f"case {index}: push(0); {name}(); break;")
                        CALLS.append((name, False))
                    else:
                        emit(f"case {index}: goto {label(dest)};")
                emit("default: int3(); /* unknown: index past the proven table */")
                emit("}")
                flags = ()
                continue
            shift = 2 if ins.raw[:3] == FAR_TABLE_JUMP_PREFIX else 1
            reg = "bx" if ins.raw[:3] == BX_TABLE_JUMP_PREFIX else "di"
            emit(f"switch ((uint16_t)(l_{reg} >> {shift})) {{")
            for index, dest in enumerate(jump_tables[ins.addr]):
                emit(f"case {index}: goto {label(dest)};")
            if reg == "bx":
                # Indices past the proven table are not proven; trap instead of falling through.
                emit("default: int3(); /* unknown: index past the proven table */")
            emit("}")
            flags = ()
            continue
        mnem = eff_mnem(ins)
        # ndisasm prefixes size-override branches ("o32 jns 0x9808"); eff_mnem
        # unwraps so the branch dispatch below sees the real mnemonic.
        ops = split_ops(ins.rest) if ins.rest else []
        seg = None
        if mnem in ("cs", "ds", "es", "ss", "fs"):
            seg = f"l_{mnem}"
            pieces = ins.rest.split(None, 1)
            if not pieces:
                tbd(ins)
                flags = ()
                continue
            mnem = pieces[0].lower()
            rest = pieces[1] if len(pieces) > 1 else ""
            ops = split_ops(rest) if rest else []
        if seg and mnem not in ("lodsb", "lodsw", "xlat", "xlatb", "a32", "rep"):
            tbd(ins)
            flags = ()
            continue
        if seg and mnem == "a32":
            # 67 (a32) string ops with a segment override: ESI and EDI are the
            # full 32-bit indexes. A 640x480 page is 307200 bytes, so a 16-bit
            # truncation wraps the 0x101 menu/logo blit (nosym_1dc28).
            rest_lc = rest.strip().lower()
            if rest_lc == "lodsb":
                emit(f"l_al = (uint8_t)fm8({seg}, l_esi);")
                emit("l_esi = (uint32_t)(l_esi + l_df);")
                flags = ("val", "l_al")
                continue
            if rest_lc == "lodsw":
                emit(f"l_ax = (uint16_t)fm16({seg}, l_esi);")
                emit("l_esi = (uint32_t)(l_esi + 2 * l_df);")
                flags = ("val", "l_ax")
                continue
            if rest_lc == "movsb":
                emit(f"fm8(l_es, l_edi) = fm8({seg}, l_esi);")
                emit("l_esi = (uint32_t)(l_esi + l_df);")
                emit("l_edi = (uint32_t)(l_edi + l_df);")
                flags = ()
                continue
            if rest_lc == "movsw":
                emit(f"fm16(l_es, l_edi) = (uint16_t)fm16({seg}, l_esi);")
                emit("l_esi = (uint32_t)(l_esi + 2 * l_df);")
                emit("l_edi = (uint32_t)(l_edi + 2 * l_df);")
                flags = ()
                continue
            if rest_lc == "movsd":
                emit(f"fm32(l_es, l_edi) = (uint32_t)fm32({seg}, l_esi);")
                emit("l_esi = (uint32_t)(l_esi + 4 * l_df);")
                emit("l_edi = (uint32_t)(l_edi + 4 * l_df);")
                flags = ()
                continue
            if rest_lc == "stosb":
                emit(f"fm8(l_es, l_edi) = l_al;")
                emit("l_edi = (uint32_t)(l_edi + l_df);")
                flags = ()
                continue
            if rest_lc == "stosw":
                emit(f"fm16(l_es, l_edi) = l_ax;")
                emit("l_edi = (uint32_t)(l_edi + 2 * l_df);")
                flags = ()
                continue
            if rest_lc == "lodsd":
                emit(f"l_eax = (uint32_t)fm32({seg}, l_esi);")
                emit("l_esi = (uint32_t)(l_esi + 4 * l_df);")
                flags = ("val", "l_eax")
                continue
            if rest_lc == "stosd":
                emit(f"fm32(l_es, l_edi) = l_eax;")
                emit("l_edi = (uint32_t)(l_edi + 4 * l_df);")
                flags = ()
                continue
            # NDISASM 3.02 prints F3 64 67 A4 as "fs a32 rep movsb".
            if rest_lc == "rep movsb":
                emit(f"rep_movsb_a32({seg}, l_esi, l_es, l_edi, l_cx);")
                flags = ()
                continue
            if rest_lc == "rep movsw":
                emit(f"rep_movsw_a32({seg}, l_esi, l_es, l_edi, l_cx);")
                flags = ()
                continue
            if rest_lc == "rep movsd":
                emit(f"rep_movsd32({seg}, l_esi, l_es, l_edi, l_ecx);")
                flags = ()
                continue
            if rest_lc == "rep stosb":
                emit("rep_stosb32(l_es, l_edi, l_al, l_ecx);")
                flags = ()
                continue
            if rest_lc == "rep stosd":
                emit("rep_stosd32(l_es, l_edi, l_eax, l_ecx);")
                flags = ()
                continue
            tbd(ins)
            flags = ()
            continue
        if seg and mnem == "rep" and rest.strip().lower() == "a32 movsb":
            emit(f"rep_movsb_a32({seg}, l_esi, l_es, l_edi, l_cx);")
            flags = ()
            continue

        if mnem == "enter":
            if len(ops) == 2 and imm(ops[1]) in ("0", "0x0"):
                size = imm(ops[0])
                if size is None:
                    tbd(ins)
                else:
                    emit(f"enter({size});")
            else:
                tbd(ins)
            flags = ()
            continue
        if mnem == "leave":
            emit("leave();")
            flags = ()
            continue
        if mnem == "ret":
            extra = f" {ins.rest}".rstrip()
            emit(f"ret_near({ret_imm(ins.rest) or 0});")
            if ins.addr in RET_CONT:
                emit(f"goto {label(RET_CONT[ins.addr])}; /* handler ret: back to the call continuation */")
            else:
                emit(f"return; /* ret{extra} */")
            flags = ()
            continue
        if mnem == "retf":
            extra = f" {ins.rest}".rstrip()
            cont = retf_call_continuation(ins, by_addr, start, symbols)
            if cont is not None:
                # push cs / push cont / push seg / push off / retf: far-call the
                # pushed target; the callee retf returns to the continuation.
                emit("{")
                emit("    const uint16_t tgt_off = pop();")
                emit("    const uint16_t tgt_seg = pop();")
                emit("    const FarFn fn = lookup_far_target(tgt_seg, tgt_off);")
                emit("    if (fn)")
                emit("        fn();")
                emit("}")
                emit(f"goto {label(cont)};")
            elif retf_tail_transfer(ins, by_addr):
                # push seg / push off / retf after mov bx,[0xa976]: tail transfer.
                emit("{")
                emit("    const uint16_t tgt_off = pop();")
                emit("    const uint16_t tgt_seg = pop();")
                emit("    const FarFn fn = lookup_far_target(tgt_seg, tgt_off);")
                emit("    if (fn)")
                emit("        fn();")
                emit("}")
                emit(f"return; /* retf{extra} */")
            else:
                emit(f"ret_far({ret_imm(ins.rest) or 0});")
                emit(f"return; /* retf{extra} */")
            flags = ()
            continue
        if mnem == "retfd":
            emit("ret_far(4);")
            emit("return; /* retfd */")
            flags = ()
            continue
        if mnem in ("cld", "std"):
            emit(f"l_df = {1 if mnem == 'cld' else -1};")
            continue
        if mnem in ("clc", "stc", "cmc"):
            value = {"clc": "0", "stc": "1", "cmc": "!l_cf"}[mnem]
            emit(f"l_cf = {value};")
            flags = ()
            continue
        if mnem == "nop":
            emit("/* nop */")
            continue
        if mnem == "sti":
            emit("/* sti; interrupt enable state is not modeled */")
            continue
        if mnem == "cli":
            emit("/* cli; interrupt disable state is not modeled */")
            continue
        int_no = strip_size(ins.rest).lower()
        if mnem == "int" and int_no in ("0x10", "0x21", "0x2f", "0x31", "0x33", "0x67"):
            # The INT imm8 can be patched at run time (Intr writes the requested
            # number over the `int 0x21` byte). Read that byte from the code
            # segment; an unpatched site still holds the listing immediate.
            cd = ins.raw.find(b"\xcd")
            if cd < 0 or cd + 1 >= len(ins.raw):
                tbd(ins)
                continue
            _cat_seg, cat_off = catalog_pair(start, symbols)
            imm_ip = (cat_off + (ins.addr - start) + cd + 1) & 0xFFFF
            emit(f"dispatch_int(mem8(l_cs, 0x{imm_ip:x}));")
            flags = ()
            continue
        if mnem == "int" and int_no == "0x4b":
            # Triton PM engine service call: AH=0x81 signature, AL=service.
            # All sites in this EXE are guarded by OSMode checks (win32 build
            # sets OSMode=2 and skips the int); int4b() models the service.
            emit("int4b();")
            flags = ()
            continue
        if mnem == "int3":
            emit("int3();")
            flags = ()
            continue
        if mnem in ("loop", "loope", "loopz", "loopne", "loopnz"):
            dest = rel_target(ins)
            if dest is None:
                tbd(ins)
            else:
                emit("l_cx = (uint16_t)(l_cx - 1);")
                cond = "l_cx != 0"
                if mnem in ("loope", "loopz"):
                    cond += " && l_zf"
                elif mnem in ("loopne", "loopnz"):
                    cond += " && !l_zf"
                emit(f"if ({cond}) goto {label(dest)};")
            flags = ()
            continue
        if mnem in ("jcxz", "jecxz"):
            dest = rel_target(ins)
            if dest is None:
                tbd(ins)
            else:
                emit(f"if (l_{'cx' if mnem == 'jcxz' else 'ecx'} == 0) goto {label(dest)};")
            flags = ()
            continue
        if mnem == "rep" and ins.rest.strip() == "movsb":
            emit("rep_movsb(l_ds, l_si, l_es, l_di, l_cx);")
            flags = ()
            continue
        if mnem == "rep" and ins.rest.strip() == "stosw":
            emit("rep_stosw(l_es, l_di, l_ax, l_cx);")
            flags = ()
            continue
        if mnem == "rep" and ins.rest.strip() == "a32 stosw":
            emit("rep_stosw32(l_es, l_edi, l_ax, l_ecx);")
            flags = ()
            continue
        if mnem == "rep" and ins.rest.strip() == "a32 movsd":
            emit("rep_movsd32(l_ds, l_esi, l_es, l_edi, l_ecx);")
            flags = ()
            continue
        if mnem == "rep" and ins.rest.strip() == "movsw":
            emit("rep_movsw(l_ds, l_si, l_es, l_di, l_cx);")
            flags = ()
            continue
        # 66 F3 A5 in 32-bit mode: word operand (CX counts) but 32-bit indexes.
        # ndisasm spells the operands out when ES overrides the destination.
        if mnem == "rep" and ins.rest.strip().startswith("movsw word ptr es:[edi], word ptr ["):
            src = ins.rest.strip()[len("movsw word ptr es:[edi], word ptr ["):].rstrip("]").strip()
            src_reg = {"esi": "l_esi", "edi": "l_edi"}.get(src.split("+")[0].strip())
            if src_reg:
                emit(f"rep_movsw_a32(l_ds, {src_reg}, l_es, l_edi, static_cast<uint16_t>(l_ecx));")
                flags = ()
                continue
        if mnem == "rep" and ins.rest.strip() == "a32 stosb":
            emit("rep_stosb32(l_es, l_edi, l_al, l_ecx);")
            flags = ()
            continue
        if mnem == "rep" and ins.rest.strip() == "a32 stosd":
            emit("rep_stosd32(l_es, l_edi, l_eax, l_ecx);")
            flags = ()
            continue
        if mnem == "rep" and ins.rest.strip() == "stosd":
            emit("rep_stosd(l_es, l_di, l_eax, l_cx);")
            flags = ()
            continue
        if mnem == "rep" and ins.rest.strip() == "stosb":
            emit("rep_stosb(l_es, l_di, l_al, l_cx);")
            flags = ()
            continue
        # a32 lodsb/stosb/lodsw/stosw index with the full 32-bit ESI/EDI.
        # A sample block can exceed 0xFFFF bytes (T-INTRO sample 2 is 0x16F76),
        # so the offset must go through fm8/fm16 (host_ptr32), not mem8/mem16.
        if mnem == "a32" and ins.rest.strip() == "stosb":
            emit("fm8(l_es, l_edi) = l_al;")
            emit("l_edi = (uint32_t)(l_edi + l_df);")
            flags = ()
            continue
        if mnem == "a32" and ins.rest.strip() == "stosw":
            emit("fm16(l_es, l_edi) = l_ax;")
            emit("l_edi = (uint32_t)(l_edi + 2 * l_df);")
            flags = ()
            continue
        if mnem == "a32" and ins.rest.strip() == "lodsb":
            emit("l_al = (uint8_t)fm8(l_ds, l_esi);")
            emit("l_esi = (uint32_t)(l_esi + l_df);")
            flags = ("val", "l_al")
            continue
        if mnem == "a32" and ins.rest.strip() == "lodsw":
            emit("l_ax = (uint16_t)fm16(l_ds, l_esi);")
            emit("l_esi = (uint32_t)(l_esi + 2 * l_df);")
            flags = ("val", "l_ax")
            continue
        if mnem == "repe" and ins.rest.strip() == "cmpsb":
            emit("repe_cmpsb(l_ds, l_si, l_es, l_di, l_cx);")
            flags = ()
            continue
        if mnem == "repne" and ins.rest.strip() == "scasb":
            emit("repne_scasb(l_es, l_di, l_al, l_cx);")
            flags = ()
            continue
        if mnem == "repe" and ins.rest.strip() == "scasb":
            emit("repe_scasb(l_es, l_di, l_al, l_cx);")
            flags = ()
            continue
        # f2 67 a5 / f2 67 a4: repne movs with 32-bit indexes (CX low word).
        # movs never writes flags, so the repne test uses the incoming ZF;
        # the EXE's odd-byte tail copy (nosym_3e9e9) relies on that.
        if mnem == "repne" and ins.rest.strip() == "a32 movsw":
            emit("repne_movsw_a32(l_ds, l_esi, l_es, l_edi, l_cx);")
            flags = ()
            continue
        if mnem == "repne" and ins.rest.strip() == "a32 movsb":
            emit("repne_movsb_a32(l_ds, l_esi, l_es, l_edi, l_cx);")
            flags = ()
            continue
        if mnem in ("xlat", "xlatb"):
            emit(f"l_al = mem8({seg or 'l_ds'}, (uint16_t)(l_bx + l_al));")
            flags = ("val", "l_al")
            continue
        if mnem == "lodsb":
            emit(f"l_al = mem8({seg or 'l_ds'}, l_si);")
            emit("l_si += l_df;")
            flags = ("val", "l_al")
            continue
        if mnem == "lodsw":
            emit(f"l_ax = mem16({seg or 'l_ds'}, l_si);")
            emit("l_si += 2 * l_df;")
            flags = ("val", "l_ax")
            continue
        if mnem == "stosb":
            emit("mem8(l_es, l_di) = l_al;")
            emit("l_di += l_df;")
            flags = ()
            continue
        if mnem == "stosw":
            emit("mem16(l_es, l_di) = l_ax;")
            emit("l_di += 2 * l_df;")
            flags = ()
            continue
        if mnem == "out" and len(ops) == 2:
            d0 = ops[0].strip().lower()
            s1 = ops[1].strip().lower()
            port = "l_dx" if d0 == "dx" else imm(d0)
            if port is not None and s1 == "ax":
                emit(f"port_out16({port}, l_ax);")
                flags = ()
                continue
            if port is not None and s1 == "al":
                emit(f"port_out8({port}, l_al);")
                flags = ()
                continue
        if mnem == "in" and len(ops) == 2:
            d0 = ops[0].strip().lower()
            s1 = ops[1].strip().lower()
            port = "l_dx" if s1 == "dx" else imm(s1)
            if port is not None and d0 == "ax":
                emit(f"l_ax = port_in16({port});")
                flags = ()
                continue
            if port is not None and d0 == "al":
                emit(f"l_al = port_in8({port});")
                flags = ()
                continue
        if mnem == "xchg" and len(ops) == 2:
            # A bare [0x1234] operand carries no width, so take it from the register.
            pair = {ops[0].strip().lower(), ops[1].strip().lower()}
            r32 = {"eax", "ecx", "edx", "ebx", "esi", "edi"}
            w = 1 if "al" in pair else 2 if "ax" in pair else 4 if (pair & r32) else op_width(ins, ops)
            left = operand(ops[0], far, w)
            right = operand(ops[1], far, w)
            if left and right:
                # tmp/tmp2 are 16-bit; a 32-bit swap through them loses the high word.
                t = "tmp32" if w == 4 else "tmp"
                emit(f"{t} = {left}; {left} = {right}; {right} = {t};")
                flags = ()
                continue
            tbd(ins)
            flags = ()
            continue
        if mnem == "cbw":
            emit("l_ax = (uint16_t)(int16_t)(int8_t)l_al;")
            flags = ()
            continue
        if mnem == "cwde":
            emit("l_eax = (uint32_t)(int32_t)(int16_t)l_ax;")
            flags = ()
            continue
        if mnem == "cdq":
            emit("l_edx = (uint32_t)((int32_t)l_eax < 0 ? 0xFFFFFFFFu : 0u);")
            flags = ()
            continue
        if mnem == "cwd":
            emit("l_dx = (l_ax & 0x8000) ? 0xFFFF : 0x0000;")
            flags = ()
            continue
        if mnem in ("movsx", "movzx") and len(ops) == 2:
            dest_w = text_width(ops[0])
            src_w = text_width(ops[1])
            src = operand(ops[1], far, src_w) if src_w else None
            if dest_w not in (2, 4) or src_w not in (1, 2) or src_w >= dest_w or src is None:
                tbd(ins)
            else:
                dest = operand(ops[0], far, dest_w)
                ext = "int" if mnem == "movsx" else "uint"
                emit_hi_note(ops, dest_w)
                emit(f"{dest} = (uint{dest_w * 8}_t)({ext}{src_w * 8}_t)({src});")
            flags = ()
            continue
        if mnem in ("shld", "shrd") and len(ops) == 3 and 0x66 in leading_prefixes(ins):
            pair = (mnem, ops[0].strip().lower(), ops[1].strip().lower())
            dest = operand(ops[0], far, 4)
            src = operand(ops[1], far, 4)
            count = imm(ops[2])
            if count is None and ops[2].strip().lower() == "cl":
                count = "l_cl"
            if dest is None or src is None or count is None:
                tbd(ins)
            elif pair == ("shrd", "eax", "edx"):
                emit(f"shrd32_eax_edx(l_eax, l_edx, {count});")
            elif pair == ("shld", "edx", "eax"):
                emit(f"shld32_edx_eax(l_edx, l_eax, {count});")
            elif mnem == "shrd":
                emit(f"{dest} = shrd32({dest}, {src}, {count});")
            else:
                emit(f"{dest} = shld32({dest}, {src}, {count});")
            flags = ()
            continue
        if mnem in ("shrd", "shld") and len(ops) == 3 and 0x66 not in leading_prefixes(ins):
            pair = (ops[0].strip().lower(), ops[1].strip().lower())
            count = imm(ops[2])
            if count is None and ops[2].strip().lower() == "cl":
                count = "l_cl"
            if mnem == "shrd":
                if count is None or pair != ("ax", "dx"):
                    tbd(ins)
                else:
                    emit(f"shrd16_ax_dx(l_ax, l_dx, {count});")
            else:
                if count is None or pair != ("dx", "ax"):
                    tbd(ins)
                else:
                    emit(f"l_dx = shld16(l_dx, l_ax, {count});")
            flags = ()
            continue
        if mnem == "lea" and len(ops) == 2:
            width = op_width(ins, [ops[0]]) or 2
            dest = operand(ops[0], far, width)
            off = ea32_offset(ops[1]) if 0x67 in leading_prefixes(ins) else ea_offset(ops[1])
            if dest and off:
                emit(f"{dest} = (uint32_t)({off});" if width == 4 else f"{dest} = {off};")
                flags = ()
                continue
            tbd(ins)
            flags = ()
            continue
        if mnem in ("les", "lds", "lfs", "lgs") and len(ops) == 2:
            dest = operand(ops[0], far, 2)
            parts = ea_seg_off(ops[1])
            if dest is None or parts is None:
                tbd(ins)
            else:
                dest_seg = {"les": "l_es", "lds": "l_ds", "lfs": "l_fs", "lgs": "l_gs"}[mnem]
                seg_name, off = parts
                # Both words are read before either destination is written.
                # In DSREL functions DS != DATA, so ds16() (bound to g) is wrong.
                if ds_off(ops[1]) is not None and FIELD_ENABLED:
                    emit(f"tmp = ds16({off});")
                    emit(f"tmp2 = ds16((uint16_t)({off} + 2));")
                else:
                    emit(f"tmp = mem16({seg_name}, {off});")
                    emit(f"tmp2 = mem16({seg_name}, (uint16_t)({off} + 2));")
                emit(f"{dest_seg} = tmp2;")
                emit(f"{dest} = tmp;")
            flags = ()
            continue
        if mnem in ("not", "neg") and len(ops) == 1:
            width = op_width(ins, ops) or 2
            dest = operand(ops[0], far, width)
            if dest is None or width not in (1, 2, 4):
                tbd(ins)
                flags = ()
                continue
            suf = {1: "8", 2: "16", 4: "32"}[width]
            cast = {1: "uint8_t", 2: "uint16_t", 4: "uint32_t"}[width]
            emit_hi_note(ops, width)
            if mnem == "not":
                emit(f"{dest} = ({cast})~({cast})({dest});")
            else:
                emit(f"{dest} = neg{suf}({dest});")
            continue
        if mnem == "o32" and ins.rest.strip().lower().startswith("push byte"):
            # 66 6a ib: push a sign-extended imm8 as a dword.
            src = operand(ins.rest.strip()[len("push "):], far, 1)
            if src is None:
                tbd(ins)
            else:
                emit(f"push32((uint32_t)(int32_t)({src}));")
            continue
        if mnem == "push" and len(ops) == 1:
            if ops[0].strip().startswith("byte"):
                src = operand(ops[0], far, 1)
                if src is None:
                    tbd(ins)
                else:
                    emit(f"push((uint16_t)(int16_t)({src}));")
            else:
                width = op_width(ins, ops) or 2
                src = operand(ops[0], far, width)
                if src is None:
                    tbd(ins)
                else:
                    emit(f"push32({src});" if width == 4 else f"push({src});")
            continue
        if mnem == "pushf":
            emit("push(flags_word());")
            flags = ()
            continue
        if mnem == "popf":
            emit("popf();")
            flags = ()
            continue
        if mnem == "pushfd":
            emit("push32(flags_dword());")
            flags = ()
            continue
        if mnem == "popfd":
            emit("popfd();")
            flags = ()
            continue
        if mnem == "smsw" and len(ops) == 1 and strip_size(ops[0]).lower() == "ax":
            emit("l_ax = smsw();")
            flags = ()
            continue
        if mnem == "pop" and len(ops) == 1:
            width = op_width(ins, ops) or 2
            dest = operand(ops[0], far, width)
            if dest is None:
                tbd(ins)
            else:
                emit_hi_note(ops, width)
                emit(f"{dest} = pop32();" if width == 4 else f"{dest} = pop();")
            flags = ()
            continue
        if mnem in ("inc", "dec") and len(ops) == 1:
            width = op_width(ins, ops) or 2
            dest = operand(ops[0], far, width)
            if dest is None or width not in (1, 2, 4):
                tbd(ins)
                flags = ()
            else:
                emit_hi_note(ops, width)
                suf = {1: "8", 2: "16", 4: "32"}[width]
                emit(f"{dest} = {mnem}{suf}({dest});")
                flags = ("val", dest, width)
            continue
        if mnem in ("imul", "idiv", "div", "mul") and len(ops) == 1 and 0x66 in leading_prefixes(ins):
            divisor = operand(ops[0], far, 4)
            if divisor is None:
                tbd(ins)
            else:
                emit_hi_note([ops[0]], 4)
                if mnem == "imul":
                    emit(f"imul32_edx_eax(l_edx, l_eax, {divisor});")
                elif mnem == "mul":
                    emit(f"mul32_edx_eax(l_edx, l_eax, {divisor});")
                elif mnem == "div":
                    emit(f"div32_edx_eax(l_edx, l_eax, {divisor});")
                else:
                    emit(f"idiv32_edx_eax(l_edx, l_eax, {divisor});")
            flags = ()
            continue
        if mnem == "idiv" and len(ops) == 1:
            width = text_width(ops[0]) or 2
            divisor = operand(ops[0], far, width)
            if divisor is None or width not in (1, 2):
                tbd(ins)
            elif width == 1:
                emit(f"idiv8_ax(l_ax, {divisor});")
            else:
                emit(f"idiv16_dxax(l_dx, l_ax, {divisor});")
            flags = ()
            continue
        if mnem == "mul" and len(ops) == 1:
            width = text_width(ops[0]) or 2
            factor = operand(ops[0], far, width)
            if factor is None or width not in (1, 2):
                tbd(ins)
            elif width == 1:
                emit(f"mul8_ax(l_ax, {factor});")
            else:
                emit(f"mul16_dxax(l_dx, l_ax, {factor});")
            flags = ()
            continue
        if mnem == "imul" and len(ops) == 1:
            width = text_width(ops[0]) or 2
            factor = operand(ops[0], far, width)
            if factor is None or width not in (1, 2):
                tbd(ins)
            elif width == 1:
                emit(f"imul8_ax(l_ax, {factor});")
            else:
                emit(f"imul16_dxax(l_dx, l_ax, {factor});")
            flags = ()
            continue
        if mnem == "div" and len(ops) == 1:
            width = text_width(ops[0]) or 2
            divisor = operand(ops[0], far, width)
            if divisor is None or width not in (1, 2):
                tbd(ins)
            elif width == 1:
                emit(f"div8_ax(l_ax, {divisor});")
            else:
                emit(f"div16_dxax(l_dx, l_ax, {divisor});")
            flags = ()
            continue
        if mnem == "imul" and len(ops) in (2, 3) and ops[0].strip().lower() in DWORD_REGS:
            dest = operand(ops[0], far, 4)
            src = operand(ops[1], far, 4)
            factor = operand(ops[2], far, 4) if len(ops) == 3 else None
            if dest and src and (len(ops) == 2 or factor):
                if factor:
                    emit(f"{dest} = imul32({src}, {factor});")
                else:
                    emit(f"{dest} = imul32({dest}, {src});")
                flags = ("val", dest, 4)
                continue
            tbd(ins)
            flags = ()
            continue
        if mnem == "imul" and len(ops) in (2, 3):
            dest = operand(ops[0], far, 2)
            src = operand(ops[1], far, text_width(ops[0]) or 2)
            factor = operand(ops[2], far, 2) if len(ops) == 3 else None
            if dest and src and (len(ops) == 2 or factor) and (text_width(ops[0]) or 2) == 2:
                if factor:
                    factor = sized_src(ops[2], factor, 2)
                    emit(f"{dest} = imul16({src}, {factor});")
                else:
                    emit(f"{dest} = imul16({dest}, {src});")
                flags = ("val", dest)
                continue
            tbd(ins)
            flags = ()
            continue
        if 0x67 in leading_prefixes(ins) and mnem in ("mov", "add") and len(ops) == 2 and strip_size(ops[0]).lower() in (WORD_REGS | BYTE_REGS):
            # 67-prefixed r8/r16,[r32+r32*scale+disp32]: 32-bit address, DS-relative.
            seg_mem = None
            ea = ops[1]
            m = re.match(r"^\s*\[?\s*(?:(?:byte|word|dword)\s+)?(\w+):(.+)\]\s*$", ops[1])
            if m and m.group(1).lower() in ("cs", "ds", "es", "ss", "fs", "gs"):
                seg_mem = f"l_{m.group(1).lower()}"
                ea = "[" + m.group(2) + "]"
            off = ea32_offset(ea)
            if off is not None:
                byte = strip_size(ops[0]).lower() in BYTE_REGS
                width = 1 if byte else 2
                dest = operand(ops[0], far, width)
                src = f"fm{8 * width}({seg_mem or 'l_ds'}, (uint32_t)({off}))"
                if dest is not None:
                    if mnem == "mov":
                        emit(f"{dest} = {src};")
                        flags = ()
                    else:
                        emit(f"{dest} = add{8 * width}({dest}, {src});")
                        flags = ("val", dest, width)
                    continue
        if mnem == "shld" and len(ops) == 3:
            width = op_width(ins, ops[:1])
            dest = operand(ops[0], far, width)
            src = operand(ops[1], far, width)
            cnt = operand(ops[2], far, 1)
            if dest is None or src is None or cnt is None or width not in (2, 4):
                tbd(ins)
                flags = ()
                continue
            suf = {2: "16", 4: "32"}[width]
            emit(f"{dest} = shld{suf}({dest}, {src}, {cnt});")
            # shld16/shld32 set CF/ZF/SF themselves; flags_log would clear the CF shld just produced.
            flags = ("val", dest, width)
            continue
        if mnem in ("mov", "xor", "or", "and", "add", "sub", "adc", "sbb", "cmp", "test",
                    "shl", "shr", "sar", "rol", "ror", "rcl", "rcr") and len(ops) == 2:
            if mnem == "or" and (
                [re.sub(r"^dword\s+", "", op.strip().lower()) for op in ops] == ["edi", "edi"]
                or ins.text.lower().replace(" ", "") == "oredi,edi"
            ):
                emit("flags_log16(l_di);")
                flags = ("val", "l_di")
                continue
            if ins.raw == bytes.fromhex("6609f6"):
                emit("flags_log16(l_si);")
                flags = ("val", "l_si")
                continue
            if mnem in ("shl", "shr", "sar", "rol", "ror", "rcl", "rcr"):
                # The count (cl or imm8) does not set the width. The destination does.
                width = op_width(ins, ops[:1]) or text_width(ops[1])
            else:
                width = op_width(ins, ops)
            dest = operand(ops[0], far, width)
            src = operand(ops[1], far, width)
            if dest is None or src is None or width not in (1, 2, 4):
                tbd(ins)
                flags = ()
                continue
            src = sized_src(ops[1], src, width)
            emit_hi_note(ops, width)
            suf = {1: "8", 2: "16", 4: "32"}[width]
            cast = {1: "uint8_t", 2: "uint16_t", 4: "uint32_t"}[width]
            vflags = ("val", dest, width)
            if mnem == "mov":
                emit(f"{dest} = {src};")
                flags = ()
            elif mnem == "cmp":
                emit(f"flags_sub{suf}({dest}, {src});")
                flags = ("cmp", dest, src, width)
            elif mnem == "test":
                emit(f"flags_log{suf}(({cast})({dest} & {src}));")
                flags = ("val", f"({cast})({dest} & {src})", width)
            elif mnem == "shl":
                emit(f"{dest} = shl{suf}({dest}, {src});")
                flags = vflags
            elif mnem == "shr":
                emit(f"{dest} = shr{suf}({dest}, {src});")
                flags = vflags
            elif mnem == "sar":
                emit(f"{dest} = sar{suf}({dest}, {src});")
                flags = vflags
            elif mnem == "rol":
                emit(f"{dest} = rol{suf}({dest}, {src});")
                flags = vflags
            elif mnem == "ror":
                emit(f"{dest} = ror{suf}({dest}, {src});")
                flags = vflags
            elif mnem == "rcl":
                emit(f"{dest} = rcl{suf}({dest}, {src});")
                flags = vflags
            elif mnem == "rcr":
                emit(f"{dest} = rcr{suf}({dest}, {src});")
                flags = vflags
            elif mnem in ("xor", "or", "and"):
                sym = {"xor": "^", "or": "|", "and": "&"}[mnem]
                emit(f"{dest} = ({cast})({dest} {sym} {src});")
                emit(f"flags_log{suf}({dest});")
                flags = vflags
            else:
                emit(f"{dest} = {mnem}{suf}({dest}, {src});")
                flags = vflags
            continue
        if mnem == "call":
            far_ptr = far_imm(ins) if is_far_call(ins) else None
            if far_ptr is not None:
                emit_call(far_linear(far_ptr[0], far_ptr[1]), True)
                flags = ()
                flags_from_call = True
                continue
            if ins.raw.endswith(bytes((0xFF, 0x19))):
                emit("call_far_mem(l_es, (uint16_t)(l_bx + l_di));")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw.endswith(bytes((0xFF, 0x1E, 0xA2, 0x2C))):
                emit("call_far_mem(l_ds, 0x2ca2);")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw.endswith(bytes((0xFF, 0x1E, 0x48, 0x99))):
                emit("call_far_mem(l_ds, 0x9948);")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw.endswith(bytes((0xFF, 0x1E, 0x4C, 0x99))):
                emit("call_far_mem(l_ds, 0x994c);")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw.endswith(bytes((0xFF, 0x1E, 0x34, 0x99))):
                emit("call_far_mem(l_ds, 0x9934);")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw.endswith(bytes((0xFF, 0x1E, 0x40, 0x99))):
                emit("call_far_mem(l_ds, 0x9940);")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw.endswith(bytes((0xFF, 0x1E, 0x44, 0x99))):
                emit("call_far_mem(l_ds, 0x9944);")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw.endswith(bytes((0xFF, 0x1E, 0x54, 0x99))):
                emit("call_far_mem(l_ds, 0x9954);")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw.endswith(bytes((0xFF, 0x1E, 0x38, 0x99))):
                emit("call_far_mem(l_ds, 0x9938);")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw.endswith(bytes((0xFF, 0x1E, 0x3C, 0x99))):
                emit("call_far_mem(l_ds, 0x993c);")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw.endswith(bytes((0xFF, 0x5F, 0x14))):
                emit("call_far_mem(l_es, (uint16_t)(l_bx + 0x14));")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw.endswith(bytes((0xFF, 0x5F, 0x18))):
                emit("call_far_mem(l_es, (uint16_t)(l_bx + 0x18));")
                flags = ()
                flags_from_call = True
                continue
            if len(ins.raw) >= 3 and ins.raw[-3] == 0xFF and ins.raw[-2] == 0x5E:
                disp = int.from_bytes(ins.raw[-1:], "little", signed=True)
                sign = "+" if disp >= 0 else "-"
                emit(f"call_far_mem(l_ss, (uint16_t)(l_bp {sign} 0x{abs(disp):x}));")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw.endswith(bytes((0x26, 0xFF, 0x5D, 0x33))):
                emit("call_far_mem(l_es, (uint16_t)(l_di + 0x33));")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw.endswith(bytes((0x26, 0xFF, 0x5D, 0x3A))):
                emit("call_far_mem(l_es, (uint16_t)(l_di + 0x3a));")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw.endswith(bytes((0x64, 0xFF, 0x5D, 0x2A))):
                emit("call_far_mem(l_fs, (uint16_t)(l_di + 0x2a));")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw.endswith(bytes((0x64, 0xFF, 0x5C, 0x2E))):
                emit("call_far_mem(l_fs, (uint16_t)(l_si + 0x2e));")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw.endswith(bytes((0xFF, 0x9F, 0xA0, 0x31))):
                emit("call_far_mem(l_ds, (uint16_t)(l_bx + 0x31a0));")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw == bytes((0x66, 0xFF, 0x9F, 0x18, 0x65)):
                emit("call_far32_mem(l_ds, (uint16_t)(l_bx + 0x6518));")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw == bytes((0x66, 0xFF, 0x1E, 0x06, 0x99)):
                emit("call_far32_mem(l_ds, 0x9906);")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw == bytes((0x66, 0xFF, 0x1E, 0xFA, 0x98)):
                emit("call_far32_mem(l_ds, 0x98fa);")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw == bytes((0x66, 0xFF, 0x1E, 0x00, 0x99)):
                emit("call_far32_mem(l_ds, 0x9900);")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw == bytes((0xFF, 0x5D, 0x24)):
                emit("call_far_mem(l_ds, (uint16_t)(l_di + 0x24));")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw == bytes((0xFF, 0x5D, 0x20)):
                emit("call_far_mem(l_ds, (uint16_t)(l_di + 0x20));")
                flags = ()
                flags_from_call = True
                continue
            # PMPlay/PMSound driver vtable calls: DI = [driver+0x16] vtable offset,
            # the driver objects and vtables live in the DATA segment (DS).
            if ins.raw in (bytes((0xFF, 0x5D, d)) for d in
                           (0x08, 0x0C, 0x10, 0x12, 0x14, 0x18, 0x1C, 0x28, 0x2C, 0x30)):
                emit(f"call_far_mem(l_ds, (uint16_t)(l_di + 0x{ins.raw[2]:02x}));")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw == bytes((0x26, 0xFF, 0x5D, 0x08)):
                emit("call_far_mem(l_es, (uint16_t)(l_di + 0x8));")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw == bytes((0x26, 0xFF, 0x5D, 0x0C)):
                emit("call_far_mem(l_es, (uint16_t)(l_di + 0xc));")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw == bytes((0x26, 0xFF, 0x5D, 0x12)):
                emit("call_far_mem(l_es, (uint16_t)(l_di + 0x12));")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw == bytes((0x66, 0x26, 0xFF, 0x5D, 0x20)):
                emit("call_far32_mem(l_es, (uint16_t)(l_di + 0x20));")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw == bytes((0x64, 0x66, 0xFF, 0x5F, 0x20)):
                emit("call_far32_mem(l_fs, (uint16_t)(l_bx + 0x20));")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw == bytes((0xFF, 0x1E, 0xC4, 0x93)):
                emit("call_far_mem(l_ds, 0x93c4);")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw == bytes((0x66, 0xFF, 0x1E, 0xAE, 0x8D)):
                emit("call_far32_mem(l_ds, 0x8dae);")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw == bytes((0xFF, 0x1E, 0x26, 0x00)):
                emit("call_far_mem(l_ds, 0x0026);")
                flags = ()
                flags_from_call = True
                continue
            if len(ins.raw) == 4 and ins.raw[0] == 0xFF and ins.raw[1] == 0x1E:
                emit(f"call_far_mem(l_ds, 0x{ins.raw[2] | (ins.raw[3] << 8):04x});")
                flags = ()
                flags_from_call = True
                continue
            if len(ins.raw) == 5 and ins.raw[0] == 0x66 and ins.raw[1] == 0xFF and ins.raw[2] == 0x1E:
                emit(f"call_far32_mem(l_ds, 0x{ins.raw[3] | (ins.raw[4] << 8):04x});")
                flags = ()
                flags_from_call = True
                continue
            if ins.raw == bytes((0xFF, 0xD0)):
                emit("call_near_ax(l_ax);")
                flags = ()
                flags_from_call = True
                continue
            dest = rel_target(ins)
            if dest is not None and not is_far_call(ins):
                # E8 00 00 calls the following instruction. The CPU pushes that
                # IP and continues; a host near call would push 0 instead.
                # TVR_Init uses this so pop bx receives CS:0184 and
                # [cs:bx-0xa] is the far pointer 55B0:19F0 stored in RndProc.
                if dest == ins.addr + len(ins.raw):
                    next_ip = (dest - code_base(start, symbols)) & 0xFFFF
                    emit(f"push(0x{next_ip:x});")
                    flags = ()
                    continue
                emit_call(dest, False)
                flags = ()
                flags_from_call = True
                continue
            tbd(ins)
            flags = ()
            continue
        if mnem == "jmp":
            if ins.addr in JMP_POP_CONT:
                emit("ret_near(0);")
                emit(f"goto {label(JMP_POP_CONT[ins.addr])}; /* handler jmp out: pop the call return (the EXE pops it at the function ret) */")
                flags = ()
                continue
            if len(ins.raw) == 4 and ins.raw[0] == 0xFF and ins.raw[1] == 0x2E:
                emit(f"jmp_far_mem(l_ds, 0x{ins.raw[2] | (ins.raw[3] << 8):04x});")
                emit("return; /* tail jmp far */")
                flags = ()
                continue
            if len(ins.raw) == 5 and ins.raw[0] == 0x66 and ins.raw[1] == 0xFF and ins.raw[2] == 0x2E:
                emit(f"jmp_far32_mem(l_ds, 0x{ins.raw[3] | (ins.raw[4] << 8):04x});")
                emit("return; /* tail jmp dword far */")
                flags = ()
                continue
            if ins.raw == bytes((0x2E, 0xFF, 0xA4, 0x49, 0x08)):
                emit("jmp_far_mem(l_cs, (uint16_t)(l_si + 0x849));")
                emit("return; /* tail jmp far */")
                flags = ()
                continue
            if len(ops) == 1 and ops[0].strip().lower() in ("ax", "bx", "cx", "dx", "si", "di", "bp", "sp"):
                emit(f"jmp16_reg(l_{ops[0].strip().lower()});")
                emit("return; /* tail jmp reg: returns to the caller (args left pushed) */")
                flags = ()
                continue
            dest = rel_target(ins)
            if dest is None:
                tbd(ins)
            elif dest == 0x4DB0F:
                emit("RealHalt();")
                emit("return; /* shared runtime error path */")
            else:
                emit(f"goto {label(dest)};")
            flags = ()
            continue
        if mnem in JCC or mnem in ("jo", "jno", "jp", "jpe", "jnp", "jpo"):
            dest = rel_target(ins)
            cond = JCC_COND.get(mnem)
            if dest is None or cond is None:
                tbd(ins)
            else:
                note = " /* callee flags */" if from_call else ""
                emit(f"if ({cond}) goto {label(dest)};{note}")
            continue
        tbd(ins)
        flags = ()

    name = symbols.ident.get(start, f"nosym_{start:x}")
    sig = f"FAR void {name}(void)" if far else f"void {name}(void)"
    header = [
        address_comment(start, symbols),
        f"/* {kind_note} */",
    ]
    args = arg_line(start, far, ret_n)
    if args:
        header.append(f"/* {args} */")
    for macro in sorted(BP_MACROS):
        header.append(f"#define {macro} {BP_MACROS[macro]}")
    header.extend([sig, "{", f"    CsGuard cs_guard(0x{run_segment(start, symbols):04X});", *lines, "}"])
    for macro in sorted(BP_MACROS):
        header.append(f"#undef {macro}")
    header.append("")
    _PATCH.ins = None
    _PATCH.slots = {}
    return "\n".join(header)


def catalog_pair(start: int, symbols: Symbols) -> tuple[int, int]:
    """Catalog seg:off for a function start. Publics carry the map's value; other
    addresses take the segment from the segment table, so the segment is the unit's
    own segment and the offset is relative to the unit start."""
    public = symbols.by_linear.get(start)
    if public is not None:
        return public["seg"], public["off"]
    unit = symbols.unit_at(start)
    if unit is not None:
        return unit["start"] >> 4, start - unit["start"]
    return start >> 4, start & 0xF


def run_segment(start: int, symbols: Symbols) -> int:
    """Runtime CS of the unit holding this address: catalog segment plus LOAD_SEG."""
    return (catalog_pair(start, symbols)[0] + LOAD_SEG) & 0xFFFF


def address_comment(start: int, symbols: Symbols) -> str:
    va = (LOAD_SEG << 4) + start
    cat_seg, cat_off = catalog_pair(start, symbols)
    run_seg = (cat_seg + LOAD_SEG) & 0xFFFF
    raw = symbols.raw_comment(start)
    symbol = f"  symbol {raw}" if raw else ""
    return (
        f"/* file 0x{start:X}  va 0x{va:X}  "
        f"catalog {cat_seg:04X}:{cat_off:04X}  "
        f"runtime {run_seg:04X}:{cat_off:04X}{symbol} */"
    )


def next_public_linear(start: int, symbols: Symbols, image_len: int) -> int:
    nxt = image_len
    for linear in symbols.by_linear:
        if start < linear < nxt:
            nxt = linear
    return nxt


def lower_bound(start: int, symbols: Symbols) -> int:
    """Lowest linear address a jump of the function at start may reach.

    Some code ends with a tail that sits before the entry and falls into it
    (nosym_2a6d0: `pop fs / pop es / pop si / add si,[gs:si+2]` at 0x2A6C8 runs into the
    entry at 0x2A6D0). The gap after the previous code public bounds that tail.
    """
    below = [linear for linear, p in symbols.by_linear.items() if p["unit"] != "DATA" and linear < start]
    return max(below) if below else start


def trim_zero_padding(insns: list[Ins], start: int, end: int, image: bytes) -> int:
    by_addr = {ins.addr: ins for ins in insns if start <= ins.addr < end}
    targets: set[int] = set()
    covered: dict[int, int] = {}
    for ins in by_addr.values():
        dest = rel_target(ins)
        if dest is not None:
            targets.add(dest)
        for index in range(len(ins.raw)):
            covered[ins.addr + index] = ins.addr
    while end > start and image[end - 1] == 0 and (end - 1) not in targets:
        owner = covered.get(end - 1)
        if owner is None:
            end -= 1
            continue
        ins = by_addr[owner]
        if ins.addr in targets or any(byte != 0 for byte in ins.raw):
            break
        end = ins.addr
    return end


def insns_ending_at(by_addr: dict[int, Ins], addr: int, count: int) -> list[Ins] | None:
    """Return the `count` instructions that form a contiguous chain ending at addr."""
    chain: list[Ins] = []
    expect = addr
    for _ in range(count):
        found = None
        for ins in by_addr.values():
            if ins.addr + len(ins.raw) == expect:
                found = ins
                break
        if found is None:
            return None
        chain.append(found)
        expect = found.addr
    chain.reverse()
    return chain


def retf_call_continuation(
    ins: Ins, by_addr: dict[int, Ins], start: int, symbols: Symbols
) -> int | None:
    """File offset of the CS:imm continuation after a call-style retf, or None.

    Proven at file 0x4B008: push cs / push imm16 / push seg / push off / retf.
    The callee retf returns to CS:imm (runtime 5007:3099 -> file 0x4B009).
    """
    if ins.raw != b"\xcb":
        return None
    prev = insns_ending_at(by_addr, ins.addr, 4)
    if prev is None:
        return None
    if prev[0].raw != b"\x0e":
        return None
    if len(prev[1].raw) != 3 or prev[1].raw[0] != 0x68:
        return None
    if prev[2].mnem != "push" or prev[3].mnem != "push":
        return None
    imm = prev[1].raw[1] | (prev[1].raw[2] << 8)
    cat_seg, _cat_off = catalog_pair(start, symbols)
    return (cat_seg << 4) + imm


def retf_tail_transfer(ins: Ins, by_addr: dict[int, Ins]) -> bool:
    """True for the proven tail retf at file 0x4B01A.

    mov bx,[0xa976] / push bx / push ax / retf transfers to that far pointer.
    """
    if ins.raw != b"\xcb":
        return False
    prev = insns_ending_at(by_addr, ins.addr, 3)
    if prev is None:
        return False
    return (
        prev[0].raw == bytes((0x8B, 0x1E, 0x76, 0xA9))
        and prev[1].raw == b"\x53"
        and prev[2].raw == b"\x50"
    )


def walk_function(
    insns: list[Ins],
    start: int,
    limit: int,
    image: bytes,
    jump_tables: dict[int, list[int]],
    lo: int,
    symbols: Symbols,
) -> tuple[int, set[int]]:
    insns = [ins for ins in insns if lo <= ins.addr < limit]
    if not insns or start not in {ins.addr for ins in insns}:
        fail(f"{start:#x} is not an instruction")
    by_addr = {ins.addr: ins for ins in insns}
    reached: set[int] = set()
    pending: list[tuple[int, bool]] = [(start, False)]
    returns: list[int] = []
    while pending:
        addr, is_target = pending.pop()
        if addr in reached or addr < lo or addr >= limit:
            continue
        ins = by_addr.get(addr)
        if ins is None:
            # A branch that lands where nothing was decoded means the listing is
            # incomplete.  Stopping there silently truncates the body, and a
            # truncated body still compiles, so make it an error.  Falling
            # through can legitimately run into padding, hence the flag.
            if is_target:
                fail(f"branch target {addr:#x} of {start:#x} has no instruction")
            continue
        reached.add(addr)
        table = jump_tables.get(addr)
        if table is not None:
            pending.extend((dest, True) for dest in table if lo <= dest < limit and dest != ERROR_EXIT)
            if ins.raw[:3] == BX_TABLE_CALL_PREFIX:
                # The handler ret returns to the instruction after the call.
                pending.append((addr + len(ins.raw), False))
            continue
        fall = ins.addr + len(ins.raw)
        # eff_mnem, not ins.mnem: lift() emits the branch that eff_mnem sees, so
        # dispatching on the raw mnemonic here lost every "o32 jcc" target and
        # dropped all the code below it.
        mnem = eff_mnem(ins)
        if mnem in ("ret", "retf", "retfd", "iret"):
            returns.append(addr)
            if mnem == "retf":
                cont = retf_call_continuation(ins, by_addr, start, symbols)
                if cont is not None and lo <= cont < limit:
                    pending.append((cont, True))
            continue
        dest = rel_target(ins)
        if mnem == "jmp":
            if dest is not None and lo <= dest < limit and dest != ERROR_EXIT:
                pending.append((dest, True))
            continue
        if mnem in BRANCH_FALL:
            if dest is not None and lo <= dest < limit and dest != ERROR_EXIT:
                pending.append((dest, True))
        if fall < limit:
            pending.append((fall, False))
    if not reached:
        fail(f"nothing reached from {start:#x}")
    if returns:
        end = max(by_addr[addr].addr + len(by_addr[addr].raw) for addr in reached)
    else:
        end = trim_zero_padding(insns, lo, limit, image)
    return end, reached


def function_reach(
    start: int, symbols: Symbols, image: bytes
) -> tuple[int, set[int]]:
    limit, insns, jump_tables = function_listing(start, symbols, image)
    return walk_function(
        insns, start, limit, image, jump_tables, lower_bound(start, symbols), symbols
    )


def function_end(start: int, symbols: Symbols, image: bytes) -> int:
    end, _ = function_reach(start, symbols, image)
    return end


def write_if_changed(path: Path, text: str) -> bool:
    """Rewrite a shared header only when its text really changed.

    runtime.h includes global.h and every src body includes calls.h, so an
    unconditional rewrite dirties all translation units and forces a full
    MSBuild recompile for one lifted function.
    """
    if path.is_file() and path.read_text(encoding="utf-8") == text:
        return False
    path.write_text(text, encoding="utf-8")
    return True


def add_to_vcxproj(name: str) -> bool:
    """Append <ClCompile Include="<name>.cpp" /> to the source ItemGroup."""
    path = SRC_DIR / "itsdemo_lifted.vcxproj"
    if not path.is_file():
        return False
    data = path.read_bytes()
    marker = f'<ClCompile Include="{name}.cpp"'.encode("utf-8")
    if marker in data:
        write_lifted_filters()
        return False
    lines = data.splitlines(keepends=True)
    last = max(i for i, line in enumerate(lines) if b"<ClCompile Include=" in line)
    prev = lines[last]
    ending = b"\r\n" if prev.endswith(b"\r\n") else b"\n"
    stripped = prev.rstrip(b"\r\n")
    indent = stripped[: len(stripped) - len(stripped.lstrip())]
    lines.insert(last + 1, indent + f'<ClCompile Include="{name}.cpp" />'.encode("utf-8") + ending)
    path.write_bytes(b"".join(lines))
    write_lifted_filters()
    return True


def handwritten_src(path: Path) -> bool:
    """True when path is a shipped body the lifter must not overwrite."""
    if path.name.startswith("dyn_far_"):
        return True
    if not path.is_file():
        return False
    body = path.read_text(encoding="utf-8")
    low = body.lower()
    if "handwritten" in low or "hand-maintained" in low or "host-side" in low:
        return True
    if '#include "platform.h"' in body:
        return True
    if "host_ptr32" in body and "Lifted from the 32-bit" not in body:
        return True
    if "catalog " not in body and "Lifted from the 32-bit" not in body:
        return True
    return False


def save_src(text: str, symbols: Symbols, start: int) -> tuple[str, bool]:
    name = symbols.ident.get(start, f"nosym_{start:x}")
    dest = SRC_DIR / f"{name}.cpp"
    if name.startswith("dyn_far_") or handwritten_src(dest):
        fail(f"refusing to overwrite handwritten {name}.cpp")
    far = "FAR void" in text.split("{", 1)[0]
    path = SRC_DIR / "calls.h"
    existing: dict[str, bool] = {}
    if path.is_file():
        for match in re.finditer(r"^(FAR )?void (\w+)\(void\);", path.read_text(encoding="utf-8"), re.M):
            existing[match.group(2)] = bool(match.group(1))
    for call_name, is_far_call in CALLS:
        if call_name == name:
            continue
        if is_far_call:
            existing[call_name] = True
        else:
            existing.setdefault(call_name, False)
    existing[name] = far
    call_lines = ["#pragma once", "#include \"runtime.h\"", ""]
    for call_name in sorted(existing):
        prefix = "FAR " if existing[call_name] else ""
        call_lines.append(f"{prefix}void {call_name}(void);")
    call_lines.append("")
    write_if_changed(path, "\n".join(call_lines))
    (SRC_DIR / f"{name}.cpp").write_text(
        "#include \"runtime.h\"\n#include \"calls.h\"\n\n" + text,
        encoding="utf-8",
    )
    return name, add_to_vcxproj(name)


def parse_addr(text: str) -> int:
    try:
        value = int(text, 0)
    except ValueError as exc:
        raise argparse.ArgumentTypeError(text) from exc
    if value < 0:
        raise argparse.ArgumentTypeError(text)
    return value


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Lift unpacked_image.bin from a file offset to tmp/decomp_*.c",
    )
    parser.add_argument("start", type=parse_addr, help="File offset (decimal or 0x hex)")
    parser.add_argument(
        "--no-src",
        action="store_true",
        help="Survey only: write tmp/decomp_*.c, leave lifted/ and itsdemo_lifted.vcxproj untouched",
    )
    args = parser.parse_args()
    if args.no_src:
        global WRITE_SRC
        WRITE_SRC = False
    symbols = Symbols()
    image = (REPO_ROOT / "data" / "bin" / "unpacked_image.bin").read_bytes()
    end, reachable = function_reach(args.start, symbols, image)
    low = min(reachable)
    length = end - low

    _, all_insns, jump_tables = function_listing(args.start, symbols, image)
    insns = [
        ins for ins in all_insns
        if low <= ins.addr < end and ins.addr in reachable
    ]
    if not insns:
        fail(f"listing has no instructions in [{low}, {end})")

    accesses = load_saved_accesses(SRC_DIR / "global.h")
    merge_access(accesses, collect_accesses(insns))
    for off, widths in accesses.items():
        for width in widths:
            if off < 0 or off + width > symbols.data_size:
                fail(f"DS access {off:#x} width {width} outside DATA")
    global FIELD
    FIELD = build_globals(accesses, symbols)
    global FIELD_ENABLED
    FIELD_ENABLED = args.start not in DSREL_FUNCS

    TMP_DIR.mkdir(parents=True, exist_ok=True)
    text = lift(insns, args.start, symbols, jump_tables)
    out_path = TMP_DIR / f"decomp_0x{args.start:X}_0x{length:X}.c"
    out_path.write_text(text, encoding="utf-8")
    saved = ""
    if WRITE_SRC and "TBD" not in text and "tbd_" not in text and "near/far unknown" not in text:
        name, added = save_src(text, symbols, args.start)
        saved = f"  src={name}.cpp" + ("  vcxproj=added" if added else "")
    print(
        f"ok  {out_path.relative_to(REPO_ROOT).as_posix()}"
        f"  TBD={text.count('TBD')}  tbd_={text.count('tbd_')}{saved}"
    )


if __name__ == "__main__":
    main()
