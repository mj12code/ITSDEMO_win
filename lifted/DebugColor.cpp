#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x45A5D  PMUtil DebugColor; DirectX palette replacement (directx).
   The word argument selects the RGB written to DAC index 0. 0..9 pick the
   table below; any other value is 3F,3F,3F. The values are 6-bit. */
FAR void DebugColor(void)
{
    enter(0x0);
    uint16_t sel = mem16(l_ss, (uint16_t)(l_bp + 0x6));
    uint8_t r = 0x3f;
    uint8_t g = 0x3f;
    uint8_t b = 0x3f;
    switch (sel) {
    case 0: r = 0x00; g = 0x00; b = 0x00; break;
    case 1: r = 0x14; g = 0x00; b = 0x00; break;
    case 2: r = 0x00; g = 0x14; b = 0x00; break;
    case 3: r = 0x00; g = 0x00; b = 0x14; break;
    case 4: r = 0x3f; g = 0x00; b = 0x00; break;
    case 5: r = 0x00; g = 0x3f; b = 0x00; break;
    case 6: r = 0x00; g = 0x00; b = 0x3f; break;
    case 7: r = 0x3f; g = 0x3f; b = 0x00; break;
    case 8: r = 0x00; g = 0x3f; b = 0x3f; break;
    case 9: r = 0x3f; g = 0x00; b = 0x3f; break;
    default: break;
    }
    HostSetPalette(0, r, g, b);
    leave();
    ret_far(2);
    return; /* retf 0x2 */
}
