#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x39189  PM_VESA VESA_SetMode (directx, handwritten); far, retf 2.
   The frame is enter 0x2 / leave (bytes c8 02 00 00 at the start, c9 ca 02 00 at the end).
   bp+6 is the word mode argument. The EXE stores 0x4F02 at DS:AA76 and (mode & 0xFF) + 0x100
   at DS:AA78, calls INT 10h through Intr, and returns 1 when the result AX is 0x004F.
   HostVESA_SetMode does the mode set in place of that INT 10h call. On success the EXE
   then calls VESA_GetModeInfo (file 0x3913A, fills DS:9FE4 / VESA_Modulo) and
   VESA_SetBank(0) (file 0x390A5), and for mode > 0x1FF writes the sequencer/CRTC
   registers directly. */
FAR void VESA_SetMode(void)
{
    enter(0x2);
    uint16_t mode = mem16(l_ss, (uint16_t)(l_bp + 0x6));
    uint16_t vesa_mode = (uint16_t)((mode & 0xff) + 0x100);
    uint8_t ok = HostVESA_SetMode(vesa_mode);
    mem8(l_ss, (uint16_t)(l_bp - 0x1)) = ok; /* mov [bp-1],al */
    if (ok) {
        push(vesa_mode);
        push(l_cs);
        push(0);
        VESA_GetModeInfo();
        /* GetModeInfo's Intr call leaves the INT 10h result in the register block */
        if ((*(uint16_t *)&g.Regs) == 0x4f) {
            push((uint16_t)(int16_t)(0x0));
            push(l_cs);
            push(0);
            VESA_SetBank();
        }
    }
    if ((int16_t)mode > 0x1ff) { /* jng after cmp word [bp+6],0x1ff (signed) */
        l_ax = 0x604;
        l_dx = 0x3c4;
        port_out16(l_dx, l_ax);
        l_ax = 0xe317;
        l_dx = 0x3d4;
        port_out16(l_dx, l_ax);
        l_ax = 0x14;
        l_dx = 0x3d4;
        port_out16(l_dx, l_ax);
        l_ax = 0xf02;
        l_dx = 0x3c4;
        port_out16(l_dx, l_ax);
    }
    mem16(l_ds, 0x9edc) = (uint16_t)(mode & 0xff);
    l_al = mem8(l_ss, (uint16_t)(l_bp - 0x1));
    leave();
    ret_far(2);
    return; /* retf 0x2 */
}
