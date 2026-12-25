#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x43706  PMUtil RelSeek (win32 family, handwritten); far, retf 8.
   The EXE frame has no locals: 55 89 e5 at the start, c9 ca 08 00 at the end.
   bp+6 is the longint offset (low word, then high word at bp+8), bp+0xA the
   offset of the Pascal file record and bp+0xC its segment. The seek is done
   by HostRelSeek (platform.h). */
FAR void RelSeek(void)
{
    enter(0x0);
    HostRelSeek(host_ptr(mem16(l_ss, (uint16_t)(l_bp + 0xc)), mem16(l_ss, (uint16_t)(l_bp + 0xa))),
                mem32(l_ss, (uint16_t)(l_bp + 0x6)));
    leave();
    ret_far(8);
    return; /* retf 8 */
}
