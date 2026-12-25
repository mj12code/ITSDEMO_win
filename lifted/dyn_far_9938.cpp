#include "runtime.h"
#include "calls.h"

/* slot DS:0x9938  size 4  (offset,segment)  = VG+0x18 (VG struct at DS:0x9920)
   call sites: RedrawObject (x7), nosym_116c8 (x8), DrawTextButton (x2),
   RunDesktop (x2).
   writes: VRW_TweakInit (image 0x1E42F = 2538:11AF, public) fills the VG
   callback block with per-mode far-pointer tables (ES-prefixed [di+disp]
   stores, di=0x9920 from the caller):
     modes 0-2 (0x1E645): VG+0x18 = 2538:0BFA
     modes 3-6 (0x1E6DF): VG+0x18 = 2538:0BFA
   targets: 2538:0BFA -> image 0x1DE7A (VR_WTWEK unit, not a public)
   lifted: nosym_1de7a */
void dyn_far_9938(void)
{
    push(l_cs);
    push(0);
    nosym_1de7a(); /* @ */
}
