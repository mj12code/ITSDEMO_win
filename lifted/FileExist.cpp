#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x43A79  PMUtil FileExist (win32 family, handwritten); far, retf 4
   (bytes c9 ca 04 00 at the end of the body). The frame is enter 0x182, 0 /
   leave. The one argument is the Pascal string far pointer: offset at bp+6,
   segment at bp+8. The result is a Boolean in AL; AH is not proven on the
   error path, so it is left as it is.
   Proven from the bytes: the EXE copies the string to a local, then calls
   Assign (nosym_4e5ab), Reset(f, 1), IOResult, and Close(f) only when the
   status is zero and IOResult is zero. The open, the status, and the close
   are HostFileExist. */
FAR void FileExist(void)
{
    enter(0x182);
    const int found = HostFileExist(host_ptr(mem16(l_ss, (uint16_t)(l_bp + 0x8)), mem16(l_ss, (uint16_t)(l_bp + 0x6))));
    l_al = found ? 1 : 0;
    leave();
    ret_far(4);
    return; /* retf 4 */
}
