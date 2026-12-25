#include "runtime.h"
#include "calls.h"

/* slot DS:0x993c  size 4  (offset,segment)  = VG+0x1C (VG struct at DS:0x9920)
   call sites: D1_Menu (x9), CharacterDemo1 (x2), D1_EndText (x4),
   FastClipText, FastText, MiniText, nosym_114b6, nosym_12171 (x2),
   nosym_1287f, nosym_14d97, nosym_14c01, nosym_14f58 (x2),
   RedrawObject (x3), RenderSupervision (x2), VRM_GameTextDraw (x3),
   WriteSpriteTruncated, WriteShadeSprite.
   writes: VRW_TweakInit (image 0x1E42F = 2538:11AF, public) fills the VG
   callback block with per-mode far-pointer tables (ES-prefixed [di+disp]
   stores, di=0x9920 from the caller):
     modes 0-2 (0x1E645): VG+0x1C = 2538:06EA
     modes 3-6 (0x1E6DF): VG+0x1C = 2538:09A8
   targets: 2538:06EA -> image 0x1D96A (lifted: nosym_1d96a)
            2538:09A8 -> image 0x1DC28 (lifted: nosym_1dc28)
   two mode-dependent targets; the slot stays a passthrough. */
void dyn_far_993c(void)
{
    call_far_mem(l_ds, 0x993c); /* passthrough: mode-dependent target */
}
