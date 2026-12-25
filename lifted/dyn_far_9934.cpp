#include "runtime.h"
#include "calls.h"

/* slot DS:0x9934  size 4  (offset,segment)  = VG+0x14 (VG struct at DS:0x9920)
   call sites: RedrawObject (x12), RenderSupervision (x4); each site pushes
   8 words (x1,y1,x2,y2,+4 control words) before the call.
   writes: VRW_TweakInit (image 0x1E42F = 2538:11AF, public) fills the VG
           callback block (VG+0x14..VG+0x34) with per-mode far-pointer
           tables (ES-prefixed [di+disp] stores, di=0x9920 from the caller):
             modes 0-2 (0x1E645): VG+0x14 = 2538:0000
             modes 3-6 (0x1E6DF): VG+0x14 = 2538:0000
           TweakInit is called from 0x5216, 0xCC6 (TVR_Init), 0x5216, 0x5AD9
           with di=0x9920; the slot block is zero-filled at startup
           (nosym_39078 -> 55B0:207E rep stosb).
   targets: 2538:0000 -> image 0x1D280 (VR_WTWEK unit entry, not a public)
   lifted: nosym_1d280 (rectangle draw: validates x1<=x2 and y1<=y2, draws
           the four edges via near helpers; [bp+6]&3 selects pen style,
           [bp+6]&4 doubles the edges) */
void dyn_far_9934(void)
{
    push(l_cs);
    push(0);
    nosym_1d280(); /* @ */
}
