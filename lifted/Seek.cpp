#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x4368C  PMUtil Seek (win32 family, handwritten); far, retf 8.
   The EXE frame has no locals: 55 89 e5 at the start, c9 ca 08 00 at the end.
   bp+6 is the longint position (low word, then high word at bp+8), bp+0xA the
   offset of the Pascal file record and bp+0xC its segment. The clamp and the
   seek are done by HostSeek (platform.h). */
FAR void Seek(void)
{
    enter(0x0);
    HostSeek(host_ptr(mem16(l_ss, (uint16_t)(l_bp + 0xc)), mem16(l_ss, (uint16_t)(l_bp + 0xa))),
             mem32(l_ss, (uint16_t)(l_bp + 0x6)));
    leave();
    ret_far(8);
    return; /* retf 8 */
}
