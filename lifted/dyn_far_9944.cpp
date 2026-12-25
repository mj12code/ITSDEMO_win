#include "runtime.h"
#include "calls.h"

/* slot DS:0x9944  size 4  (offset,segment)  = VG+0x24 (VG struct at DS:0x9920)
   call sites: nosym_1156a.
   writes: VRW_TweakInit (image 0x1E42F = 2538:11AF, public) fills the VG
   callback block with per-mode far-pointer tables (ES-prefixed [di+disp]
   stores, di=0x9920 from the caller):
     modes 0-2 (0x1E645): VG+0x24 = 2538:0F80
     modes 3-6 (0x1E6DF): VG+0x24 = 2538:10C7
   targets: 2538:0F80 -> image 0x1E200 (lifted: nosym_1e200)
            2538:10C7 -> image 0x1E347 (lifted: nosym_1e347)
   two mode-dependent targets; the slot stays a passthrough. */
void dyn_far_9944(void)
{
    call_far_mem(l_ds, 0x9944); /* passthrough: mode-dependent target */
}
