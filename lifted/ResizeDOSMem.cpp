#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x41E4C  PMUtil ResizeDOSMem (win32 family, handwritten); far, retf 8.
   The frame is enter 0xC / leave (bytes c8 0c 00 00 at the start, c9 ca 08 00
   at the end). The var is the far pointer at bp+0xA (offset) and bp+0xC
   (segment). The new size is the dword at bp+6 (low word) and bp+8 (high word).
   The result is the Boolean in AL. The whole resize is HostResizeDOSMem
   (platform.h); the EXE's internal calls are not walked. */
FAR void ResizeDOSMem(void)
{
    enter(0xc);
    const uint32_t size =
        static_cast<uint32_t>(mem16(l_ss, (uint16_t)(l_bp + 0x6))) |
        (static_cast<uint32_t>(mem16(l_ss, (uint16_t)(l_bp + 0x8))) << 16);
    const uint8_t ok = HostResizeDOSMem(
        host_ptr(mem16(l_ss, (uint16_t)(l_bp + 0xc)), mem16(l_ss, (uint16_t)(l_bp + 0xa))),
        size);
    l_al = ok;
    leave();
    ret_far(8);
    return; /* retf 8 */
}
