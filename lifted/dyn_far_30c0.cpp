#include "runtime.h"
#include "calls.h"

/* slot DS:0x30c0  size 6  (dword offset 0x30c0, selector word 0x30c4)
   (DATA public "RayCeilingInitPtr")
   call sites: nosym_29104 (call_far32_mem)
   writes: InitFloor32 (0x29405, unit VR_Floor): default memcpy 6B DS:0x6504
     -> slot (55B0:DF1 at 0x2966b), then [0x30c0]=[es:0x28], [0x30c2]=[es:0x2a]
     at 0x2968b/0x2968e; es = seg of the VRFLR module loaded at runtime
   selector word = static template 0xF7ED (DS:0x6504+4; never written at runtime)
   targets: unknown; the .32 engine modules are not embedded in ITSDEMO.EXE
   blocked: not statically resolvable; passthrough. */
void dyn_far_30c0(void)
{
    call_far32_mem(l_ds, 0x30c0); /* passthrough: target in external VRFLR engine */
}
