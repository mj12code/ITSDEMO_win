#include "runtime.h"
#include "calls.h"

/* file 0x3A17E  PMVMM ReadAllVMMMem (win32, handwritten); far, enter 6 / leave, retf.
   If DS:0x14CC is zero it calls HaltMsg with the CS:0xE98 Pascal string (the
   length byte there is 0, an empty message). Then for each of eight entries
   (bp-0x4 = 0..7) it reads a bank count from the DS:0xA174 word table
   ([di-0x5E8C] with di = 2 * the entry index) and calls SetVMMBank once per
   bank, starting the bank number (bp-0x6) at 4 and adding g.SelectorInc
   (DS:0x2172) between banks. SetVMMBank is a drop function (empty body).
   The near calls carry the dummy `push cs` before them, as in the original. */
FAR void ReadAllVMMMem(void)
{
    enter(0x6);
    if (mem16(l_ds, 0x14cc) == 0) {
        l_di = 0xe98;
        push(l_cs);
        push(l_di);
        push(l_cs);
        push(0);
        HaltMsg();
    }
    mem16(l_ss, (uint16_t)(l_bp - 0x2)) = mem16(l_ds, 0xa1c0);
    mem16(l_ss, (uint16_t)(l_bp - 0x4)) = 0;
    goto L_0003a1a3;
L_0003a1a0:
    mem16(l_ss, (uint16_t)(l_bp - 0x4)) = inc16(mem16(l_ss, (uint16_t)(l_bp - 0x4)));
L_0003a1a3:
    mem16(l_ss, (uint16_t)(l_bp - 0x6)) = 4;
    for (;;) {
        uint16_t entry = mem16(l_ss, (uint16_t)(l_bp - 0x4));
        uint16_t count = mem16(l_ds, (uint16_t)(0xa174 + entry * 2));
        if (!(mem16(l_ss, (uint16_t)(l_bp - 0x6)) < count)) break;
        if (mem16(l_ss, (uint16_t)(l_bp - 0x6)) == 4) {
            push(entry);
            push(l_cs);
            push(l_cs);
            push(0);
            SetVMMBank();
        }
        l_es = mem16(l_ss, (uint16_t)(l_bp - 0x6));
        mem16(l_ss, (uint16_t)(l_bp - 0x6)) = add16(mem16(l_ss, (uint16_t)(l_bp - 0x6)), g.SelectorInc);
    }
    if (mem16(l_ss, (uint16_t)(l_bp - 0x4)) != 7) goto L_0003a1a0;
    push(mem16(l_ss, (uint16_t)(l_bp - 0x2)));
    push(l_cs);
    push(l_cs);
    push(0);
    SetVMMBank();
    leave();
    ret_far(0);
    return; /* retf */
}
