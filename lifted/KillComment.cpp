#include "runtime.h"
#include "calls.h"

/* file 0x44F5D  PMUtil KillComment (win32 family, handwritten); far, retf 4.
   The frame is enter 0x102, 0 (bytes c8 02 01 00); the end is leave, retf 4
   (bytes c9 ca 04 00 at file 0x44FB8). Two far Pascal string arguments: the
   input at bp+6/bp+8 and the output at bp+0xa/bp+0xc. The body copies the
   input to the local at bp-0x100, runs 55B0:0FC9 Pos(haystack=local,
   needle=cs:0x381b ";") into [bp-0x102], and when the position is positive
   55B0:10C6 Delete(local, pos, 0xFF) drops the ';' and everything after it;
   finally 55B0:0F38 copies the local to the output with maxlen 0xFF. The
   whole sequence is done directly here: the line is truncated at the first
   ';' and written to the output. */
FAR void KillComment(void)
{
    enter(0x102);
    uint8_t *src = host_ptr(mem16(l_ss, (uint16_t)(l_bp + 8)), mem16(l_ss, (uint16_t)(l_bp + 6)));
    uint8_t *dst = host_ptr(mem16(l_ss, (uint16_t)(l_bp + 0xC)), mem16(l_ss, (uint16_t)(l_bp + 0xA)));
    int len = src[0];
    int n = 0;
    while (n < len && src[1 + n] != ';') {
        ++n; /* Pos(";", local) then Delete(local, pos, 0xFF) */
    }
    if (n > 255) {
        n = 255; /* 55B0:0F38 maxlen 0xFF */
    }
    dst[0] = (uint8_t)n;
    for (int i = 0; i < n; ++i) {
        dst[1 + i] = src[1 + i];
    }
    leave();
    ret_far(4);
    return; /* retf 4 */
}
