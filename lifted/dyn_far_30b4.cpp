#include "runtime.h"
#include "calls.h"

/* slot DS:0x30b4  size 6  (dword offset 0x30b4, selector word 0x30b8)
   (DATA public "RayFloorInitPtr")
   call sites: nosym_29104 (call_far32_mem)
   writes: InitFloor32 (0x29405, unit VR_Floor): default memcpy 6B DS:0x6504
     -> slot (55B0:DF1 at 0x2961d), then [0x30b4]=[es:0x20], [0x30b6]=[es:0x22]
     at 0x2963d/0x29640; es = seg of the VRFLR module loaded at runtime
     (module table skips entries [es:0x18]/[es:0x1c])
   selector word = static template 0xF7ED (DS:0x6504+4; never written at runtime)
   targets: unknown; the .32 engine modules are not embedded in ITSDEMO.EXE
   blocked: not statically resolvable; passthrough. */
void dyn_far_30b4(void)
{
    call_far32_mem(l_ds, 0x30b4); /* passthrough: target in external VRFLR engine */
}
