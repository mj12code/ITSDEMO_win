#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x43D53  PMUtil Load32BitCode (win32 family, handwritten); far, retf 8.
   The EXE frame is enter 0x18a, 0 (bytes c8 8a 01 00 at the start); the end is
   leave, retf 8 (bytes c9 ca 08 00 at file 0x43E43). Two far pointers are read
   from the stack: the Pascal file name at bp+6 (offset) and bp+8 (segment), and
   the output record at bp+0xa (offset) and bp+0xc (segment). The result is the
   word in AX. Proven from the bytes: the name is assigned to a file record and
   reset with record size 1; a nonzero IOResult after the reset returns 0x64 at
   once. Otherwise FileSize gives the size, which GetDOSMem allocates; a zero
   GetDOSMem returns 1 after the file is closed. Otherwise the file is read into
   the buffer (BlockRead), closed, the output record gets words 0, 0 and the
   buffer segment at +4, and the result is 0. The GetAdr and SetSeg calls after
   the read (PM, drop) are left out. The file work is HostLoad32BitCode
   (platform.h). */
FAR void Load32BitCode(void)
{
    enter(0x18a);
    l_ax = HostLoad32BitCode(host_ptr(mem16(l_ss, (uint16_t)(l_bp + 0x8)), mem16(l_ss, (uint16_t)(l_bp + 0x6))),
                             host_ptr(mem16(l_ss, (uint16_t)(l_bp + 0xc)), mem16(l_ss, (uint16_t)(l_bp + 0xa))));
    leave();
    ret_far(8);
    return; /* retf 8 */
}
