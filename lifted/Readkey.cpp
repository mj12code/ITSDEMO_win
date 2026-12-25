#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x426CF  PMUtil Readkey (win32 family, handwritten); far, retf 0.
   The frame is enter 0x2 / leave (bytes c8 02 00 00 at the start, c9 cb at
   the end). The result is the character in AL. The whole read is
   HostReadkey (platform.h): the wait on the keyboard buffer, then Scankey and
   Convkey. Their calls are not walked. */
FAR void Readkey(void)
{
    enter(0x2);
    l_al = HostReadkey();
    leave();
    ret_far(0);
    return; /* retf */
}
