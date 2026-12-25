#include "runtime.h"
#include "calls.h"

/* slot DS:0x309c  size 6  (dword offset 0x309c, selector word 0x30a0)
   (DATA public "CeilingInitPtr")
   call sites: nosym_29104 (call_far32_mem)
   writes: InitFloor32 (0x29405, unit VR_Floor): default memcpy 6B DS:0x6504
     -> slot (55B0:DF1 at 0x29581), then [0x309c]=[es:0x08], [0x309e]=[es:0x0a]
     at 0x295a1/0x295a4; es = seg of the VRFLR module loaded at runtime
   selector word = static template 0xF7ED (DS:0x6504+4; never written at runtime)
   targets: unknown; the .32 engine modules are not embedded in ITSDEMO.EXE
   blocked: not statically resolvable; passthrough. */
void dyn_far_309c(void)
{
    call_far32_mem(l_ds, 0x309c); /* passthrough: target in external VRFLR engine */
}
