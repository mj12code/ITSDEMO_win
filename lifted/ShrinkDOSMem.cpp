#include "runtime.h"
#include "calls.h"

/* file 0x41B9A  PMUtil ShrinkDOSMem (win32 family, handwritten); far, retf 8.
   The frame is enter 0x1A (bytes c8 1a 00 00); the end is leave, retf 8
   (bytes c9 ca 08 00 at file 0x41D53). The args are a dword (bp+6 low word,
   bp+8 high word) pushed last, then the far pointer (bp+0xA offset, bp+0xC
   segment). Proven from the bytes: a signed-negative high word prints the
   Pascal string at 4174:043E through HaltMsg; a nonzero size is then rounded
   up to a 16-byte multiple; the far pointer is loaded from memory and a call
   to Move32 (47F7:0DFC) follows. The rest of the list walk is unknown, so no
   platform call is made.

   TEMP: the lifted body is NOT applied. It walks the PMUtil DOS-memory chain
   (16-byte nodes at w_a942:MemBase:w_a7a0 = {next off, next seg, this seg,
   type byte}), and nothing in the host model maintains that chain: w_a942 is
   never set and MemBase:w_a7a0 is the VMM heap base seeded by the GoProtected
   glue, so the walk reads zeros and never advances (run103 looped 9.9M times).
   Blocked on the heap-init island at file 0x47DAB (see lift_gaps.py) plus the
   GetDOSMem/GetNewSeg/FreeDOSMem/SetSegLenType family. */
FAR void ShrinkDOSMem(void)
{
    enter(0x1a);
    leave();
    ret_far(8);
    return; /* retf 8 */
}
