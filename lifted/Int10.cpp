#include "runtime.h"
#include "calls.h"

/* file 0x46435  PMUtil Int10 (drop); far, retf 0x2.
   Body is empty: the BIOS register block at DS:AA76 and the EGA palette port
   writes are dropped. */
FAR void Int10(void)
{
    enter(0x0);
    leave();
    ret_far(2);
    return; /* retf 0x2 */
}
