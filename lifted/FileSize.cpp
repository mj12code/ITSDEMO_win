#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x438C2  PMUtil FileSize (win32 family, handwritten); far, retf 4.
   bp+6 is the offset and bp+8 the segment of the Pascal file record. The EXE
   frame is enter 8. The result is the longint at record offset +0x1C, taken
   as its absolute value, returned in DX:AX. The value is read by HostFileSize
   (platform.h). */
FAR void FileSize(void)
{
    enter(0x8);
    const uint32_t size = HostFileSize(host_ptr(mem16(l_ss, (uint16_t)(l_bp + 0x8)), mem16(l_ss, (uint16_t)(l_bp + 0x6))));
    l_ax = (uint16_t)(size & 0xFFFFu);
    l_dx = (uint16_t)(size >> 16);
    leave();
    ret_far(4);
    return; /* retf 4 */
}
