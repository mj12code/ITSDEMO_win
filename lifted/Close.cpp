#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x433FE  PMUtil Close (win32 family, handwritten); far, retf 4.
   bp+6 is the offset and bp+8 the segment of the Pascal file record. The EXE
   does nothing while the status DS:1B6E is nonzero. Otherwise it calls MsDos
   (47F7:20D2) with AH=3E and BX = the handle at record word 0, and copies the
   AX error to DS:1B6E when CF is set. The close and the status are done by
   HostClose. */
FAR void Close(void)
{
    enter(0x4);
    HostClose(host_ptr(mem16(l_ss, (uint16_t)(l_bp + 0x8)), mem16(l_ss, (uint16_t)(l_bp + 0x6))));
    leave();
    ret_far(4);
    return; /* retf 4 */
}
