#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x4315B  PMUtil Reset (win32 family, handwritten); far, retf 6.
   bp+6 is the record size word (the rightmost argument, pushed last), bp+8 the
   offset and bp+0xA the segment of the Pascal file record. The last bytes of
   the function are leave; retf 6. The record fields the EXE writes (words
   +0x10 and +0x12 cleared, dword +0x1C) are left to HostReset. */
FAR void Reset(void)
{
    enter(0x1a4);
    HostReset(mem16(l_ss, (uint16_t)(l_bp + 0xA)), mem16(l_ss, (uint16_t)(l_bp + 0x8)),
              mem16(l_ss, (uint16_t)(l_bp + 0x6)));
    leave();
    ret_far(6);
    return; /* retf 6 */
}
