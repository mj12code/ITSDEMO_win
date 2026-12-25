#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x42DBA  PMUtil AddTimerProc (win32); far, retf 0xa.
   Five word arguments: bp+6 flags (byte), bp+8 divisor low word, bp+0xA divisor
   high word, bp+0xC callback offset, bp+0xE callback segment. StartVertInt
   passes flags 1, divisor 0x2000, callback 4984:41B0 (file 0x458F0). The
   callback far pointer is passed as is; what the host does with it is in
   HostAddTimerProc. */
FAR void AddTimerProc(void)
{
    enter(0x0);
    HostAddTimerProc(static_cast<uint8_t>(mem8(l_ss, static_cast<uint16_t>(l_bp + 0x6))),
                     static_cast<uint32_t>(mem16(l_ss, static_cast<uint16_t>(l_bp + 0x8))) |
                         (static_cast<uint32_t>(mem16(l_ss, static_cast<uint16_t>(l_bp + 0xA))) << 16),
                     mem16(l_ss, static_cast<uint16_t>(l_bp + 0xE)),
                     mem16(l_ss, static_cast<uint16_t>(l_bp + 0xC)));
    leave();
    ret_far(10);
    return; /* retf 0xa */
}
