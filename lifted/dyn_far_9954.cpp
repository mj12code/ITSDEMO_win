#include "runtime.h"
#include "calls.h"

/* slot DS:0x9954  size 4  (offset,segment)  = VG+0x34 (VG struct at DS:0x9920)
   call sites: nosym_112b0 (x4), nosym_116c8, nosym_14f58,
   VRM_UpdateStatusBar (x4).
   writes: VRW_TweakInit (image 0x1E42F = 2538:11AF, public) fills the VG
   callback block with per-mode far-pointer tables (ES-prefixed [di+disp]
   stores, di=0x9920 from the caller). VG+0x34 is written last, after the
   +0x30 entry:
     modes 0-2 (0x1E645): VG+0x34 = 2538:0E2D
     modes 3-6 (0x1E6DF): VG+0x34 = 2538:0EAB
   targets: 2538:0E2D -> image 0x1E0AD (lifted: nosym_1e0ad)
            2538:0EAB -> image 0x1E12B (lifted: nosym_1e12b)
   two mode-dependent targets; the slot stays a passthrough. */
void dyn_far_9954(void)
{
    call_far_mem(l_ds, 0x9954); /* passthrough: mode-dependent target */
}
