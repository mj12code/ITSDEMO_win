#include "runtime.h"
#include "calls.h"

/* slot DS:0x3096  size 6  (dword offset 0x3096, selector word 0x309a)
   (DATA public "FloorHorizLinesPtr")
   call sites: nosym_29104 (jmp_far32_mem)
   writes: InitFloor32 (0x29405, unit VR_Floor): default memcpy 6B DS:0x6504
     -> slot (55B0:DF1 at 0x2955a), then [0x3096]=[es:0x04], [0x3098]=[es:0x06]
     at 0x2957a/0x2957d; es = seg of the VRFLR module loaded at runtime
   selector word = static template 0xF7ED (DS:0x6504+4; never written at runtime)
   targets: unknown; the .32 engine modules are not embedded in ITSDEMO.EXE
   blocked: not statically resolvable; passthrough. */
void dyn_far_3096(void)
{
    jmp_far32_mem(l_ds, 0x3096); /* passthrough: target in external VRFLR engine */
}
