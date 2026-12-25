#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x44BE9  PMUtil HexValue (win32 family, handwritten); far, retf 4.
   bp+6 is the offset and bp+8 the segment of the Pascal string. The EXE
   frame is enter 0x20E / leave. The result is the longint in DX:AX. The
   parse is done by HostHexValue (platform.h). */
FAR void HexValue(void)
{
    enter(0x20E);
    const uint32_t value = HostHexValue(host_ptr(mem16(l_ss, (uint16_t)(l_bp + 0x8)), mem16(l_ss, (uint16_t)(l_bp + 0x6))));
    l_ax = (uint16_t)(value & 0xFFFFu);
    l_dx = (uint16_t)(value >> 16);
    leave();
    ret_far(4);
    return; /* retf 4 */
}
