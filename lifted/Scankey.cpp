#include "runtime.h"
#include "calls.h"

/* file 0x4227A  PMUtil Scankey (win32); far, retf with no count.
   When the key ring is empty, returns AX = 0. Otherwise returns the word at
   KBBuff[KBP2*2] (DS:A3C0), copies the dword at KBBuffTime[KBP2*4] (DS:A400) to
   LastKeyTimeStamp (DS:1B4A), and advances KBP2 with a 0x1F mask. */
FAR void Scankey(void)
{
    enter(0x2);
    uint16_t key = 0;
    if (g.KBP1 != g.KBP2) {
        uint16_t tail = g.KBP2;
        key = mem16(l_ds, static_cast<uint16_t>(tail * 2 + 0xA3C0));
        mem32(l_ds, 0x1B4A) = mem32(l_ds, static_cast<uint16_t>(tail * 4 + 0xA400));
        g.KBP2 = static_cast<uint16_t>((g.KBP2 + 1) & 0x1F);
    }
    l_ax = key;
    leave();
    ret_far(0);
    return; /* retf */
}
