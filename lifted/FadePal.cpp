#include "runtime.h"
#include "calls.h"

/* file 0x45A11  PMUtil FadePal (directx); far, retf 0x8.
   Arguments: count word at bp+6, step byte at bp+8, source far pointer at
   bp+0xA (offset) and bp+0xC (segment). For each of count*3 source bytes, the
   byte in CurrPal (DS:A486) moves toward the source by step; a rise is clamped
   to 0x3F. The count is stored at DS:1B88. The DAC update is not in this body. */
FAR void FadePal(void)
{
    enter(0x0);
    uint16_t count = mem16(l_ss, static_cast<uint16_t>(l_bp + 0x6));
    uint8_t step = mem8(l_ss, static_cast<uint16_t>(l_bp + 0x8));
    uint16_t src_off = mem16(l_ss, static_cast<uint16_t>(l_bp + 0xA));
    uint16_t src_seg = mem16(l_ss, static_cast<uint16_t>(l_bp + 0xC));
    uint16_t n = static_cast<uint16_t>(count * 3);
    unsigned src_sum = 0;
    for (uint16_t i = 0; i < n; ++i)
        src_sum += mem8(src_seg, static_cast<uint16_t>(src_off + i));
    for (uint16_t i = 0; i < n; ++i) {
        int8_t src = static_cast<int8_t>(mem8(src_seg, static_cast<uint16_t>(src_off + i)));
        int8_t dst = static_cast<int8_t>(g.CurrPal[i]);
        int8_t al = src;
        if (dst < src) {
            int8_t ah = static_cast<int8_t>(static_cast<uint8_t>(dst + static_cast<int8_t>(step)));
            if (!(ah > al)) {
                al = ah;
            }
            if (static_cast<uint8_t>(al) >= 0x40) {
                al = 0x3F;
            }
        } else {
            int8_t ah = static_cast<int8_t>(static_cast<uint8_t>(dst - static_cast<int8_t>(step)));
            if (!(ah < al)) {
                al = ah;
            }
        }
        g.CurrPal[i] = static_cast<uint8_t>(al);
    }
    note_visible_palette(src_sum, n);
    mem16(l_ds, 0x1B88) = count;
    leave();
    ret_far(8);
    return; /* retf 0x8 */
}
