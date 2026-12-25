#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x43D4C  PMUtil IOResult (win32 family, handwritten); far, retf, no
   arguments and no frame. The EXE body is xor ax,ax; xchg ax,[DS:1B6E]; retf,
   so AX gets the old status word and the word is cleared. The status is read
   through HostIOResult (platform.h). */
FAR void IOResult(void)
{
    l_ax = HostIOResult();
    ret_far(0);
    return; /* retf */
}
