#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x4596A  PMUtil WaitVBL (win32, handwritten); far, retf with no count.
   No frame (the body starts at the near call 0x2838 and ends at the retf).
   The EXE waits for vertical retrace (polls port 0x3DA bit 3 clear, then set;
   HostWaitVBL in platform.h), then consumes the retrace counter at DS:1B84 and
   stores 1 in DS:1B3E when it was zero. It then zeroes DS:1B88 and copies the
   old value to DS:1B86. It also calls 4174:17B1, 4174:17C5 and 4174:58CF, and
   calls 4174:2838 before the retrace wait; those calls are not in the body and
   their effect is unknown. The meanings of DS:1B84, DS:1B3E, DS:1B86 and
   DS:1B88 are unknown. */
FAR void WaitVBL(void)
{
    HostWaitVBL();
    uint16_t old_1b84 = mem16(l_ds, 0x1b84);
    mem16(l_ds, 0x1b84) = 0;
    mem16(l_ds, 0x1b3e) = old_1b84 ? old_1b84 : 1;
    uint16_t old_1b88 = mem16(l_ds, 0x1b88);
    mem16(l_ds, 0x1b88) = 0;
    mem16(l_ds, 0x1b86) = old_1b88;
    ret_far(0);
    return; /* retf */
}
