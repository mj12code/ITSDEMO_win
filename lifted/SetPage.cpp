#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x459A2  PMUtil SetPage (directx, handwritten); far, retf 2.
   The frame is enter 0 / leave (bytes 55 89 e5 at the start, c9 ca 02 00 at
   the end). bp+6 is the word page argument, the CRTC display start address.
   The EXE waits for vertical retrace, writes page to CRTC 0Ch/0Dh (the page
   display, HostSetPage in platform.h), then calls 4174:17B1, 4174:17C5 and
   4174:58CF, and calls 4174:2838 before the retrace wait. Those calls are not
   in the body; their effect is unknown. The DS stores below follow the EXE
   order without those calls. The meanings of DS:1B84, DS:1B3E, DS:1B86 and
   DS:1B88 are unknown. */
FAR void SetPage(void)
{
    enter(0x0);
    HostSetPage(mem16(l_ss, (uint16_t)(l_bp + 0x6)));
    uint16_t old_1b84 = mem16(l_ds, 0x1b84);
    mem16(l_ds, 0x1b84) = 0;
    mem16(l_ds, 0x1b3e) = old_1b84 ? old_1b84 : 1;
    uint16_t old_1b88 = mem16(l_ds, 0x1b88);
    mem16(l_ds, 0x1b88) = 0;
    mem16(l_ds, 0x1b86) = old_1b88;
    leave();
    ret_far(2);
    return; /* retf 0x2 */
}
