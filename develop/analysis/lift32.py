#!/usr/bin/env python3
"""Lift a .32 flat 32-bit engine module into C++ translation units.

A .32 module is one flat 32-bit code+data image that Triton loads into a single DOS
memory block; the module CS and DS are that block own selector, so every operand is
module-relative. The module never leaves its own code (no int, no ports, no far calls
out), so the whole reachable set can be transliterated into C++ on the existing
16-bit-stack register model.

Each reachable function becomes lifted/PREFIX_OFFSET.cpp (file offset, leading zeros
stripped), matching the project one-function-per-file convention. Indirect call/jmp
through a table of far pointers (selector half always 0 = "same CS") becomes a switch
over the index register, like lifted/nosym_2a6d0.cpp.

Usage:
  python develop/analysis/lift32.py data/megafile/VRVECLIN.32            # report only
  python develop/analysis/lift32.py data/megafile/VRVECLIN.32 --write    # emit src files

Re-lifting a module that is already in lifted/: the module header only exposes its init
entries, so the display-list / dispatch leaf offsets must be seeded. Take them from the
module's table in lifted/far32_targets.cpp, e.g.

  python develop/analysis/lift32.py data/megafile/WALL_320.32 --write --seed 1260 --seed 14A0 `
    --seed 28F0 --seed 3D10 --seed 50F0 --seed 52E0 --seed 54D0 --seed 5790 `
    --seed 5AA0 --seed 5D70 --seed 6010 --seed 6110 --seed 6496

--write overwrites lifted/<name>.cpp with no backup, and the lifter does not reproduce the
manual work in those files (dyn_far_* call sites, comments). Diff first:
  git diff --stat -- lifted/<PREFIX>_*
"""
import argparse
import os

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
LIFT_DIR = os.path.join(REPO_ROOT, 'lifted')

# VRVECLIN walk/drain loop-backs. The EXE keeps these jmps on a flat guest
# stack. A C tail call of the same edges recurses on the host stack under /Od.
VRVECLIN_WALK = 0x79DB
VRVECLIN_WALK_LOOP = 0x79D7
VRVECLIN_WALK_ADD = 0x79D8
VRVECLIN_DRAIN = 0x7916
VRVECLIN_WALK_HELPERS = {0x897A, 0x8B4E, 0x8CF7}
VRVECLIN_DRAIN_HELPERS = {0x897A, 0x8B4E, 0x8CF7}
VRVECLIN_POP_RETURN = {0x8A4D, 0x8B4E, 0x8CF7}

from capstone import Cs, CS_ARCH_X86, CS_MODE_32
from capstone.x86 import (X86_REG_EAX, X86_REG_ECX, X86_REG_EDX, X86_REG_EBX,
                          X86_REG_ESP, X86_REG_EBP, X86_REG_ESI, X86_REG_EDI,
                          X86_REG_AL, X86_REG_CL, X86_REG_DL, X86_REG_BL,
                          X86_REG_AH, X86_REG_CH, X86_REG_DH, X86_REG_BH,
                          X86_REG_AX, X86_REG_CX, X86_REG_DX, X86_REG_BX,
                          X86_REG_SP, X86_REG_BP, X86_REG_SI, X86_REG_DI,
                          X86_REG_ES, X86_REG_CS, X86_REG_SS, X86_REG_DS,
                          X86_REG_FS, X86_REG_GS)

REG = 1
IMM = 2
MEM = 3

# capstone register id -> the runtime.h register macro
REGMAC = {
    X86_REG_EAX: 'l_eax', X86_REG_ECX: 'l_ecx', X86_REG_EDX: 'l_edx', X86_REG_EBX: 'l_ebx',
    X86_REG_ESP: 'l_esp', X86_REG_EBP: 'l_ebp', X86_REG_ESI: 'l_esi', X86_REG_EDI: 'l_edi',
    X86_REG_AX: 'l_ax', X86_REG_CX: 'l_cx', X86_REG_DX: 'l_dx', X86_REG_BX: 'l_bx',
    X86_REG_SP: 'l_sp', X86_REG_BP: 'l_bp', X86_REG_SI: 'l_si', X86_REG_DI: 'l_di',
    X86_REG_AL: 'l_al', X86_REG_CL: 'l_cl', X86_REG_DL: 'l_dl', X86_REG_BL: 'l_bl',
    X86_REG_AH: 'l_ah', X86_REG_CH: 'l_ch', X86_REG_DH: 'l_dh', X86_REG_BH: 'l_bh',
    X86_REG_ES: 'l_es', X86_REG_CS: 'l_cs', X86_REG_SS: 'l_ss', X86_REG_DS: 'l_ds',
    X86_REG_FS: 'l_fs', X86_REG_GS: 'l_gs',
}
R32 = {X86_REG_EAX, X86_REG_ECX, X86_REG_EDX, X86_REG_EBX, X86_REG_ESP,
       X86_REG_EBP, X86_REG_ESI, X86_REG_EDI}
SS_BASES = {X86_REG_BP, X86_REG_SP, X86_REG_EBP, X86_REG_ESP}

# jump condition -> the C predicate the existing lifted files use
COND = {
    'jo': 'l_of', 'jno': '!l_of',
    'jb': 'l_cf', 'jae': '!l_cf', 'je': 'l_zf', 'jne': '!l_zf',
    'jbe': '(l_cf || l_zf)', 'ja': '(!l_cf && !l_zf)',
    'js': 'l_sf', 'jns': '!l_sf',
    'jl': '(l_sf != l_of)', 'jge': '(l_sf == l_of)',
    'jle': '(l_zf || (l_sf != l_of))', 'jg': '(!l_zf && (l_sf == l_of))',
}
MASK = {8: 0xFF, 16: 0xFFFF, 32: 0xFFFFFFFF}
FM = {8: 'fm8', 16: 'fm16', 32: 'fm32'}


def bits(op):
    """capstone reports operand size in bytes; the runtime helpers take bit widths."""
    return op.size * 8


# Instruction prefixes that may precede the opcode. Used to read the operand-size
# prefix directly, because capstone reports the *operand* size for push/pop of a
# segment register (always 2) even though a 32-bit-mode push of a selector writes
# 4 bytes onto the stack.
PREFIXES = {0x66, 0x67, 0xF0, 0xF2, 0xF3, 0x2E, 0x36, 0x3E, 0x26, 0x64, 0x65}


def pfx(ins, byte):
    """True if `byte` appears in the prefix run of the encoding."""
    for b in ins.bytes:
        if b == byte:
            return True
        if b not in PREFIXES:
            return False
    return False


SEGREGS = {X86_REG_ES, X86_REG_CS, X86_REG_SS, X86_REG_DS, X86_REG_FS, X86_REG_GS}


# Displacement fields whose base is not an immediate store but a register loaded from a
# table (VRVECLIN.32: 0x539B `mov edx, [eax*4 + 0x4bd8]` then 0x53A2 `mov [0x54ee], edx`
# and 0x53D8 `mov [0x5423], edx`). The table at 0x4BD8 holds the candidate bases.
# VRSPR320.32: 0x1E40 `mov edx, [eax*4 + 0xd30]` then 0x1E47 `mov [0x1f94], edx` (the
# disp32 of the `call [ecx*4 + disp]` at 0x1F91); the table at 0xD30 holds the bases.
# Keys are (module prefix, field address).
EXTRA_BASES = {
    ('VRVECLIN', 0x54EE): (0x4C00, 0x4CE0, 0x50F0, 0x4F80, 0x4E30),
    ('VRVECLIN', 0x5423): (0x4C00, 0x4CE0, 0x50F0, 0x4F80, 0x4E30),
    ('VRSPR320', 0x1F94): (0x16C0, 0x17A0, 0x18E0, 0x1A20, 0x1B80),
}

class Lifter:
    def __init__(self, data, code_lo, code_hi, prefix):
        self.data = data
        self.md = Cs(CS_ARCH_X86, CS_MODE_32)
        self.md.detail = True
        self.ins = {}          # offset -> Insn
        self.succ = {}         # offset -> branch targets
        self.stop = {}         # offset -> terminator kind
        self.call_t = set()
        self.jmp_t = set()
        self.jcc_t = set()
        self.tbl_jmp = set()     # static jump-table targets: labels inside the owner
        self.tbl_call = set()    # static call-table targets: separate functions
        self.tables = {}       # site -> (table_off, [targets], kind)
        self.ind_sites = {}    # site -> (kind, operand) for every memory-indirect jmp/call
        self.dyn = set()       # sites whose table base is only known at run time
        self.dyn_info = {}     # dyn site -> [(base, [targets]), ...]
        self.selfmod = set()   # operand fields the module patches at run time
        # A self-patched operand field lives in the module's code block, so the lift reads it
        # through l_cs. DS/FS are live CPU state: the rasterizers retarget them (WALL_320 14A0
        # points FS at the texture), and a read through them then lands on another block.
        self.fimm = {}         # insn -> address of its imm field
        self.fimm_size = {}    # insn -> imm field size in bytes (1, 2, or 4)
        self.fdisp = {}        # insn -> address of its disp32 field
        self.patch_vals = {}   # patched field -> immediates stored into it
        self.patch_small = {}  # patched field -> 8/16-bit immediates stored into it
        self.cur = None        # insn currently being emitted
        self.externals = []
        self.cross = []
        self.unowned = []
        self.code_lo = code_lo
        self.code_hi = code_hi
        self.prefix = prefix
        self.seeds = []
        self.pending = []
        self.mid_entries = set()  # interior offsets another function jumps to
        self.reg_jmps = {}        # jmp-reg site -> patched module offsets
        self.patched_jmps = {}    # patched rel jump -> [(raw displacement, target)]
        self.patch_regs = {}      # patched field -> [(store offset, source register)]
        self.patch_seg = {}       # patched field -> segment registers of the stores
        self.computed_rets = {}   # near ret -> plot-chain entry offsets

    # ---------- decoding ----------
    def decode(self, off):
        if off in self.ins:
            return self.ins[off]
        for ins in self.md.disasm(self.data[off:off + 16], off, count=1):
            self.ins[off] = ins
            return ins
        return None

    def mn(self, ins):
        """Capstone names the DS override on an indirect branch "notrack".
        The operand is still the memory target (VRVECLIN +0x25A1)."""
        m = ins.mnemonic
        if m.startswith('notrack '):
            return m.split(' ', 1)[1]
        return m

    def rd16(self, off):
        return self.data[off] | (self.data[off + 1] << 8)

    def rd32(self, off):
        return self.rd16(off) | (self.rd16(off + 2) << 16)

    def plausible(self, off):
        return self.code_lo <= off and off < self.code_hi

    def read_table(self, off, cap=None):
        """A table of 32-bit near targets (module-relative offsets). The indirect transfers
        that use them are ff /2 and ff /4 with a dword operand, so the entries are plain
        offsets, not far pointers. cap is the index mask width when the site ANDs the
        index with 2^n-1 (VRVECLIN +0x7953 is 16 entries; the next dword is 0x1B8)."""
        out = []
        i = off
        while i + 4 <= len(self.data):
            if cap is not None and len(out) >= cap:
                break
            v = self.rd32(i)
            if not self.plausible(v):
                break
            out.append(v)
            i += 4
        return out

    def prev_ins(self, off):
        for start, ins in self.ins.items():
            if start + ins.size == off:
                return ins
        return None

    def table_cap(self, site_off):
        """Cap a jump table by `and index, 2^n-1` a few instructions above the site."""
        off = site_off
        for _ in range(6):
            prev = self.prev_ins(off)
            if prev is None:
                return None
            m = self.mn(prev)
            if m == 'and' and len(prev.operands) >= 2 and prev.operands[1].type == IMM:
                imm = prev.operands[1].imm & 0xFFFFFFFF
                if imm > 0 and (imm & (imm + 1)) == 0:
                    return imm + 1
                return None
            if m in ('shr', 'shl', 'sar', 'mov', 'movzx', 'movsx'):
                off = prev.address
                continue
            return None
        return None

    # ---------- discovery ----------
    def queue(self, t):
        if self.plausible(t) and t not in self.succ:
            self.pending.append(t)

    def note_indirect(self, off, ins, kind):
        if kind not in ('jmp', 'call'):
            return
        op = ins.operands[0]
        if op.type != MEM:
            self.externals.append((off, ins.mnemonic + ' ' + ins.op_str, 'indirect ' + kind))
            return
        self.ind_sites[off] = (kind, op)
        m = op.mem
        if m.base and m.index:
            return                      # computed target: only resolvable at run time
        tg = self.read_table(m.disp, self.table_cap(off))
        if not tg:
            return                      # displacement is a placeholder that gets patched
        self.tables[off] = (m.disp, tg, kind)
        if kind == 'call':
            for t in tg:
                self.tbl_call.add(t)
                self.queue(t)
        else:
            self.succ[off] = list(tg)
            for t in tg:
                self.tbl_jmp.add(t)
                self.queue(t)

    def sweep(self, start):
        off = start
        while True:
            ins = self.decode(off)
            if ins is None:
                self.externals.append((off, '?', 'undecodable'))
                return
            m = self.mn(ins)
            self.succ[off] = []
            if m in ('ret', 'retn'):
                self.stop[off] = 'ret'
                return
            if m == 'retf':
                self.stop[off] = 'retf'
                return
            if m == 'int3':
                self.stop[off] = 'int3'
                return
            if m == 'jmp':
                if ins.operands[0].type == IMM:
                    t = ins.operands[0].imm
                    self.jmp_t.add(t)
                    self.succ[off].append(t)
                    self.queue(t)
                    self.stop[off] = 'jmp'
                    return
                self.note_indirect(off, ins, 'jmp')
                self.stop[off] = 'jmp-i'
                return
            if m in COND:
                if ins.operands[0].type == IMM:
                    t = ins.operands[0].imm
                    self.jcc_t.add(t)
                    self.succ[off].append(t)
                    self.queue(t)
                    off += ins.size
                    continue
                self.note_indirect(off, ins, 'jcc')
                self.stop[off] = 'jcc-i'
                return
            if m == 'call':
                op = ins.operands[0]
                if op.type == IMM:
                    t = op.imm
                    self.call_t.add(t)
                    self.succ[off].append(t)
                    self.queue(t)
                else:
                    self.note_indirect(off, ins, 'call')
                off += ins.size
                continue
            if m in ('int', 'int1', 'into', 'iret', 'iretd', 'in', 'out', 'ins', 'outs',
                     'lret', 'loop', 'loope', 'loopne', 'bt', 'bts', 'lock', 'finit',
                     'callf', 'jmpf'):
                self.externals.append((off, ins.mnemonic + ' ' + ins.op_str, 'escape'))
                self.stop[off] = 'escape'
                return
            off += ins.size

    def discover(self, seeds):
        self.pending = list(seeds)
        while self.pending:
            s = self.pending.pop()
            if self.plausible(s) and s not in self.succ:
                self.sweep(s)
        return len(self.ins)

    # ---------- self-modifying code ----------
    """The module patches its own instruction operands at run time: an init routine writes a
    real address into the imm32/disp32 field of an instruction that was assembled with a
    placeholder (0xbc614e / 0xbc61ee), and the mode-dispatch routines write a table base into
    the disp32 field of an indirect jmp/call. Both are modelled faithfully by reading the field
    back out of the image at run time (fm32(l_cs, <field address>)), since the loaded block is
    writable and the module's own stores land in it.

    The read goes through l_cs, the module's own code selector, and NOT through whatever DS/FS
    the reading function happens to hold: the field lives in the code block, and DS/FS are live
    data selectors that the module retargets mid-function (WALL_320 moves FS to a plane struct
    and then to a per-object base; reading the DC9/E23 sentinels through that FS returned the
    struct's bytes - 0x20202020, ASCII spaces - and the floor renderer drew its plane at
    Y=536971264). A code selector cannot be retargeted by a data store, so it always addresses
    the block that holds the field. Where the module does address its own image through DS/FS
    (VRVECLIN's [ds:0x12] code alias, WALL_320's [cs:0x82] saved FS), the lifted code keeps
    that selector in a named local (code_ds / code_fs) and reads the field through it."""

    STORES = ('mov', 'movzx', 'movsx', 'movabs', 'movbe', 'and', 'or', 'add', 'adc', 'sub',
              'sbb', 'xor', 'not', 'neg', 'inc', 'dec', 'xchg', 'imul', 'shl', 'shr', 'sar',
              'rol', 'ror', 'rcr', 'rcl', 'shld', 'shrd', 'cmp', 'test', 'bt', 'bts', 'btc',
              'btr', 'xadd', 'cmpxchg')

    def rel_width(self, ins):
        """Encoding width of a relative jmp/jcc/call displacement, or None."""
        b = bytes(ins.bytes)
        i = 0
        while i < len(b) and b[i] in (0x66, 0x67, 0xF2, 0xF3, 0x2E, 0x3E, 0x26,
                                      0x64, 0x65, 0x36):
            i += 1
        if i >= len(b):
            return None
        op = b[i]
        if op in (0xE8, 0xE9) or (op == 0x0F and i + 1 < len(b) and 0x80 <= b[i + 1] <= 0x8F):
            return 4
        if op in (0xEB, 0xE3) or 0x70 <= op <= 0x7F or 0xE0 <= op <= 0xE2:
            return 1
        return None

    def rel_target(self, off, ins, raw, width):
        if width == 1:
            disp = raw - 256 if raw >= 128 else raw
        else:
            disp = raw - 0x100000000 if raw >= 0x80000000 else raw
        return (off + len(ins.bytes) + disp) & 0xFFFFFFFF

    def field_imm(self, off, ins):
        """Locate an imm8/imm16/imm32 or disp32 field. Patched forms keep the
        field in the last N bytes of the encoding. A relative branch keeps its
        displacement there; capstone reports the target, not those bytes."""
        nbytes = len(ins.bytes)
        width = self.rel_width(ins)
        if (width and ins.operands and ins.operands[0].type == IMM
                and nbytes >= width):
            raw = int.from_bytes(ins.bytes[-width:], 'little')
            if self.rel_target(off, ins, raw, width) == (ins.operands[0].imm & 0xFFFFFFFF):
                return ('imm', off + nbytes - width, width)
        for op in ins.operands:
            if op.type != IMM or op.size not in (1, 2, 4) or nbytes < op.size:
                continue
            mask = (1 << (8 * op.size)) - 1
            v = int.from_bytes(ins.bytes[-op.size:], 'little')
            if (op.imm & mask) == v:
                return ('imm', off + nbytes - op.size, op.size)
        if nbytes >= 4:
            v = int.from_bytes(ins.bytes[-4:], 'little')
            for op in ins.operands:
                if op.type == MEM and op.mem.disp and (op.mem.disp & 0xFFFFFFFF) == v:
                    return ('disp', off + nbytes - 4, 4)
        return None

    def field32(self, off, ins):
        """Locate the 32-bit imm/disp field. In every form the module patches it is the last
        four bytes of the encoding, which the value comparison below confirms."""
        r = self.field_imm(off, ins)
        if r and r[2] == 4:
            return (r[0], r[1])
        return None

    def find_selfmod(self):
        self.selfmod = set()
        self.fimm = {}
        self.fimm_size = {}
        self.fdisp = {}
        self.patch_vals = {}
        self.patch_small = {}
        self.patch_regs = {}
        self.patch_seg = {}
        stores = set()
        field_size = {}
        for off, ins in self.ins.items():
            r = self.field_imm(off, ins)
            if r:
                if r[0] == 'imm':
                    self.fimm[off] = r[1]
                    self.fimm_size[off] = r[2]
                else:
                    self.fdisp[off] = r[1]
                field_size[r[1]] = r[2]
            ops = ins.operands
            if not ops or ops[0].type != MEM or ins.mnemonic not in self.STORES:
                continue
            m = ops[0].mem
            if m.base or m.index or not self.code_lo <= m.disp < self.code_hi:
                continue
            stores.add(m.disp)
            self.patch_seg.setdefault(m.disp, set()).add(m.segment or X86_REG_DS)
            if len(ops) > 1 and ops[1].type == IMM and ops[1].size == 4:
                self.patch_vals.setdefault(m.disp, set()).add(ops[1].imm & 0xFFFFFFFF)
            elif len(ops) > 1 and ops[1].type == IMM and ops[1].size in (1, 2):
                mask = (1 << (8 * ops[1].size)) - 1
                self.patch_small.setdefault(m.disp, set()).add(ops[1].imm & mask)
            elif (len(ops) > 1 and ops[1].type == REG and self.mn(ins) == 'mov'):
                self.patch_regs.setdefault(m.disp, set()).add((off, ops[1].reg))
        for fa in list(self.fimm.values()) + list(self.fdisp.values()):
            width = field_size.get(fa, 4)
            if any(fa + k in stores for k in range(width)):
                self.selfmod.add(fa)

    def classify(self):
        self.dyn = set()
        for off in self.ind_sites:
            fa = self.fdisp.get(off)
            if fa in self.selfmod:
                self.dyn.add(off)
                self.tables.pop(off, None)
            elif off not in self.tables:
                self.dyn.add(off)       # computed target, no static table

    def refine(self):
        """The patched indirect sites select between several tables at run time. Enumerate
        every base the module can install, so the dispatch stays a static nested switch and
        the targets stay labels inside the owning function."""
        self.dyn_info = {}
        for _ in range(8):
            self.find_selfmod()
            self.classify()
            new = []
            for off in sorted(self.dyn):
                kind, op = self.ind_sites[off]
                fa = self.fdisp.get(off)
                bases = sorted(set(self.patch_vals.get(fa, ())) | set(EXTRA_BASES.get((self.prefix, fa), ())))
                info = []
                for i, base in enumerate(bases):
                    tg = self.read_table(base, self.table_cap(off))
                    if i + 1 < len(bases):
                        tg = tg[:(bases[i + 1] - base) // 4]
                    if tg:
                        info.append((base, tg))
                        for t in tg:
                            if kind == 'call':
                                self.tbl_call.add(t)
                            else:
                                self.tbl_jmp.add(t)
                            if t not in self.succ:
                                new.append(t)
                self.dyn_info[off] = info
                if kind == 'call':
                    self.succ[off] = []
                else:
                    self.succ[off] = [t for _, tg in info for t in tg]
            if not new:
                break
            self.discover(new)

    # ---------- function partition ----------
    def follow(self, o):
        """Fall-through successor of an instruction (empty where the flow ends)."""
        if self.stop.get(o):
            return []
        return [o + self.ins[o].size]

    def functions(self):
        """A function is an entry point plus everything reachable without crossing another
        entry. Static jump-table targets are deliberately NOT entries: the switch that
        reaches them is a jump inside the same frame, so they have to stay labels in the
        owning body. Call-table targets and patched-table targets are entries because the
        host reaches them through a real call."""
        entries = set(self.call_t) | self.tbl_call | set(self.seeds) | self.mid_entries
        entries = {e for e in entries if self.plausible(e)}
        self.entries = entries
        owner = {}

        def grow(e):
            stack = [e]
            while stack:
                o = stack.pop()
                if o in owner or o not in self.ins:
                    continue
                if o != e and o in entries:
                    continue
                owner[o] = e
                for t in self.succ.get(o, []) + self.follow(o):
                    stack.append(t)

        for e in sorted(entries):
            grow(e)
        while True:
            free = [o for o in self.ins if o not in owner]
            if not free:
                break
            e = min(free)
            entries.add(e)
            self.unowned.append(e)
            grow(e)
        funcs = {}
        if self.prefix == 'VRVECLIN' and VRVECLIN_WALK in entries:
            # +0x79D7 is the walk loop-back (pop esi; add esi,0x24), not a
            # separate host function. Keep it inside VRVECLIN_79DB.
            for o in (VRVECLIN_WALK_LOOP, VRVECLIN_WALK_ADD):
                if o in self.ins:
                    owner[o] = VRVECLIN_WALK
        for o, e in owner.items():
            funcs.setdefault(e, []).append(o)
        return {e: sorted(v) for e, v in funcs.items()}

    # ---------- expressions ----------
    def reg(self, rid):
        return REGMAC.get(rid, 'REG%d' % rid)

    def addr(self, m):
        terms = []
        a16 = False
        if m.base:
            terms.append(self.reg(m.base))
            a16 = m.base not in R32
        if m.index:
            terms.append('%s * %d' % (self.reg(m.index), m.scale))
            if m.index not in R32:
                a16 = True
        s = ' + '.join(terms) if terms else '0'
        if m.disp:
            if self.fdisp.get(self.cur) in self.selfmod:
                s += ' + fm32(l_cs, 0x%X)' % self.fdisp[self.cur]
            else:
                s += ' + 0x%X' % m.disp if m.disp > 0 else ' - 0x%X' % -m.disp
        if a16:
            s = '(uint32_t)(uint16_t)(%s)' % s
        return s

    def seg(self, m):
        if m.segment:
            return self.reg(m.segment)
        if m.base in SS_BASES:
            return 'l_ss'
        return 'l_ds'

    def fm(self, op, size):
        m = op.mem
        return '%s(%s, (uint32_t)(%s))' % (FM[size], self.seg(m), self.addr(m))

    def rd(self, op, size):
        if op.type == REG:
            return self.reg(op.reg)
        if op.type == IMM:
            fa = self.fimm.get(self.cur)
            if fa in self.selfmod:
                # 8-bit shift counts and 16-bit compare immediates are patched
                # too (WALL_320 0x6627, VRFLR320 0x42F2 / 0x41E4). Read the
                # live field; the image byte is only the assembled placeholder.
                width = self.fimm_size.get(self.cur, 4)
                return '%s(l_cs, 0x%X)' % (FM[width * 8], fa)
            return '0x%X' % (op.imm & MASK[size])
        return self.fm(op, size)

    def wr(self, op, expr):
        return '%s = %s;' % (self.wtar(op), expr)

    def wtar(self, op):
        """Assignment target for an operand. Never use op.reg on a memory
        operand: capstone's x86 operand is a union, so op.reg reads the
        segment field (xchg word ptr es:[..], ax would otherwise assign to l_es)."""
        if op.type == REG:
            return self.reg(op.reg)
        return self.fm(op, bits(op))

    def name(self, off):
        return '%s_%X' % (self.prefix, off)

    def label(self, off):
        return 'L_%X' % off

    def rmw(self, out, op, fn, args, size):
        """Read-modify-write with a temporary so a memory destination is read only once."""
        if op.type == MEM:
            out.append('    { uint%d_t t = %s; t = %s(%s); %s = t; }'
                       % (size, self.rd(op, size), fn, args, self.fm(op, size)))
        else:
            out.append('    %s = %s(%s);' % (self.reg(op.reg), fn, args))

    # ---------- emission ----------
    def emit_ops(self, off, ins, out, body):
        self.cur = off
        m = self.mn(ins)
        ops = ins.operands
        n = len(ops)
        out.append('    /* %05X  %s */' % (off, (ins.mnemonic + ' ' + ins.op_str).strip()))

        def target(t):
            """A branch either stays in this frame (a label) or lands on another lifted entry,
            which is a tail call: the frame our own caller built is the one it returns through."""
            if t in body:
                return ('goto', self.label(t))
            self.cross.append((off, m, t))
            if t not in self.entries:
                return ('none', 'L_%X' % t)
            return ('call', self.name(t))

        def emit_xfer(t, cond):
            """VRVECLIN walk/drain loop-backs stay flat: goto in the owner, return in a helper."""
            if self.prefix != 'VRVECLIN':
                return False
            fn = getattr(self, 'cur_fn', None)
            if t == VRVECLIN_WALK_LOOP and fn in VRVECLIN_POP_RETURN:
                if cond:
                    out.append('    if (%s) { l_esi = pop32(); return; }' % cond)
                else:
                    out.append('    l_esi = pop32();')
                    out.append('    return;')
                return True
            if t == VRVECLIN_DRAIN and fn in VRVECLIN_POP_RETURN:
                if cond:
                    out.append('    if (%s) return;' % cond)
                else:
                    out.append('    return;')
                return True
            if (fn == VRVECLIN_WALK and t in VRVECLIN_WALK_HELPERS
                    and t in self.entries):
                if cond:
                    out.append('    if (%s) { %s(); goto %s; }'
                               % (cond, self.name(t), self.label(VRVECLIN_WALK_ADD)))
                else:
                    out.append('    %s();' % self.name(t))
                    out.append('    goto %s;' % self.label(VRVECLIN_WALK_ADD))
                return True
            if (fn == VRVECLIN_DRAIN and t in VRVECLIN_DRAIN_HELPERS
                    and t in self.entries):
                if cond:
                    out.append('    if (%s) { %s(); goto %s; }'
                               % (cond, self.name(t), self.label(VRVECLIN_DRAIN)))
                else:
                    out.append('    %s();' % self.name(t))
                    out.append('    goto %s;' % self.label(VRVECLIN_DRAIN))
                return True
            return False

        if m == 'nop':
            return
        if m == 'int3':
            """The module's unreachable-code traps poison every register with a small constant
            and then hit int3, so control must never continue past one of them."""
            out.append('    int3_trap(0x%X);' % off)
            out.append('    return;')
            return
        if m == 'mov':
            out.append('    %s' % self.wr(ops[0], self.rd(ops[1], bits(ops[0]))))
            return
        if m in ('movzx', 'movsx'):
            # sign/zero extend by the SOURCE width (decompile_range.py emits
            # dest = (uint{dest*8}_t)(int{src*8}_t)(src)). Keying the cast on the
            # destination width zero-extends a byte source: that is the movsx bug
            # that produced the full-height plane records (findings.md).
            sb, db = bits(ops[1]), bits(ops[0])
            ext = 'int' if m == 'movsx' else 'uint'
            out.append('    %s' % self.wr(ops[0],
                       '(uint%d_t)(%s%d_t)(%s)' % (db, ext, sb, self.rd(ops[1], sb))))
            return
        if m in ('les', 'lfs', 'lgs', 'lss', 'lds'):
            seg = {'les': 'l_es', 'lfs': 'l_fs', 'lgs': 'l_gs', 'lss': 'l_ss', 'lds': 'l_ds'}[m]
            base = self.seg(ops[1].mem)
            a = self.addr(ops[1].mem)
            osz = bits(ops[0])
            # m16:16 (or m32:16) far pointer: the low word/dword is the offset,
            # the word above it is the segment.
            out.append('    %s = %s(%s, (uint32_t)(%s));'
                       % (self.reg(ops[0].reg), FM[osz], base, a))
            out.append('    %s = fm16(%s, (uint32_t)((%s) + %d));' % (seg, base, a, osz // 8))
            return
        if m == 'lea':
            out.append('    %s' % self.wr(ops[0], '(uint32_t)(%s)' % self.addr(ops[1].mem)))
            return
        if m == 'push':
            if ops[0].type == REG and ops[0].reg in SEGREGS:
                # A 32-bit-mode push of a selector writes 4 bytes (zero-extended),
                # which capstone does not reflect in the operand size.
                out.append('    %s(%s);'
                           % ('push' if pfx(ins, 0x66) else 'push32',
                              self.reg(ops[0].reg)))
            elif bits(ops[0]) == 32:
                out.append('    push32(%s);' % self.rd(ops[0], 32))
            else:
                out.append('    push(%s);' % self.rd(ops[0], 16))
            return
        if m == 'pop':
            if ops[0].type == REG and ops[0].reg in SEGREGS:
                out.append('    %s = %s;'
                           % (self.reg(ops[0].reg),
                              'pop();' if pfx(ins, 0x66)
                              else 'static_cast<uint16_t>(pop32());'))
            elif bits(ops[0]) == 32:
                out.append('    %s = pop32();' % self.reg(ops[0].reg))
            else:
                out.append('    %s = pop();' % self.reg(ops[0].reg))
            return
        if m == 'pushal':
            out.append('    pushad32();')
            return
        if m == 'popal':
            out.append('    popad32();')
            return
        if m == 'enter':
            out.append('    %s(%d);' % ('enter16' if pfx(ins, 0x66) else 'enter32', ops[0].imm))
            return
        if m == 'leave':
            out.append('    %s();' % ('leave16' if pfx(ins, 0x66) else 'leave32'))
            return
        if m in ('add', 'adc', 'sub', 'sbb'):
            fn = {'add': {8: 'add8', 16: 'add16', 32: 'add32'},
                  'adc': {8: 'adc8', 16: 'adc16', 32: 'adc32'},
                  'sub': {8: 'sub8', 16: 'sub16', 32: 'sub32'},
                  'sbb': {8: 'sbb8', 16: 'sbb16', 32: 'sbb32'}}[m][bits(ops[0])]
            self.rmw(out, ops[0], fn, '%s, %s' % (self.rd(ops[0], bits(ops[0])),
                                                  self.rd(ops[1], bits(ops[0]))), bits(ops[0]))
            return
        if m in ('and', 'or', 'xor'):
            fn = {'and': {8: 'and8', 16: 'and16', 32: 'and32'},
                  'or': {8: 'or8', 16: 'or16', 32: 'or32'},
                  'xor': {8: 'xor8', 16: 'xor16', 32: 'xor32'}}[m][bits(ops[0])]
            self.rmw(out, ops[0], fn, '%s, %s' % (self.rd(ops[0], bits(ops[0])),
                                                  self.rd(ops[1], bits(ops[0]))), bits(ops[0]))
            return
        if m == 'not':
            fn = {8: 'not8', 16: 'not16', 32: 'not32'}[bits(ops[0])]
            out.append('    %s' % self.wr(ops[0], '%s(%s)' % (fn, self.rd(ops[0], bits(ops[0])))))
            return
        if m == 'neg':
            fn = {8: 'neg8', 16: 'neg16', 32: 'neg32'}[bits(ops[0])]
            self.rmw(out, ops[0], fn, self.rd(ops[0], bits(ops[0])), bits(ops[0]))
            return
        if m in ('inc', 'dec'):
            fn = {'inc': {8: 'inc8', 16: 'inc16', 32: 'inc32'},
                  'dec': {8: 'dec8', 16: 'dec16', 32: 'dec32'}}[m][bits(ops[0])]
            self.rmw(out, ops[0], fn, self.rd(ops[0], bits(ops[0])), bits(ops[0]))
            return
        if m == 'cmp':
            out.append('    %s(%s, %s);'
                       % ({8: 'flags_sub8', 16: 'flags_sub16', 32: 'flags_sub32'}[bits(ops[0])],
                          self.rd(ops[0], bits(ops[0])), self.rd(ops[1], bits(ops[0]))))
            return
        if m == 'test':
            out.append('    %s(%s & %s);'
                       % ({8: 'flags_log8', 16: 'flags_log16', 32: 'flags_log32'}[bits(ops[0])],
                          self.rd(ops[0], bits(ops[0])), self.rd(ops[1], bits(ops[0]))))
            return
        if m == 'imul':
            if n == 1:
                if bits(ops[0]) == 32:
                    out.append('    imul32_edx_eax(l_edx, l_eax, %s);' % self.rd(ops[0], 32))
                elif bits(ops[0]) == 8:
                    out.append('    imul8_ax(l_ax, %s);' % self.rd(ops[0], 8))
                else:
                    out.append('    imul16_dxax(l_dx, l_ax, %s);' % self.rd(ops[0], 16))
            elif n == 2:
                if bits(ops[0]) == 8:
                    self.externals.add('imul8_r8')
                    out.append('    /* UNHANDLED %s */' % ins.mnemonic)
                    return
                out.append('    %s = %s(%s, %s);'
                           % (self.reg(ops[0].reg), 'imul32' if bits(ops[0]) == 32 else 'imul16',
                              self.reg(ops[0].reg), self.rd(ops[1], bits(ops[0]))))
            else:
                if bits(ops[0]) == 8:
                    self.externals.add('imul8_r8r8')
                    out.append('    /* UNHANDLED %s */' % ins.mnemonic)
                    return
                out.append('    %s = %s(%s, %s);'
                           % (self.reg(ops[0].reg), 'imul32' if bits(ops[0]) == 32 else 'imul16',
                              self.rd(ops[1], bits(ops[0])), self.rd(ops[2], bits(ops[0]))))
            return
        if m in ('mul', 'div', 'idiv'):
            fn = {'mul': ('mul32_edx_eax', 'mul16_dxax', 'mul8_ax'),
                  'div': ('div32_edx_eax', 'div16_dxax', 'div8_ax'),
                  'idiv': ('idiv32_edx_eax', 'idiv16_dxax', 'idiv8_ax')}[m]
            if bits(ops[0]) == 32:
                out.append('    %s(l_edx, l_eax, %s);' % (fn[0], self.rd(ops[0], 32)))
            elif bits(ops[0]) == 8:
                out.append('    %s(l_ax, %s);' % (fn[2], self.rd(ops[0], 8)))
            else:
                out.append('    %s(l_dx, l_ax, %s);' % (fn[1], self.rd(ops[0], 16)))
            return
        if m == 'cdq':
            out.append('    cdq32();')
            return
        if m == 'cwd':
            # 66 99: sign-extend AX into DX. Leaves the high half of EDX alone.
            out.append('    l_dx = (l_ax & 0x8000u) ? 0xFFFFu : 0u;')
            return
        if m == 'cwde':
            # 0F CWDE-family 98 (no 66): sign-extend AX into EAX.
            out.append('    l_eax = (uint32_t)(int32_t)(int16_t)l_ax;')
            return
        if m == 'cqo':
            self.externals.add(m)
            out.append('    /* UNHANDLED %s */' % ins.mnemonic)
            return
        if m in ('stosb', 'stosw', 'stosd', 'rep stosb', 'rep stosw', 'rep stosd',
                 'lodsb', 'lodsw', 'lodsd', 'xlat', 'xlatb',
                 'repe cmpsb', 'rep cmpsb', 'repne cmpsb', 'repe scasb',
                 'rep scasb', 'repne scasb', 'repne movsb', 'repne movsw', 'repne movsd'):
            # every other string form: runtime.h has no 32-bit-address variant, so
            # say so instead of emitting a wrong helper (audit_lift_live.py reports it).
            self.externals.add(m.replace(' ', '_'))
            out.append('    /* UNHANDLED %s */' % ins.mnemonic)
            return
        if m in ('movsb', 'movsw', 'movsd', 'rep movsb', 'rep movsw', 'rep movsd'):
            # A .32 module uses 32-bit addressing, so the address size is 32 and the
            # counter is CX for the byte/word forms (runtime.h *_a32 / *32 helpers).
            sz = {'b': 8, 'w': 16, 'd': 32}[m[-1]]
            rep = m.startswith('rep ')
            fn = {('rep', 8): 'rep_movsb_a32', ('rep', 16): 'rep_movsw_a32',
                  ('rep', 32): 'rep_movsd32', ('', 8): 'movsb_a32',
                  ('', 16): 'movsw_a32', ('', 32): 'movsd32'}[(('rep' if rep else ''), sz)]
            cnt = 'l_ecx' if sz == 32 else 'static_cast<uint16_t>(l_ecx)'
            if rep:
                out.append('    %s(l_ds, l_esi, l_es, l_edi, %s);' % (fn, cnt))
            else:
                out.append('    %s(l_ds, l_esi, l_es, l_edi);' % fn)
            return
        if m in ('stosb', 'stosw', 'stosd', 'rep stosb', 'rep stosw', 'rep stosd',
                 'lodsb', 'lodsw', 'lodsd', 'movsx', 'xlat', 'xlatb') and m.startswith(('rep', 'repe', 'repne', 'lod', 'xlat')):
            self.externals.add(m.replace(' ', '_'))
            out.append('    /* UNHANDLED %s */' % ins.mnemonic)
            return
        if m in ('shl', 'shr', 'sar'):
            fn = {'shl': {8: 'shl8', 16: 'shl16', 32: 'shl32'},
                  'shr': {8: 'shr8', 16: 'shr16', 32: 'shr32'},
                  'sar': {8: 'sar8', 16: 'sar16', 32: 'sar32'}}[m][bits(ops[0])]
            self.rmw(out, ops[0], fn, '%s, %s' % (self.rd(ops[0], bits(ops[0])),
                                                  self.rd(ops[1], bits(ops[1]))), bits(ops[0]))
            return
        if m in ('shld', 'shrd'):
            # width-dispatched (decompile_range.py emits shld16 for a word dest);
            # the dest may be memory, so take the target from wtar, not op.reg.
            fn = {'shld': {16: 'shld16', 32: 'shld32'},
                  'shrd': {32: 'shrd32'}}[m].get(bits(ops[0]))
            if fn is None:
                self.externals.add('%s%u' % (m, bits(ops[0])))
                out.append('    /* UNHANDLED %s */' % ins.mnemonic)
                return
            out.append('    %s = %s(%s, %s, %s);'
                       % (self.wtar(ops[0]), fn, self.rd(ops[0], bits(ops[0])),
                          self.rd(ops[1], bits(ops[0])), self.rd(ops[2], bits(ops[2]))))
            return
        if m in ('rcr', 'rcl', 'ror', 'rol'):
            # width-dispatched: rcl byte ptr [..], 1 must use rcl8 (runtime.h has
            # rcl8/rcl16/rcl32, rcr8/rcr16/rcr32, ror8/ror16/ror32, rol8/rol16/rol32).
            fn = {'rcr': {8: 'rcr8', 16: 'rcr16', 32: 'rcr32'},
                  'rcl': {8: 'rcl8', 16: 'rcl16', 32: 'rcl32'},
                  'ror': {8: 'ror8', 16: 'ror16', 32: 'ror32'},
                  'rol': {8: 'rol8', 16: 'rol16', 32: 'rol32'}}[m].get(bits(ops[0]))
            if fn is None:
                self.externals.add('%s%u' % (m, bits(ops[0])))
                out.append('    /* UNHANDLED %s */' % ins.mnemonic)
                return
            out.append('    %s = %s(%s, %s);'
                       % (self.wtar(ops[0]), fn, self.rd(ops[0], bits(ops[0])),
                          self.rd(ops[1], bits(ops[1]))))
            return
        if m == 'bsr':
            if bits(ops[0]) != 32:
                self.externals.add('bsr%u' % bits(ops[0]))
                out.append('    /* UNHANDLED %s */' % ins.mnemonic)
                return
            out.append('    bsr32(%s, %s);' % (self.rd(ops[1], 32), self.reg(ops[0].reg)))
            return
        if m == 'xchg':
            # an xchg operand may be memory: read AND write it through fm*, never
            # through op.reg (capstone's union makes op.reg read the segment, which
            # previously assigned the register value into l_es and left the memory
            # untouched - see WALL_320 +0x6075, VRVECLIN +0x6E20).
            sz = bits(ops[0])
            out.append('    { uint%d_t t = %s; %s = %s; %s = t; }'
                       % (sz, self.rd(ops[0], sz), self.wtar(ops[0]),
                          self.rd(ops[1], sz), self.wtar(ops[1])))
            return
        if m in ('clc', 'stc', 'cld', 'std'):
            out.append({'clc': '    l_cf = 0;', 'stc': '    l_cf = 1;',
                        'cld': '    l_df = 1;', 'std': '    l_df = -1;'}[m])
            return
        if m in COND:
            if off in self.patched_jmps:
                self.emit_patched_branch(off, ins, out, body, COND[m])
                return
            kind, nm = target(ops[0].imm)
            if emit_xfer(ops[0].imm, COND[m]):
                return
            if kind == 'goto':
                out.append('    if (%s) goto %s;' % (COND[m], nm))
            elif kind == 'call':
                out.append('    if (%s) { %s(); return; }' % (COND[m], nm))
            else:
                out.append('    /* branch to %X is outside the lifted set */' % ops[0].imm)
            return
        if m == 'jmp':
            if ops[0].type == IMM and off in self.patched_jmps:
                self.emit_patched_branch(off, ins, out, body, None)
                return
            if ops[0].type != IMM:
                # jmp edx (WALL_320 +0x11CD): the register holds a module offset
                # patched into the preceding mov. The arms stay labels in this
                # frame; a tail call dropped the pushed eax/edx and the next
                # instruction was the caller's.
                if ops[0].type == REG:
                    arms = [v for v in self.reg_jmps.get(off, ()) if v in body]
                    if arms and len(arms) == len(self.reg_jmps.get(off, ())):
                        out.append('    switch (%s) {' % self.reg(ops[0].reg))
                        for arm in arms:
                            out.append('    case 0x%X: goto %s;' % (arm, self.label(arm)))
                        out.append('    default: int3(); return;')
                        out.append('    }')
                    else:
                        out.append('    { FarFn fn = lookup_fn32(l_cs, (uint32_t)(%s));'
                                   % self.reg(ops[0].reg))
                        out.append('      if (fn) fn();')
                        out.append('      return; }')
                else:
                    out.append('    /* jmp through memory is emitted as an indirect site */')
                    out.append('    return;')
                return
            kind, nm = target(ops[0].imm)
            if emit_xfer(ops[0].imm, None):
                return
            if kind == 'goto':
                out.append('    goto %s;' % nm)
            elif kind == 'call':
                out.append('    %s(); return;' % nm)
            else:
                out.append('    /* branch to %X is outside the lifted set */' % ops[0].imm)
            return
        if m == 'call':
            out.append('    push32(0);')
            out.append('    %s();' % self.name(ops[0].imm))
            return
        if m == 'ret':
            if off in self.computed_rets:
                # push of a plot-chain entry, then ret: a computed goto, not a return.
                out.append('    switch (pop32()) {')
                for t in self.computed_rets[off]:
                    if t in body:
                        out.append('    case 0x%X: goto %s;' % (t, self.label(t)))
                    else:
                        self.cross.append((off, 'ret-goto', t))
                        out.append('    case 0x%X: %s(); return;' % (t, self.name(t)))
                out.append('    default: int3(); return;')
                out.append('    }')
                return
            out.append('    %s(%d);'
                       % ('ret_near32' if not pfx(ins, 0x66) else 'ret_near16',
                          ops[0].imm if n else 0))
            out.append('    return;')
            return
        if m == 'retf':
            out.append('    %s(%d);'
                       % ('ret_far32' if not pfx(ins, 0x66) else 'ret_far16',
                          ops[0].imm if n else 0))
            out.append('    return;')
            return
        self.externals.append((off, ins.mnemonic + ' ' + ins.op_str, 'unhandled'))
        out.append('    /* UNHANDLED */')
    def emit_cases(self, off, out, kind, idx, tg, body, pad):
        for i, t in enumerate(tg):
            if kind == 'call':
                out.append('%scase %d: push32(0); %s(); break;' % (pad, i, self.name(t)))
            elif t in body:
                out.append('%scase %d: goto %s;' % (pad, i, self.label(t)))
            else:
                self.cross.append((off, 'jmp-table', t))
                if (self.prefix == 'VRVECLIN' and getattr(self, 'cur_fn', None) == VRVECLIN_DRAIN
                        and t in VRVECLIN_DRAIN_HELPERS):
                    out.append('%scase %d: %s(); goto %s;'
                               % (pad, i, self.name(t), self.label(VRVECLIN_DRAIN)))
                else:
                    out.append('%scase %d: %s(); return;' % (pad, i, self.name(t)))
        if kind == 'call':
            out.append('%sdefault: push32(0); %s(); break;' % (pad, self.name(tg[0])))
        elif tg[0] in body:
            out.append('%sdefault: goto %s;' % (pad, self.label(tg[0])))
        elif (self.prefix == 'VRVECLIN' and getattr(self, 'cur_fn', None) == VRVECLIN_DRAIN
              and tg[0] in VRVECLIN_DRAIN_HELPERS):
            out.append('%sdefault: %s(); goto %s;'
                       % (pad, self.name(tg[0]), self.label(VRVECLIN_DRAIN)))
        else:
            out.append('%sdefault: %s(); return;' % (pad, self.name(tg[0])))

    def emit_indirect(self, off, ins, out, body):
        """ff /2 / ff /4 near indirect call/jmp whose displacement is patched at run time to
        select one of several tables. Every base the module can install is enumerated as a
        nested switch, which keeps the targets as labels in the same frame; the default arm
        falls back to resolving the slot against the lifted-entry table at run time."""
        kind, op = self.ind_sites[off]
        m = op.mem
        fa = self.fdisp.get(off)
        info = self.dyn_info.get(off, [])
        idx = self.reg(m.index) if m.index else (self.reg(m.base) if m.base else '0')
        fn = 'jmp_ind32' if kind == 'jmp' else 'call_ind32'
        txt = (ins.mnemonic + ' ' + ins.op_str).strip()
        if not info:
            out.append('    /* %05X  %s: computed target, resolved at run time. */' % (off, txt))
            out.append('    %s(%s, (uint32_t)(%s));' % (fn, self.seg(m), self.addr(m)))
            if kind == 'jmp':
                out.append('    return;')
            return
        out.append('    /* %05X  %s: the module patches the disp32 field at 0x%X to select one'
                   % (off, txt, fa))
        out.append('       of these tables, so the base is read back out of the image. The read')
        out.append('       goes through l_cs, the module code selector: the field is in the code')
        out.append('       block, and DS is live (the module retargets it). */')
        out.append('    switch (static_cast<uint32_t>(fm32(l_cs, 0x%X))) {' % fa)
        for base, tg in info:
            out.append('    case 0x%X:' % base)
            out.append('        switch (%s) {' % idx)
            self.emit_cases(off, out, kind, idx, tg, body, '        ')
            out.append('        }')
            if kind == 'call':
                out.append('        break;')
        out.append('    default:')
        out.append('        %s(%s, (uint32_t)(%s));' % (fn, self.seg(m), self.addr(m)))
        out.append('        %s' % ('break;' if kind == 'call' else 'return;'))
        out.append('    }')

    def emit_table(self, off, ins, out, body):
        tbl_off, tg, kind = self.tables[off]
        m = ins.operands[0].mem
        idx = self.reg(m.index) if m.index else (self.reg(m.base) if m.base else '0')
        out.append('    /* %05X  %s  table at module+0x%X (%d entries), index = %s */'
                   % (off, (ins.mnemonic + ' ' + ins.op_str).strip(), tbl_off, len(tg), idx))
        out.append('    switch (%s) {' % idx)
        self.emit_cases(off, out, kind, idx, tg, body, '    ')
        out.append('    }')

    def emit_function(self, start, body):
        labels = set()
        for o in body:
            for t in self.succ.get(o, []):
                if t in body and t != start:
                    labels.add(t)
        # The entry block has to come first: a body may also own trap stubs that sit at a
        # lower address than the entry, and emitting them in address order would let them
        # fall straight into the entry.
        order = [start] + [o for o in sorted(body) if o != start]
        pos = {o: i for i, o in enumerate(order)}
        # Where the emission order breaks a fall-through, close the gap with an explicit goto.
        gotos = {}
        for i, o in enumerate(order):
            if self.stop.get(o) or o in self.tables or o in self.dyn:
                continue
            fall = o + self.ins[o].size
            if fall in body and fall != (order[i + 1] if i + 1 < len(order) else None):
                gotos[o] = fall
                labels.add(fall)
        labels.add(start)
        if self.prefix == 'VRVECLIN' and start == VRVECLIN_WALK:
            labels.add(VRVECLIN_WALK_LOOP)
            labels.add(VRVECLIN_WALK_ADD)
        self.cur_fn = start
        out = ['#include "runtime.h"',
               '#include "%s.h"' % self.prefix.lower(),
               '',
               '/* %s +0x%X. Lifted from the 32-bit flat image: the module runs with CS ='
               % (self.prefix, start),
               '   DS = its own block selector, so every operand is module-relative. SP is',
               '   the caller\'s 16-bit stack pointer and the far-call args are at [bp+0xA]',
               '   upward (66 enter 0,0 pushes a 2-byte BP; a near call instead leaves the',
               '   first arg at [bp+6], because only the 4-byte return address sits above BP). */',
               'void %s(void)' % self.name(start),
               '{']
        for i, o in enumerate(order):
            if o in labels:
                out.append('%s:' % self.label(o))
                if i == len(order) - 1:
                    out.append('    ;')
            ins = self.ins[o]
            self.cur = o
            if o in self.dyn:
                self.emit_indirect(o, ins, out, body)
            elif o in self.tables:
                self.emit_table(o, ins, out, body)
            else:
                self.emit_ops(o, ins, out, body)
            if o in gotos:
                out.append('    goto %s;' % self.label(gotos[o]))
            elif (not self.stop.get(o) and o not in self.tables and o not in self.dyn
                  and o + ins.size not in body):
                # The x86 falls through the end of this function. Landing on another
                # lifted entry is a tail call (same frame, no new return address);
                # landing mid-body means the partition split a fall-through and that
                # target has to be seeded as an entry.
                fall = o + ins.size
                if fall in self.entries:
                    if (self.prefix == 'VRVECLIN' and start == VRVECLIN_WALK
                            and fall in VRVECLIN_WALK_HELPERS):
                        out.append('    %s();' % self.name(fall))
                        out.append('    goto %s;' % self.label(VRVECLIN_WALK_ADD))
                    elif (self.prefix == 'VRVECLIN' and start == VRVECLIN_DRAIN
                          and fall in VRVECLIN_DRAIN_HELPERS):
                        out.append('    %s();' % self.name(fall))
                        out.append('    goto %s;' % self.label(VRVECLIN_DRAIN))
                    else:
                        out.append('    %s(); return;' % self.name(fall))
                elif fall in self.ins:
                    out.append('    /* falls through into %s: seed it as an entry */'
                               % self.label(fall))
                    out.append('    int3_trap(0x%X);' % o)
                    out.append('    return;')
        out.append('}')
        return '\n'.join(out)

    def run(self, write, manifest, extra_seeds=()):
        self.seeds = list(self.header_entries()) + list(extra_seeds)
        self.discover(self.seeds)
        self.refine()
        self.seed_reg_jmps()
        self.refine()
        self.seed_patched_jmps()
        self.refine()
        self.seed_computed_rets()
        self.promote_cross_entries()
        n = len(self.ins)
        funcs = self.functions()
        if not self.ins:
            print('no reachable code from the header entries; seed the entry offsets '
                  '(see lifted/far32_targets.cpp)')
            return
        for e, offs in funcs.items():
            b = set(offs)
            for o in offs:
                if o in self.dyn or self.mn(self.ins[o]) == 'call':
                    continue
                for t in self.succ.get(o, []):
                    if self.plausible(t) and t not in b:
                        self.cross.append((o, self.ins[o].mnemonic, t))
        last = max(self.ins)
        print('insns %d  funcs %d  tables %d  dyn %d  selfmod %d  externals %d  range 0x%X..0x%X'
              % (n, len(funcs), len(self.tables), len(self.dyn), len(self.selfmod),
                 len(self.externals), min(self.ins), last + self.ins[last].size))
        if self.selfmod:
            print('  selfmod fields (lift reads them with fm8/fm16/fm32(l_cs, off)): '
                  + ' '.join('0x%X' % fa for fa in sorted(self.selfmod)))
        for e, offs in sorted(funcs.items()):
            print('  fn %05X..%05X %4d insns  %s' % (offs[0], offs[-1], len(offs), self.name(e)))
        if self.dyn:
            print('dynamic indirect sites:')
            for o in sorted(self.dyn):
                ins = self.ins[o]
                print('  %05X  %-34s bases: %s'
                      % (o, (ins.mnemonic + ' ' + ins.op_str).strip(),
                         ' '.join('%X(%d)' % (b, len(t)) for b, t in self.dyn_info.get(o, []))))
        if self.unowned:
            print('orphan starts: %s' % ' '.join('%X' % o for o in self.unowned))
        if self.cross:
            print('cross-function branches:')
            for o, mm, t in self.cross:
                print('  %05X %-14s -> %X' % (o, mm, t))
        if self.externals:
            print('externals:')
            for o, t, r in self.externals:
                print('  %05X  %-34s %s' % (o, t, r))
        if manifest:
            with open(manifest, 'w', newline='\n') as f:
                for e in sorted(funcs):
                    f.write('%s %X\n' % (self.name(e), e))
            print('manifest: %s' % manifest)
        if write:
            for e, offs in sorted(funcs.items()):
                with open(os.path.join(LIFT_DIR, '%s.cpp' % self.name(e)), 'w', newline='\n') as f:
                    f.write(self.emit_function(e, offs) + '\n')
            hdr = ['#pragma once',
                   '#include "runtime.h"',
                   '',
                   '/* Entry points of the %s.32 flat 32-bit module (generated by'
                   % self.prefix,
                   '   develop/analysis/lift32.py). Each is a plain near function: the far-call',
                   '   frame is pushed by call_far32_mem and released by ret_far32 inside',
                   '   the body, so the args are at [bp+0xA] upward. */']
            for e in sorted(funcs):
                hdr.append('void %s(void);' % self.name(e))
            with open(os.path.join(LIFT_DIR, '%s.h' % self.prefix.lower()), 'w',
                      newline='\n') as f:
                f.write('\n'.join(hdr) + '\n')
            print('wrote %d files + %s.h' % (len(funcs), self.prefix.lower()))

    def prev_decoded(self, off):
        prev = [o for o in self.ins if o < off]
        return max(prev) if prev else None

    def reg_family(self, reg):
        groups = (
            (X86_REG_EAX, X86_REG_AX, X86_REG_AL, X86_REG_AH),
            (X86_REG_ECX, X86_REG_CX, X86_REG_CL, X86_REG_CH),
            (X86_REG_EDX, X86_REG_DX, X86_REG_DL, X86_REG_DH),
            (X86_REG_EBX, X86_REG_BX, X86_REG_BL, X86_REG_BH),
            (X86_REG_ESI, X86_REG_SI),
            (X86_REG_EDI, X86_REG_DI),
            (X86_REG_EBP, X86_REG_BP),
            (X86_REG_ESP, X86_REG_SP),
        )
        for group in groups:
            if reg in group:
                return set(group)
        return {reg}

    def pred_map(self):
        preds = {o: [] for o in self.ins}
        for o, ins in self.ins.items():
            m = self.mn(ins)
            fall = o + ins.size
            stop = self.stop.get(o)
            targets = []
            if m == 'jmp' and ins.operands and ins.operands[0].type == IMM:
                targets.extend(self.succ.get(o, []))
            elif m in COND:
                targets.extend(self.succ.get(o, []))
                if fall in preds:
                    targets.append(fall)
            elif stop not in ('ret', 'retf', 'int3', 'jmp-i', 'jcc-i', 'escape'):
                if fall in preds:
                    targets.append(fall)
            for t in targets:
                if t in preds and o not in preds[t]:
                    preds[t].append(o)
        return preds

    def reaching_imms(self, store_off, reg, width, preds):
        """Immediates a register can still hold at a patch store.
        WALL_320 +0x65AB writes ecx after mov ecx,0x2CE or mov ecx,2."""
        fam = self.reg_family(reg)
        mask = (1 << (8 * width)) - 1
        vals = set()
        stack = [(p, 0) for p in preds.get(store_off, [])]
        seen = set()
        while stack:
            cur, depth = stack.pop()
            if cur in seen or depth > 48:
                continue
            seen.add(cur)
            ins = self.ins[cur]
            m = self.mn(ins)
            ops = ins.operands
            wrote = (ops and ops[0].type == REG and ops[0].reg in fam
                     and m not in ('cmp', 'test', 'push'))
            if wrote:
                if m == 'mov' and len(ops) > 1 and ops[1].type == IMM:
                    vals.add(ops[1].imm & mask)
                continue
            for p in preds.get(cur, []):
                stack.append((p, depth + 1))
        return vals

    def emit_patched_branch(self, off, ins, out, body, cond):
        """A jmp/jcc whose displacement the module rewrites. Read the live field."""
        width = self.fimm_size[off]
        fa = self.fimm[off]
        expr = ('(uint8_t)fm8(l_cs, 0x%X)' % fa if width == 1
                else 'fm32(l_cs, 0x%X)' % fa)
        pad = '        ' if cond else '    '
        if cond:
            out.append('    if (%s) {' % cond)
        out.append('%sswitch (%s) {' % (pad, expr))
        image = ins.operands[0].imm
        for raw, t in self.patched_jmps[off]:
            if t in body:
                out.append('%scase 0x%X: goto %s;' % (pad, raw, self.label(t)))
            else:
                self.cross.append((off, self.mn(ins), t))
                out.append('%scase 0x%X: %s(); return;' % (pad, raw, self.name(t)))
        if image in body:
            out.append('%sdefault: int3(); goto %s;' % (pad, self.label(image)))
        else:
            out.append('%sdefault: int3(); return;' % pad)
        out.append('%s}' % pad)
        if cond:
            out.append('    }')

    def code_patch(self, fa, width):
        """WALL_320 DS addresses the G area, so a DS store there is not a code patch.
        The other modules alias DS to the code block."""
        for k in range(width):
            for seg in self.patch_seg.get(fa + k, ()):
                if self.prefix == 'WALL_320' and seg == X86_REG_DS:
                    continue
                return True
        return False

    def table_patch_vals(self, store_off, reg, jump_off, jump_ins, width, preds):
        """VRFLR320 writes a rel32 loaded from a 4-entry sign table
        (mov edi, [edi*4+table]; mov [slot], edi)."""
        if width != 4:
            return set()
        for p in preds.get(store_off, []):
            ins = self.ins.get(p)
            if ins is None or self.mn(ins) != 'mov' or len(ins.operands) < 2:
                continue
            if ins.operands[0].type != REG or ins.operands[0].reg != reg:
                continue
            if ins.operands[1].type != MEM:
                continue
            mem = ins.operands[1].mem
            if mem.base or mem.scale != 4 or not mem.index or not mem.disp:
                continue
            vals = set()
            for i in range(16):
                v = self.rd32(mem.disp + i * 4)
                if not self.plausible(self.rel_target(jump_off, jump_ins, v, 4)):
                    break
                vals.add(v)
            return vals
        return set()

    def plot_table(self, base):
        """Plot-chain tables hold 16 module offsets and then repeat."""
        out = []
        seen = set()
        for i in range(32):
            v = self.rd32(base + i * 4)
            if not self.plausible(v) or v in seen:
                break
            seen.add(v)
            out.append(v)
        return out

    def consumed_table_push(self, ret_off):
        """The push a near ret pops. WALL_320 plot chains push cs:[idx*4+table]."""
        if self.prefix != 'WALL_320':
            return None
        preds = self.pred_map()
        stack = [(p, 1) for p in preds.get(ret_off, [])]
        seen = set()
        found = None
        while stack:
            off, depth = stack.pop()
            key = (off, depth)
            if key in seen or depth < 1 or depth > 24:
                continue
            seen.add(key)
            ins = self.ins[off]
            m = self.mn(ins)
            if m == 'call':
                continue
            if m == 'push':
                depth -= 1
                if depth == 0:
                    if (ins.operands and ins.operands[0].type == MEM
                            and ins.operands[0].mem.scale == 4
                            and ins.operands[0].mem.segment == X86_REG_CS):
                        found = off
                    continue
            elif m == 'pop':
                depth += 1
            elif m in ('ret', 'retn', 'retf'):
                continue
            for p in preds.get(off, []):
                stack.append((p, depth))
        return found

    def seed_computed_rets(self):
        """A near ret that pops a table address is the plot-chain dispatch
        (WALL_320 +0x1B19). The chain is otherwise unreachable."""
        for _ in range(8):
            self.find_selfmod()
            preds = self.pred_map()
            self.computed_rets = {}
            new = []
            for off, ins in self.ins.items():
                if self.mn(ins) not in ('ret', 'retn'):
                    continue
                if ins.operands and ins.operands[0].type == IMM:
                    continue
                push = self.consumed_table_push(off)
                if push is None:
                    continue
                pins = self.ins[push]
                mem = pins.operands[0].mem
                bases = []
                fa = self.fdisp.get(push)
                if fa in self.selfmod:
                    bases.extend(sorted(self.patch_vals.get(fa, ())))
                    for store_off, reg in self.patch_regs.get(fa, ()):
                        bases.extend(sorted(self.reaching_imms(store_off, reg, 4, preds)))
                if mem.disp and mem.disp not in bases:
                    bases.append(mem.disp)
                targets = []
                for base in bases:
                    if not self.plausible(base):
                        continue
                    for t in self.plot_table(base):
                        if t not in targets:
                            targets.append(t)
                        if t not in self.ins:
                            new.append(t)
                if len(targets) < 2:
                    continue
                self.computed_rets[off] = targets
                self.succ[off] = list(targets)
            if not new:
                if self.computed_rets:
                    print('  computed rets: ' + ' '.join(
                        '%X' % o for o in sorted(self.computed_rets)))
                return
            self.discover(new)
        raise SystemExit('computed ret discovery did not settle')

    def seed_patched_jmps(self):
        """Follow every displacement a self-patched relative branch can hold.
        The image byte is only the assembled placeholder, so the other arm is
        otherwise never decoded (WALL_320 +0x1A75, +0x69E5)."""
        for _ in range(8):
            self.find_selfmod()
            preds = self.pred_map()
            self.patched_jmps = {}
            new = []
            for off, ins in self.ins.items():
                m = self.mn(ins)
                if m != 'jmp' and m != 'call' and m not in COND:
                    continue
                if not ins.operands or ins.operands[0].type != IMM:
                    continue
                fa = self.fimm.get(off)
                if fa not in self.selfmod:
                    continue
                width = self.fimm_size.get(off)
                if width not in (1, 4) or not self.code_patch(fa, width):
                    continue
                mask = (1 << (8 * width)) - 1
                raws = {int.from_bytes(ins.bytes[-width:], 'little')}
                src = self.patch_vals if width == 4 else self.patch_small
                for v in src.get(fa, ()):
                    raws.add(v & mask)
                for store_off, reg in self.patch_regs.get(fa, ()):
                    raws |= self.reaching_imms(store_off, reg, width, preds)
                    raws |= self.table_patch_vals(store_off, reg, off, ins, width, preds)
                arms = []
                for raw in sorted(raws):
                    t = self.rel_target(off, ins, raw, width)
                    if not self.plausible(t):
                        continue
                    arms.append((raw, t))
                    if t not in self.ins:
                        new.append(t)
                    if m == 'jmp':
                        self.jmp_t.add(t)
                    elif m in COND:
                        self.jcc_t.add(t)
                if not arms:
                    continue
                self.patched_jmps[off] = arms
                succ = list(self.succ.get(off, []))
                for raw, t in arms:
                    if t not in succ:
                        succ.append(t)
                self.succ[off] = succ
            if not new:
                if self.patched_jmps:
                    print('  patched jumps: ' + ' '.join(
                        '%X' % o for o in sorted(self.patched_jmps)))
                return
            self.discover(new)
        raise SystemExit('patched jump discovery did not settle')

    def seed_reg_jmps(self):
        """A `jmp reg` lands on the offsets stored into the preceding immediate.
        Those arms stay in this frame: promoting them to entries splits the
        fall-through (WALL_320 +0x1147) and the tail call drops the live stack."""
        self.find_selfmod()
        new = []
        for off, ins in self.ins.items():
            if self.mn(ins) != 'jmp' or not ins.operands or ins.operands[0].type != REG:
                continue
            reg = ins.operands[0].reg
            prev = off
            arms = []
            for _ in range(8):
                prev = self.prev_decoded(prev)
                if prev is None:
                    break
                pins = self.ins[prev]
                if (self.mn(pins) == 'mov' and pins.operands
                        and pins.operands[0].type == REG and pins.operands[0].reg == reg):
                    fa = self.fimm.get(prev)
                    for v in sorted(self.patch_vals.get(fa, ())):
                        if self.plausible(v):
                            arms.append(v)
                            new.append(v)
                    break
            if arms:
                self.reg_jmps[off] = arms
                self.succ[off] = list(arms)
        if new:
            self.discover(new)

    def promote_cross_entries(self):
        """A jump into another function's interior cannot stay a label in the source
        function. Make that interior offset an entry so the branch becomes a tail call
        (VRVECLIN +0x79D7 walk loop-back, +0x7916 drain loop)."""
        for _ in range(32):
            funcs = self.functions()
            added = False
            for e, offs in funcs.items():
                body = set(offs)
                for o in offs:
                    for t in self.succ.get(o, []):
                        if t in self.ins and t not in body and t not in self.entries:
                            # +0x79D7 stays a label in VRVECLIN_79DB. Promoting it
                            # makes every walk step a host tail call.
                            if self.prefix == 'VRVECLIN' and t == VRVECLIN_WALK_LOOP:
                                continue
                            self.mid_entries.add(t)
                            added = True
            if not added:
                return
        raise SystemExit('cross-function entry promotion did not settle')

    def header_entries(self):
        for i in range(4):
            v = self.rd32(i * 4)
            if v and self.plausible(v):    # a zero header dword is an unused slot, not code
                yield v


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('path')
    ap.add_argument('--write', action='store_true')
    ap.add_argument('--manifest', default=None)
    ap.add_argument('--code-lo', default=None)
    ap.add_argument('--code-hi', default=None)
    ap.add_argument('--seed', action='append', default=[],
                    help='extra entry-point offset (hex), e.g. a dispatch-table slot')
    a = ap.parse_args()
    data = open(a.path, 'rb').read()
    stem = os.path.splitext(os.path.basename(a.path))[0]
    prefix = ''.join(c if c.isalnum() else '_' for c in stem.upper())
    lo = int(a.code_lo, 16) if a.code_lo else 0
    hi = int(a.code_hi, 16) if a.code_hi else len(data)
    lf = Lifter(data, lo, hi, prefix)
    lf.run(a.write, a.manifest, [int(s, 16) for s in a.seed])


if __name__ == '__main__':
    main()
