#include "runtime.h"
#include "calls.h"

/* slot DS:0x2ca2  size 4  (offset,segment)  (DATA public "RedrawProc")
   call sites: EditList, InputHandler (x2), nosym_11c22, nosym_139a0,
   nosym_141b3, RunDesktop (x6), VRM_MainMenu.
   writes: pairs (mov [0x2ca2],ax / mov [0x2ca4],dx) at
     0x11B5C: ax=0x68F  dx=0x193B -> 193B:068F = image 0x1193F
     0x13BEC: ax=0x203C dx=0x193B -> 193B:203C = image 0x132EC
     0x13C06: ax=0x212B dx=0x193B -> 193B:212B = image 0x133DB
     0x13BF2, 0x13ECB, 0x14037, 0x148C5: ax/dx loaded from data
     (dynamic; not statically provable)
   targets: 0x1193F (lifted: nosym_1193f), 0x132EC (lifted: nosym_132ec),
            0x133DB (lifted: nosym_133db); all in unit VR_Menu, not publics
   several candidates; the slot stays a passthrough. */
void dyn_far_2ca2(void)
{
    call_far_mem(l_ds, 0x2ca2); /* passthrough: several candidates */
}
