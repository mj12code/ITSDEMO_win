#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x4380B  PMUtil SeekIFFBlock (win32 family, handwritten); far, retf 8.
   bp+6 is the 4-byte chunk ID (a value on the stack, read by address).
   bp+0xa and bp+0xc are the offset and segment of the Pascal file record.
   The result is DX:AX, the size of the matching chunk rounded up to even,
   returned by HostSeekIFFBlock (platform.h). */
FAR void SeekIFFBlock(void)
{
    enter(0xC);
    const uint32_t size = HostSeekIFFBlock(
        host_ptr(l_ss, (uint16_t)(l_bp + 0x6)),
        host_ptr(mem16(l_ss, (uint16_t)(l_bp + 0xC)), mem16(l_ss, (uint16_t)(l_bp + 0xA))));
    l_ax = (uint16_t)(size & 0xFFFFu);
    l_dx = (uint16_t)(size >> 16);
    leave();
    ret_far(8);
    return; /* retf 8 */
}
