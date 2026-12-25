#include "runtime.h"
#include "calls.h"

/* dynamic site: call far [di+0x20] (FF 5D 20 at file 0x5F89) inside
   D1_TritonLogo (file 0x5DE4, catalog 0000:5DE4); guarded by GameMusic != 0.
   identical chain to dyn_far_634b_di20 (see its header):
   Song DS:A1D8 -> [Song+0x14C2] driver far ptr (Mix_Wave DS:A29A /
   GUS_Wave DS:A270 / None_Wave DS:A2F8, set by InitDevice 0x3A245)
   -> di = [driver+0x16] vtable -> call far [di+0x20].
   [vtable+0x20] candidates: 0x40FCA (Mix), 0x40042 (GUS), 0x3D2B8 (None).
   NOTE: named dyn_far_5de4_di20 (function-start convention); the earlier
   placeholder name dyn_far_8b2e_di20 in call_far_at.md was wrong
   (0x8B2E is a label inside DS_PlaySequence, not this site). */
void dyn_far_5de4_di20(void)
{
    call_far_mem(l_ds, (uint16_t)(l_di + 0x20)); /* passthrough: Mix/GUS/None wave driver method */
}
