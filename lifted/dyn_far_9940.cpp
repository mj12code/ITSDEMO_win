#include "runtime.h"
#include "calls.h"

/* slot DS:0x9940  size 4  (offset,segment)  = VG+0x20 (VG struct at DS:0x9920)
   call sites: nosym_1156a.
   writes: VRW_TweakInit (image 0x1E42F = 2538:11AF, public) fills the VG
   callback block with per-mode far-pointer tables (ES-prefixed [di+disp]
   stores, di=0x9920 from the caller):
     modes 0-2 (0x1E645): VG+0x20 = 2538:0F1E
     modes 3-6 (0x1E6DF): VG+0x20 = 2538:107B
   targets: 2538:0F1E -> image 0x1E19E (lifted: nosym_1e19e)
            2538:107B -> image 0x1E2FB (lifted: nosym_1e2fb)
   two mode-dependent targets; the slot stays a passthrough. */
void dyn_far_9940(void)
{
    call_far_mem(l_ds, 0x9940); /* passthrough: mode-dependent target */
}
