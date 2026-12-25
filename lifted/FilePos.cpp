#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x4366D  PMUtil FilePos (win32 family, handwritten); far, retf 4.
   bp+6 is the offset and bp+8 the segment of the Pascal file record. The EXE
   frame is enter 4 / leave. The result is the longint at record offset +0x10,
   returned in DX:AX (the EXE reads it with les di,[bp+6] and es:[di+0x10]).
   Whether +0x10 is the position that HostBlockRead advances is unknown. The
   value is read by HostFilePos (platform.h). */
FAR void FilePos(void)
{
    enter(0x4);
    const uint32_t pos = HostFilePos(host_ptr(mem16(l_ss, (uint16_t)(l_bp + 0x8)), mem16(l_ss, (uint16_t)(l_bp + 0x6))));
    l_ax = (uint16_t)(pos & 0xFFFFu);
    l_dx = (uint16_t)(pos >> 16);
    leave();
    ret_far(4);
    return; /* retf 4 */
}
