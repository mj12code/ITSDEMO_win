#include "runtime.h"
#include "calls.h"

/* slot DS:0x30ba  size 6  (dword offset 0x30ba, selector word 0x30be)
   (DATA public "RayFloorHorizLinesPtr")
   call sites: nosym_29104 (jmp_far32_mem)
   writes: InitFloor32 (0x29405, unit VR_Floor): default memcpy 6B DS:0x6504
     -> slot (55B0:DF1 at 0x29644), then [0x30ba]=[es:0x24], [0x30bc]=[es:0x26]
     at 0x29664/0x29667; es = seg of the VRFLR module loaded at runtime
   selector word = static template 0xF7ED (DS:0x6504+4; never written at runtime)
   targets: unknown; the .32 engine modules are not embedded in ITSDEMO.EXE
   blocked: not statically resolvable; passthrough. */
void dyn_far_30ba(void)
{
    jmp_far32_mem(l_ds, 0x30ba); /* passthrough: target in external VRFLR engine */
}
