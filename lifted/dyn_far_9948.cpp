#include "runtime.h"
#include "calls.h"

/* slot DS:0x9948  size 4  (offset,segment)  = VG+0x28 (VG struct at DS:0x9920)
   call sites: nosym_11694, nosym_139a0, RemoveMouse.
   writes: VRW_TweakInit (image 0x1E42F = 2538:11AF, public) fills the VG
   callback block with per-mode far-pointer tables (ES-prefixed [di+disp]
   stores, di=0x9920 from the caller):
     modes 0-2 (0x1E645): VG+0x28 = 2538:1008
     modes 3-6 (0x1E6DF): VG+0x28 = 2538:1131
   targets: 2538:1008 -> image 0x1E288 (lifted: nosym_1e288)
            2538:1131 -> image 0x1E3B1 (lifted: nosym_1e3b1)
   two mode-dependent targets; the slot stays a passthrough. */
void dyn_far_9948(void)
{
    call_far_mem(l_ds, 0x9948); /* passthrough: mode-dependent target */
}
