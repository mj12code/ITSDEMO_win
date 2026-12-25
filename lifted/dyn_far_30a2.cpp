#include "runtime.h"
#include "calls.h"

/* slot DS:0x30a2  size 6  (dword offset 0x30a2, selector word 0x30a6)
   (DATA public "CeilingHorizLinesPtr")
   call sites: nosym_29104 (jmp_far32_mem)
   writes: InitFloor32 (0x29405, unit VR_Floor): default memcpy 6B DS:0x6504
     -> slot (55B0:DF1 at 0x295a8), then [0x30a2]=[es:0x0c], [0x30a4]=[es:0x0e]
     at 0x295c8/0x295cb; es = seg of the VRFLR module loaded at runtime
   selector word = static template 0xF7ED (DS:0x6504+4; never written at runtime)
   targets: unknown; the .32 engine modules are not embedded in ITSDEMO.EXE
   blocked: not statically resolvable; passthrough. */
void dyn_far_30a2(void)
{
    jmp_far32_mem(l_ds, 0x30a2); /* passthrough: target in external VRFLR engine */
}
