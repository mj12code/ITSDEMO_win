#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x41FE7  PMUtil DOSMaxAvail (win32); no arguments. The longint result
   is DX:AX, DX high. The value comes from HostDOSMaxAvail (platform.h). */
FAR void DOSMaxAvail(void)
{
    const uint32_t avail = HostDOSMaxAvail();
    l_ax = (uint16_t)(avail & 0xFFFFu);
    l_dx = (uint16_t)(avail >> 16);
    ret_far(0);
    return; /* retf */
}
