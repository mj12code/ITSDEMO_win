#include "runtime.h"
#include "calls.h"

/* dynamic site: call far [di+0x20] (FF 5D 20 at file 0x653F) inside
   CharacterDemo1 (file 0x634B, catalog 0000:634B); guarded by GameMusic != 0.
   chain: ds16(0xa1d8) = Song (DATA DS:A1D8) -> far ptr at [Song+0x14C2]
     -> di = [driver+0x16] (vtable ptr) -> call far [di+0x20];
     the driver far ptr (es:di) is pushed as the far arg (handler does
     les di,[bp+6] ... retf 4).
   [Song+0x14C2] sole writer: InitDevice (0x3A245, catalog 3A1F:0055):
     mode 1/2 -> Mix_Wave DS:A29A; 0x80 -> GUS_Wave DS:A270; 0xFF -> None_Wave DS:A2F8.
   [obj+0x16] vtable installed by registration fn 0x4168D (audio driver
     segment 40A0): push vtable DS:19CC (Mix) / DS:1964 (GUS) / DS:1A1C (None);
     ctor calls host unit 55B0:548 with di=0x16 (host unit not in image).
   [vtable+0x20] candidates (selector 0x4528 -> catalog 3D18, linear base 0x3D180):
     Mix_Wave  3D18:3E4A = linear 0x40FCA (clears [obj+4], then
               mov di,[es:di+0x16]; call far [di+0x1C]; retf 4)
     GUS_Wave  3D18:2EC2 = linear 0x40042 (enter 0x22; les di,[bp+6])
     None_Wave 3D18:0138 = linear 0x3D2B8 (empty method: push bp; leave; retf 4)
   all three verified clean function entries; dispatch is runtime-selected
   (driver mode), so passthrough preserves semantics. */
void dyn_far_634b_di20(void)
{
    call_far_mem(l_ds, (uint16_t)(l_di + 0x20)); /* passthrough: Mix/GUS/None wave driver method */
}
