#include "runtime.h"
#include "calls.h"

/* slot DS:0x994c  size 4  (offset,segment)  = VG+0x2C (VG struct at DS:0x9920)
   call sites: RedrawObject (x8).
   writes: VRW_TweakInit (image 0x1E42F = 2538:11AF, public) fills the VG
   callback block with per-mode far-pointer tables (ES-prefixed [di+disp]
   stores, di=0x9920 from the caller):
     modes 0-2 (0x1E645): VG+0x2C = 2538:02B3
     modes 3-6 (0x1E6DF): VG+0x2C = 2538:045B
   targets: 2538:02B3 -> image 0x1D533 (lifted: nosym_1d533)
            2538:045B -> image 0x1D6DB (lifted: nosym_1d6db)
   two mode-dependent targets; the slot stays a passthrough. */
void dyn_far_994c(void)
{
    call_far_mem(l_ds, 0x994c); /* passthrough: mode-dependent target */
}
