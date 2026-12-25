#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x498DF  PM RealHalt; the terminate path at file 0x4997C is mov ax,4C00h / int 21h (exit code 0). The process ends here. */
FAR void RealHalt(void)
{
    HostHalt(0);
    ret_far(0);
    return; /* retf */
}
