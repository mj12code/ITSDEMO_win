"""Load ITSDEMO.EXE the way DOS would and run its PKLITE stub.

The stub is 16-bit real mode. It expands the compressed image, applies
relocations, and RETF's to the original entry point. This stops there.
"""

import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
EXE = ROOT / "ITSDEMO.EXE"
OUT = ROOT / "tmp"

AX, CX, DX, BX, SP, BP, SI, DI = range(8)
ES, CS, SS, DS = range(4)


class Stop(Exception):
    pass


class Emu:
    def __init__(self, mem):
        self.m = mem
        self.r = [0] * 8
        self.s = [0] * 4
        self.ip = 0
        self.cf = 0
        self.zf = 0
        self.sf = 0
        self.of = 0
        self.df = 0
        self.override = None
        self.rep = 0
        self.steps = 0

    def lin(self, seg, off):
        return ((seg & 0xFFFF) * 16 + (off & 0xFFFF)) & 0xFFFFF

    def rb(self, addr):
        return self.m[addr]

    def rw(self, addr):
        return self.m[addr] | (self.m[(addr + 1) & 0xFFFFF] << 8)

    def wb(self, addr, val):
        self.m[addr] = val & 0xFF

    def ww(self, addr, val):
        self.m[addr] = val & 0xFF
        self.m[(addr + 1) & 0xFFFFF] = (val >> 8) & 0xFF

    def fetch(self):
        addr = self.lin(self.s[CS], self.ip)
        self.ip = (self.ip + 1) & 0xFFFF
        return self.m[addr]

    def fetch16(self):
        lo = self.fetch()
        hi = self.fetch()
        return lo | (hi << 8)

    def get8(self, reg):
        v = self.r[reg & 3]
        return (v >> 8) & 0xFF if reg & 4 else v & 0xFF

    def set8(self, reg, val):
        i = reg & 3
        val &= 0xFF
        if reg & 4:
            self.r[i] = (self.r[i] & 0x00FF) | (val << 8)
        else:
            self.r[i] = (self.r[i] & 0xFF00) | val

    def push(self, val):
        self.r[SP] = (self.r[SP] - 2) & 0xFFFF
        self.ww(self.lin(self.s[SS], self.r[SP]), val & 0xFFFF)

    def pop(self):
        val = self.rw(self.lin(self.s[SS], self.r[SP]))
        self.r[SP] = (self.r[SP] + 2) & 0xFFFF
        return val

    def seg_of(self, default):
        if self.override is None:
            return default
        return self.override

    def ea(self, modrm):
        """Return (kind, value). kind 'reg8'/'reg16' or 'mem' with offset."""
        mod = modrm >> 6
        rm = modrm & 7
        if mod == 3:
            return ("reg", rm)
        if mod == 0 and rm == 6:
            disp = self.fetch16()
            base_regs = ()
            default_seg = DS
        else:
            disp = 0
            if mod == 1:
                disp = self.fetch()
                if disp & 0x80:
                    disp -= 0x100
            elif mod == 2:
                disp = self.fetch16()
                if disp & 0x8000:
                    disp -= 0x10000
            pairs = {
                0: (BX, SI, DS),
                1: (BX, DI, DS),
                2: (BP, SI, SS),
                3: (BP, DI, SS),
                4: (SI, None, DS),
                5: (DI, None, DS),
                6: (BP, None, SS),
                7: (BX, None, DS),
            }
            a, b, default_seg = pairs[rm]
            base_regs = (a,) if b is None else (a, b)
        off = disp
        for reg in base_regs:
            off += self.r[reg]
        off &= 0xFFFF
        seg = self.seg_of(default_seg)
        return ("mem", self.lin(self.s[seg], off), off)

    def read_rm16(self, loc):
        kind = loc[0]
        if kind == "reg":
            return self.r[loc[1]]
        return self.rw(loc[1])

    def write_rm16(self, loc, val):
        val &= 0xFFFF
        if loc[0] == "reg":
            self.r[loc[1]] = val
        else:
            self.ww(loc[1], val)

    def read_rm8(self, loc):
        if loc[0] == "reg":
            return self.get8(loc[1])
        return self.rb(loc[1])

    def write_rm8(self, loc, val):
        val &= 0xFF
        if loc[0] == "reg":
            self.set8(loc[1], val)
        else:
            self.wb(loc[1], val)

    def logic_flags16(self, result):
        result &= 0xFFFF
        self.cf = 0
        self.of = 0
        self.zf = int(result == 0)
        self.sf = (result >> 15) & 1

    def logic_flags8(self, result):
        result &= 0xFF
        self.cf = 0
        self.of = 0
        self.zf = int(result == 0)
        self.sf = (result >> 7) & 1

    def result_flags16(self, result, cf, of):
        result &= 0xFFFF
        self.cf = cf
        self.of = of
        self.zf = int(result == 0)
        self.sf = (result >> 15) & 1

    def result_flags8(self, result, cf, of):
        result &= 0xFF
        self.cf = cf
        self.of = of
        self.zf = int(result == 0)
        self.sf = (result >> 7) & 1

    def step(self):
        self.override = None
        self.rep = 0
        while True:
            op = self.fetch()
            if op == 0x26:
                self.override = ES
                continue
            if op == 0x2E:
                self.override = CS
                continue
            if op == 0x36:
                self.override = SS
                continue
            if op == 0x3E:
                self.override = DS
                continue
            if op == 0xF2:
                self.rep = 2
                continue
            if op == 0xF3:
                self.rep = 1
                continue
            if op in (0x66, 0x67):
                raise Stop(f"operand/address size prefix {op:#x} at {self.s[CS]:04X}:{self.ip-1:04X}")
            break
        self.steps += 1
        h = getattr(self, f"op_{op:02X}", None)
        if h is None:
            ip = (self.ip - 1) & 0xFFFF
            raise Stop(f"unknown opcode {op:#04x} at {self.s[CS]:04X}:{ip:04X} after {self.steps} steps")
        h()

    # --- opcodes ---

    def op_90(self):
        pass

    def op_F8(self):
        self.cf = 0

    def op_F9(self):
        self.cf = 1

    def op_FA(self):
        pass

    def op_FB(self):
        pass

    def op_FC(self):
        self.df = 0

    def op_FD(self):
        self.df = 1

    def op_40(self):
        self._inc16(AX)

    def op_41(self):
        self._inc16(CX)

    def op_42(self):
        self._inc16(DX)

    def op_43(self):
        self._inc16(BX)

    def op_47(self):
        self._inc16(DI)

    def op_48(self):
        self._dec16(AX)

    def op_49(self):
        self._dec16(CX)

    def op_4A(self):
        self._dec16(DX)

    def op_4B(self):
        self._dec16(BX)

    def op_4E(self):
        self._dec16(SI)

    def op_4F(self):
        self._dec16(DI)

    def _inc16(self, reg):
        v = self.r[reg]
        r = (v + 1) & 0xFFFF
        self.of = int(v == 0x7FFF)
        self.zf = int(r == 0)
        self.sf = (r >> 15) & 1
        self.r[reg] = r

    def _dec16(self, reg):
        v = self.r[reg]
        r = (v - 1) & 0xFFFF
        self.of = int(v == 0x8000)
        self.zf = int(r == 0)
        self.sf = (r >> 15) & 1
        self.r[reg] = r

    def op_50(self):
        self.push(self.r[AX])

    def op_51(self):
        self.push(self.r[CX])

    def op_52(self):
        self.push(self.r[DX])

    def op_53(self):
        self.push(self.r[BX])

    def op_55(self):
        self.push(self.r[BP])

    def op_56(self):
        self.push(self.r[SI])

    def op_57(self):
        self.push(self.r[DI])

    def op_06(self):
        self.push(self.s[ES])

    def op_0E(self):
        self.push(self.s[CS])

    def op_16(self):
        self.push(self.s[SS])

    def op_1E(self):
        self.push(self.s[DS])

    def op_58(self):
        self.r[AX] = self.pop()

    def op_59(self):
        self.r[CX] = self.pop()

    def op_5A(self):
        self.r[DX] = self.pop()

    def op_5B(self):
        self.r[BX] = self.pop()

    def op_5D(self):
        self.r[BP] = self.pop()

    def op_5E(self):
        self.r[SI] = self.pop()

    def op_5F(self):
        self.r[DI] = self.pop()

    def op_07(self):
        self.s[ES] = self.pop()

    def op_1F(self):
        self.s[DS] = self.pop()

    def op_17(self):
        self.s[SS] = self.pop()

    def _mov_r16_imm(self, reg):
        self.r[reg] = self.fetch16()

    def op_B0(self):
        self.set8(0, self.fetch())

    def op_B1(self):
        self.set8(1, self.fetch())

    def op_B2(self):
        self.set8(2, self.fetch())

    def op_B3(self):
        self.set8(3, self.fetch())

    def op_B4(self):
        self.set8(4, self.fetch())

    def op_B5(self):
        self.set8(5, self.fetch())

    def op_B6(self):
        self.set8(6, self.fetch())

    def op_B7(self):
        self.set8(7, self.fetch())

    def op_B8(self):
        self._mov_r16_imm(AX)

    def op_B9(self):
        self._mov_r16_imm(CX)

    def op_BA(self):
        self._mov_r16_imm(DX)

    def op_BB(self):
        self._mov_r16_imm(BX)

    def op_BC(self):
        self._mov_r16_imm(SP)

    def op_BD(self):
        self._mov_r16_imm(BP)

    def op_BE(self):
        self._mov_r16_imm(SI)

    def op_BF(self):
        self._mov_r16_imm(DI)

    def op_88(self):
        modrm = self.fetch()
        loc = self.ea(modrm)
        self.write_rm8(loc, self.get8((modrm >> 3) & 7))

    def op_89(self):
        modrm = self.fetch()
        loc = self.ea(modrm)
        self.write_rm16(loc, self.r[(modrm >> 3) & 7])

    def op_8A(self):
        modrm = self.fetch()
        loc = self.ea(modrm)
        self.set8((modrm >> 3) & 7, self.read_rm8(loc))

    def op_8B(self):
        modrm = self.fetch()
        loc = self.ea(modrm)
        self.r[(modrm >> 3) & 7] = self.read_rm16(loc)

    def op_8C(self):
        modrm = self.fetch()
        loc = self.ea(modrm)
        self.write_rm16(loc, self.s[(modrm >> 3) & 3])

    def op_8E(self):
        modrm = self.fetch()
        loc = self.ea(modrm)
        self.s[(modrm >> 3) & 3] = self.read_rm16(loc)

    def op_8D(self):
        modrm = self.fetch()
        loc = self.ea(modrm)
        if loc[0] != "mem":
            raise Stop("LEA on register")
        self.r[(modrm >> 3) & 7] = loc[2]

    def op_86(self):
        modrm = self.fetch()
        reg = (modrm >> 3) & 7
        loc = self.ea(modrm)
        a = self.get8(reg)
        b = self.read_rm8(loc)
        self.set8(reg, b)
        self.write_rm8(loc, a)

    def op_87(self):
        modrm = self.fetch()
        reg = (modrm >> 3) & 7
        loc = self.ea(modrm)
        a = self.r[reg]
        b = self.read_rm16(loc)
        self.r[reg] = b
        self.write_rm16(loc, a)

    def op_91(self):
        self.r[AX], self.r[CX] = self.r[CX], self.r[AX]

    def op_95(self):
        self.r[AX], self.r[BP] = self.r[BP], self.r[AX]

    def op_97(self):
        self.r[AX], self.r[DI] = self.r[DI], self.r[AX]

    def op_93(self):
        self.r[AX], self.r[BX] = self.r[BX], self.r[AX]

    def _alu16(self, opi, a, b):
        if opi == 0:  # add
            r = a + b
            cf = int(r > 0xFFFF)
            of = int(((a ^ r) & (b ^ r) & 0x8000) != 0)
            return r & 0xFFFF, cf, of
        if opi == 1:  # or
            return (a | b) & 0xFFFF, 0, 0
        if opi == 2:  # adc
            r = a + b + self.cf
            cf = int(r > 0xFFFF)
            of = int(((~(a ^ b) & (a ^ r)) & 0x8000) != 0)
            return r & 0xFFFF, cf, of
        if opi == 3:  # sbb
            r = a - b - self.cf
            cf = int(r < 0)
            r &= 0xFFFF
            of = int(((a ^ b) & (a ^ r) & 0x8000) != 0)
            return r, cf, of
        if opi == 4:  # and
            return (a & b) & 0xFFFF, 0, 0
        if opi == 5:  # sub
            r = a - b
            cf = int(r < 0)
            r &= 0xFFFF
            of = int(((a ^ b) & (a ^ r) & 0x8000) != 0)
            return r, cf, of
        if opi == 6:  # xor
            return (a ^ b) & 0xFFFF, 0, 0
        if opi == 7:  # cmp
            r = a - b
            cf = int(r < 0)
            r &= 0xFFFF
            of = int(((a ^ b) & (a ^ r) & 0x8000) != 0)
            return r, cf, of
        raise Stop(f"alu {opi}")

    def _alu8(self, opi, a, b):
        if opi == 0:
            r = a + b
            return r & 0xFF, int(r > 0xFF), int(((a ^ r) & (b ^ r) & 0x80) != 0)
        if opi == 2:
            r = a + b + self.cf
            return r & 0xFF, int(r > 0xFF), 0
        if opi == 4:
            return (a & b) & 0xFF, 0, 0
        if opi == 5:
            r = a - b
            rr = r & 0xFF
            return rr, int(r < 0), int(((a ^ b) & (a ^ rr) & 0x80) != 0)
        if opi == 6:
            return (a ^ b) & 0xFF, 0, 0
        if opi == 7:
            r = a - b
            rr = r & 0xFF
            return rr, int(r < 0), int(((a ^ b) & (a ^ rr) & 0x80) != 0)
        raise Stop(f"alu8 {opi}")

    def _grp_rm16(self, opi, store):
        modrm = self.fetch()
        loc = self.ea(modrm)
        a = self.read_rm16(loc)
        b = self.r[(modrm >> 3) & 7]
        # caller passes the reg/rm orientation via store flag and swapped inputs
        r, cf, of = self._alu16(opi, a, b)
        self.result_flags16(r, cf, of)
        if store:
            self.write_rm16(loc, r)

    def op_01(self):
        modrm = self.fetch()
        loc = self.ea(modrm)
        a = self.read_rm16(loc)
        b = self.r[(modrm >> 3) & 7]
        r, cf, of = self._alu16(0, a, b)
        self.result_flags16(r, cf, of)
        self.write_rm16(loc, r)

    def op_03(self):
        modrm = self.fetch()
        reg = (modrm >> 3) & 7
        loc = self.ea(modrm)
        r, cf, of = self._alu16(0, self.r[reg], self.read_rm16(loc))
        self.result_flags16(r, cf, of)
        self.r[reg] = r

    def op_05(self):
        r, cf, of = self._alu16(0, self.r[AX], self.fetch16())
        self.result_flags16(r, cf, of)
        self.r[AX] = r

    def op_09(self):
        modrm = self.fetch()
        loc = self.ea(modrm)
        r = self.read_rm16(loc) | self.r[(modrm >> 3) & 7]
        self.logic_flags16(r)
        self.write_rm16(loc, r)

    def op_0B(self):
        modrm = self.fetch()
        reg = (modrm >> 3) & 7
        loc = self.ea(modrm)
        r = self.r[reg] | self.read_rm16(loc)
        self.logic_flags16(r)
        self.r[reg] = r

    def op_21(self):
        modrm = self.fetch()
        loc = self.ea(modrm)
        r = self.read_rm16(loc) & self.r[(modrm >> 3) & 7]
        self.logic_flags16(r)
        self.write_rm16(loc, r)

    def op_23(self):
        modrm = self.fetch()
        reg = (modrm >> 3) & 7
        loc = self.ea(modrm)
        r = self.r[reg] & self.read_rm16(loc)
        self.logic_flags16(r)
        self.r[reg] = r

    def op_29(self):
        modrm = self.fetch()
        loc = self.ea(modrm)
        a = self.read_rm16(loc)
        b = self.r[(modrm >> 3) & 7]
        r, cf, of = self._alu16(5, a, b)
        self.result_flags16(r, cf, of)
        self.write_rm16(loc, r)

    def op_2B(self):
        modrm = self.fetch()
        reg = (modrm >> 3) & 7
        loc = self.ea(modrm)
        r, cf, of = self._alu16(5, self.r[reg], self.read_rm16(loc))
        self.result_flags16(r, cf, of)
        self.r[reg] = r

    def op_2D(self):
        r, cf, of = self._alu16(5, self.r[AX], self.fetch16())
        self.result_flags16(r, cf, of)
        self.r[AX] = r

    def op_31(self):
        modrm = self.fetch()
        loc = self.ea(modrm)
        r = self.read_rm16(loc) ^ self.r[(modrm >> 3) & 7]
        self.logic_flags16(r)
        self.write_rm16(loc, r)

    def op_33(self):
        modrm = self.fetch()
        reg = (modrm >> 3) & 7
        loc = self.ea(modrm)
        r = self.r[reg] ^ self.read_rm16(loc)
        self.logic_flags16(r)
        self.r[reg] = r

    def op_3B(self):
        modrm = self.fetch()
        reg = (modrm >> 3) & 7
        loc = self.ea(modrm)
        r, cf, of = self._alu16(7, self.r[reg], self.read_rm16(loc))
        self.result_flags16(r, cf, of)

    def op_3D(self):
        r, cf, of = self._alu16(7, self.r[AX], self.fetch16())
        self.result_flags16(r, cf, of)

    def op_02(self):
        modrm = self.fetch()
        reg = (modrm >> 3) & 7
        loc = self.ea(modrm)
        r, cf, of = self._alu8(0, self.get8(reg), self.read_rm8(loc))
        self.result_flags8(r, cf, of)
        self.set8(reg, r)

    def op_04(self):
        r, cf, of = self._alu8(0, self.get8(0), self.fetch())
        self.result_flags8(r, cf, of)
        self.set8(0, r)

    def op_0A(self):
        modrm = self.fetch()
        reg = (modrm >> 3) & 7
        loc = self.ea(modrm)
        r = self.get8(reg) | self.read_rm8(loc)
        self.logic_flags8(r)
        self.set8(reg, r)

    def op_22(self):
        modrm = self.fetch()
        reg = (modrm >> 3) & 7
        loc = self.ea(modrm)
        r = self.get8(reg) & self.read_rm8(loc)
        self.logic_flags8(r)
        self.set8(reg, r)

    def op_2A(self):
        modrm = self.fetch()
        reg = (modrm >> 3) & 7
        loc = self.ea(modrm)
        r, cf, of = self._alu8(5, self.get8(reg), self.read_rm8(loc))
        self.result_flags8(r, cf, of)
        self.set8(reg, r)

    def op_32(self):
        modrm = self.fetch()
        reg = (modrm >> 3) & 7
        loc = self.ea(modrm)
        r = self.get8(reg) ^ self.read_rm8(loc)
        self.logic_flags8(r)
        self.set8(reg, r)

    def op_3A(self):
        modrm = self.fetch()
        reg = (modrm >> 3) & 7
        loc = self.ea(modrm)
        r, cf, of = self._alu8(7, self.get8(reg), self.read_rm8(loc))
        self.result_flags8(r, cf, of)

    def op_3C(self):
        r, cf, of = self._alu8(7, self.get8(0), self.fetch())
        self.result_flags8(r, cf, of)

    def op_80(self):
        self._imm8_alu(byte=True)

    def op_81(self):
        self._imm8_alu(byte=False, imm8=False)

    def op_83(self):
        self._imm8_alu(byte=False, imm8=True)

    def _imm8_alu(self, byte, imm8=True):
        modrm = self.fetch()
        opi = (modrm >> 3) & 7
        loc = self.ea(modrm)
        if byte:
            a = self.read_rm8(loc)
            b = self.fetch()
            r, cf, of = self._alu8(opi, a, b)
            self.result_flags8(r, cf, of)
            if opi != 7:
                self.write_rm8(loc, r)
        else:
            a = self.read_rm16(loc)
            if imm8:
                b = self.fetch()
                if b & 0x80:
                    b -= 0x100
                b &= 0xFFFF
            else:
                b = self.fetch16()
            if opi in (1, 4, 6):
                if opi == 1:
                    r = a | b
                elif opi == 4:
                    r = a & b
                else:
                    r = a ^ b
                self.logic_flags16(r)
                self.write_rm16(loc, r)
            else:
                r, cf, of = self._alu16(opi, a, b)
                self.result_flags16(r, cf, of)
                if opi != 7:
                    self.write_rm16(loc, r)

    def op_85(self):
        modrm = self.fetch()
        loc = self.ea(modrm)
        r = self.r[(modrm >> 3) & 7] & self.read_rm16(loc)
        self.logic_flags16(r)

    def op_84(self):
        modrm = self.fetch()
        loc = self.ea(modrm)
        r = self.get8((modrm >> 3) & 7) & self.read_rm8(loc)
        self.logic_flags8(r)

    def _shift16(self, opi, val, count):
        count &= 0x1F
        if count == 0:
            return val & 0xFFFF
        if opi == 4:  # shl
            for _ in range(count):
                self.cf = (val >> 15) & 1
                val = (val << 1) & 0xFFFF
            self.zf = int(val == 0)
            self.sf = (val >> 15) & 1
            return val
        if opi == 5:  # shr
            for _ in range(count):
                self.cf = val & 1
                val = (val >> 1) & 0xFFFF
            self.zf = int(val == 0)
            self.sf = (val >> 15) & 1
            return val
        if opi == 7:  # sar
            for _ in range(count):
                self.cf = val & 1
                top = val & 0x8000
                val = ((val >> 1) | top) & 0xFFFF
            self.zf = int(val == 0)
            self.sf = (val >> 15) & 1
            return val
        if opi == 0:  # rol
            for _ in range(count):
                self.cf = (val >> 15) & 1
                val = ((val << 1) | self.cf) & 0xFFFF
            self.zf = int(val == 0)
            self.sf = (val >> 15) & 1
            return val
        if opi == 1:  # ror
            for _ in range(count):
                self.cf = val & 1
                val = ((val >> 1) | (self.cf << 15)) & 0xFFFF
            self.zf = int(val == 0)
            self.sf = (val >> 15) & 1
            return val
        if opi == 2:  # rcl
            for _ in range(count):
                nc = (val >> 15) & 1
                val = ((val << 1) | self.cf) & 0xFFFF
                self.cf = nc
            self.zf = int(val == 0)
            self.sf = (val >> 15) & 1
            return val
        if opi == 3:  # rcr
            for _ in range(count):
                nc = val & 1
                val = ((val >> 1) | (self.cf << 15)) & 0xFFFF
                self.cf = nc
            self.zf = int(val == 0)
            self.sf = (val >> 15) & 1
            return val
        raise Stop(f"shift16 {opi}")

    def _shift8(self, opi, val, count):
        count &= 0x1F
        val &= 0xFF
        if count == 0:
            return val
        if opi == 5:
            for _ in range(count):
                self.cf = val & 1
                val = (val >> 1) & 0xFF
            self.zf = int(val == 0)
            self.sf = (val >> 7) & 1
            return val
        if opi == 4:
            for _ in range(count):
                self.cf = (val >> 7) & 1
                val = (val << 1) & 0xFF
            self.zf = int(val == 0)
            self.sf = (val >> 7) & 1
            return val
        if opi == 2:
            for _ in range(count):
                nc = (val >> 7) & 1
                val = ((val << 1) | self.cf) & 0xFF
                self.cf = nc
            self.zf = int(val == 0)
            self.sf = (val >> 7) & 1
            return val
        if opi == 0:
            for _ in range(count):
                self.cf = (val >> 7) & 1
                val = ((val << 1) | self.cf) & 0xFF
            return val
        raise Stop(f"shift8 {opi}")

    def op_D0(self):
        self._shift_grp(one=True, byte=True)

    def op_D1(self):
        self._shift_grp(one=True, byte=False)

    def op_D2(self):
        self._shift_grp(one=False, byte=True)

    def op_D3(self):
        self._shift_grp(one=False, byte=False)

    def _shift_grp(self, one, byte):
        modrm = self.fetch()
        opi = (modrm >> 3) & 7
        loc = self.ea(modrm)
        count = 1 if one else (self.r[CX] & 0xFF)
        if byte:
            val = self._shift8(opi, self.read_rm8(loc), count)
            self.write_rm8(loc, val)
        else:
            val = self._shift16(opi, self.read_rm16(loc), count)
            self.write_rm16(loc, val)

    def op_FE(self):
        modrm = self.fetch()
        opi = (modrm >> 3) & 7
        loc = self.ea(modrm)
        v = self.read_rm8(loc)
        if opi == 0:
            r = (v + 1) & 0xFF
            self.zf = int(r == 0)
            self.sf = (r >> 7) & 1
            self.write_rm8(loc, r)
        elif opi == 1:
            r = (v - 1) & 0xFF
            self.zf = int(r == 0)
            self.sf = (r >> 7) & 1
            self.write_rm8(loc, r)
        else:
            raise Stop(f"FE /{opi}")

    def op_FF(self):
        modrm = self.fetch()
        opi = (modrm >> 3) & 7
        loc = self.ea(modrm)
        if opi == 0:
            v = self.read_rm16(loc)
            r = (v + 1) & 0xFFFF
            self.zf = int(r == 0)
            self.sf = (r >> 15) & 1
            self.write_rm16(loc, r)
        elif opi == 1:
            v = self.read_rm16(loc)
            r = (v - 1) & 0xFFFF
            self.zf = int(r == 0)
            self.sf = (r >> 15) & 1
            self.write_rm16(loc, r)
        elif opi == 2:  # call near rm
            target = self.read_rm16(loc)
            self.push(self.ip)
            self.ip = target
        elif opi == 4:  # jmp near rm
            self.ip = self.read_rm16(loc)
        elif opi == 6:  # push rm
            self.push(self.read_rm16(loc))
        else:
            raise Stop(f"FF /{opi}")

    def _jcc(self, cond):
        disp = self.fetch()
        if disp & 0x80:
            disp -= 0x100
        if cond:
            self.ip = (self.ip + disp) & 0xFFFF

    def op_70(self):
        self._jcc(self.of)

    def op_71(self):
        self._jcc(not self.of)

    def op_72(self):
        self._jcc(self.cf)

    def op_73(self):
        self._jcc(not self.cf)

    def op_74(self):
        self._jcc(self.zf)

    def op_75(self):
        self._jcc(not self.zf)

    def op_76(self):
        self._jcc(self.cf or self.zf)

    def op_77(self):
        self._jcc(not self.cf and not self.zf)

    def op_78(self):
        self._jcc(self.sf)

    def op_79(self):
        self._jcc(not self.sf)

    def op_7C(self):
        self._jcc(self.sf != self.of)

    def op_7D(self):
        self._jcc(self.sf == self.of)

    def op_EB(self):
        self._jcc(True)

    def op_E9(self):
        disp = self.fetch16()
        if disp & 0x8000:
            disp -= 0x10000
        self.ip = (self.ip + disp) & 0xFFFF

    def op_E8(self):
        disp = self.fetch16()
        if disp & 0x8000:
            disp -= 0x10000
        self.push(self.ip)
        self.ip = (self.ip + disp) & 0xFFFF

    def op_E2(self):
        disp = self.fetch()
        if disp & 0x80:
            disp -= 0x100
        self.r[CX] = (self.r[CX] - 1) & 0xFFFF
        if self.r[CX] != 0:
            self.ip = (self.ip + disp) & 0xFFFF

    def op_E3(self):
        disp = self.fetch()
        if disp & 0x80:
            disp -= 0x100
        if self.r[CX] == 0:
            self.ip = (self.ip + disp) & 0xFFFF

    def op_C3(self):
        self.ip = self.pop()

    def op_CB(self):
        self.ip = self.pop()
        self.s[CS] = self.pop()
        # The stub's first RETF only enters the copied decompressor.
        if self.steps > 1000:
            raise Stop("retf")

    def op_C2(self):
        n = self.fetch16()
        self.ip = self.pop()
        self.r[SP] = (self.r[SP] + n) & 0xFFFF

    def op_CA(self):
        n = self.fetch16()
        self.ip = self.pop()
        self.s[CS] = self.pop()
        self.r[SP] = (self.r[SP] + n) & 0xFFFF
        if self.steps > 1000:
            raise Stop("retf")

    def op_CD(self):
        n = self.fetch()
        raise Stop(f"int {n:#x} ax={self.r[AX]:04X}")

    def op_AC(self):
        self._lodsb()

    def op_AD(self):
        self._lodsw()

    def op_AA(self):
        self._stosb()

    def op_AB(self):
        self._stosw()

    def op_A4(self):
        self._movs(1)

    def op_A5(self):
        self._movs(2)

    def _src_seg(self):
        return self.seg_of(DS)

    def _lodsb(self):
        self.set8(0, self.rb(self.lin(self.s[self._src_seg()], self.r[SI])))
        self.r[SI] = (self.r[SI] + (-1 if self.df else 1)) & 0xFFFF

    def _lodsw(self):
        self.r[AX] = self.rw(self.lin(self.s[self._src_seg()], self.r[SI]))
        self.r[SI] = (self.r[SI] + (-2 if self.df else 2)) & 0xFFFF

    def _stosb(self):
        self.wb(self.lin(self.s[ES], self.r[DI]), self.get8(0))
        self.r[DI] = (self.r[DI] + (-1 if self.df else 1)) & 0xFFFF

    def _stosw(self):
        self.ww(self.lin(self.s[ES], self.r[DI]), self.r[AX])
        self.r[DI] = (self.r[DI] + (-2 if self.df else 2)) & 0xFFFF

    def _movs(self, width):
        def once():
            src = self.lin(self.s[self._src_seg()], self.r[SI])
            dst = self.lin(self.s[ES], self.r[DI])
            if width == 1:
                self.wb(dst, self.rb(src))
                step = -1 if self.df else 1
            else:
                self.ww(dst, self.rw(src))
                step = -2 if self.df else 2
            self.r[SI] = (self.r[SI] + step) & 0xFFFF
            self.r[DI] = (self.r[DI] + step) & 0xFFFF

        if self.rep:
            while self.r[CX] != 0:
                once()
                self.r[CX] = (self.r[CX] - 1) & 0xFFFF
        else:
            once()

    def op_F6(self):
        modrm = self.fetch()
        opi = (modrm >> 3) & 7
        loc = self.ea(modrm)
        v = self.read_rm8(loc)
        if opi == 0:
            imm = self.fetch()
            self.logic_flags8(v & imm)
        elif opi == 2:
            self.write_rm8(loc, (-v) & 0xFF)
        elif opi == 3:
            self.write_rm8(loc, (~v) & 0xFF)
        else:
            raise Stop(f"F6 /{opi}")

    def op_F7(self):
        modrm = self.fetch()
        opi = (modrm >> 3) & 7
        loc = self.ea(modrm)
        v = self.read_rm16(loc)
        if opi == 0:
            imm = self.fetch16()
            self.logic_flags16(v & imm)
        elif opi == 2:
            self.write_rm16(loc, (-v) & 0xFFFF)
        elif opi == 3:
            self.write_rm16(loc, (~v) & 0xFFFF)
        elif opi == 4:  # mul
            r = self.r[AX] * v
            self.r[AX] = r & 0xFFFF
            self.r[DX] = (r >> 16) & 0xFFFF
            self.cf = self.of = int(self.r[DX] != 0)
        elif opi == 6:  # div
            num = (self.r[DX] << 16) | self.r[AX]
            if v == 0:
                raise Stop("div0")
            self.r[AX] = (num // v) & 0xFFFF
            self.r[DX] = num % v
        else:
            raise Stop(f"F7 /{opi}")


def load_and_run():
    data = EXE.read_bytes()
    e_cparhdr = struct.unpack_from("<H", data, 8)[0]
    e_ss, e_sp = struct.unpack_from("<HH", data, 14)
    e_ip, e_cs = struct.unpack_from("<HH", data, 20)
    e_lfarlc, e_crlc = struct.unpack_from("<HH", data, 24)
    pages = struct.unpack_from("<H", data, 4)[0]
    last = struct.unpack_from("<H", data, 2)[0]
    image_size = (pages - 1) * 512 + (last or 512)
    header = e_cparhdr * 16
    image = data[header:image_size]

    mem = bytearray(0x100000)
    psp = 0x0800
    load = (psp + 0x10) & 0xFFFF
    mem[psp * 16 + 0] = 0xCD
    mem[psp * 16 + 1] = 0x20
    struct.pack_into("<H", mem, psp * 16 + 2, 0x9FFF)
    base = load * 16
    mem[base : base + len(image)] = image
    for i in range(e_crlc):
        off, seg = struct.unpack_from("<HH", data, e_lfarlc + i * 4)
        addr = ((load + seg) & 0xFFFF) * 16 + off
        word = struct.unpack_from("<H", mem, addr)[0]
        struct.pack_into("<H", mem, addr, (word + load) & 0xFFFF)

    emu = Emu(mem)
    emu.s[CS] = (load + e_cs) & 0xFFFF
    emu.ip = e_ip
    emu.s[SS] = (load + e_ss) & 0xFFFF
    emu.r[SP] = e_sp
    emu.s[DS] = psp
    emu.s[ES] = psp

    info = []
    info.append(f"load_seg={load:#06x} cs:ip={emu.s[CS]:04X}:{emu.ip:04X} image={len(image)}")
    try:
        while emu.steps < 80_000_000:
            emu.step()
        info.append("step limit")
    except Stop as exc:
        info.append(f"stop: {exc} steps={emu.steps}")
    info.append(
        "CS:IP=%04X:%04X DS=%04X ES=%04X SS:SP=%04X:%04X AX=%04X BX=%04X CX=%04X DX=%04X"
        % (
            emu.s[CS],
            emu.ip,
            emu.s[DS],
            emu.s[ES],
            emu.s[SS],
            emu.r[SP],
            emu.r[AX],
            emu.r[BX],
            emu.r[CX],
            emu.r[DX],
        )
    )
    entry = emu.lin(emu.s[CS], emu.ip)
    info.append(f"entry_linear={entry:#x}")
    info.append("entry bytes: " + mem[entry : entry + 16].hex())

    # Program image sits just after the PSP. Keep a generous window.
    blob_at = (psp + 0x10) * 16
    blob = mem[blob_at : blob_at + 0x80000]
    # Trim trailing zeros but keep at least the linker image size.
    end = len(blob)
    while end > 0x61000 and blob[end - 1] == 0:
        end -= 1
    blob = blob[:end]
    out_bin = ROOT / "data" / "bin" / "unpacked_image.bin"
    out_bin.parent.mkdir(parents=True, exist_ok=True)
    out_bin.write_bytes(blob)
    info.append(f"wrote unpacked_image.bin {len(blob)} bytes from linear {blob_at:#x}")
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / "unpack_log.txt").write_text("\n".join(info) + "\n", encoding="utf-8")
    print("\n".join(info))


if __name__ == "__main__":
    load_and_run()
