#include "runtime.h"
#include "calls.h"

/* slot DS:0x30a8  size 6  (dword offset 0x30a8, selector word 0x30ac)
   (DATA public "Init3DPtr")
   call sites: nosym_29104 (call_far32_mem)
   writes: InitFloor32 (0x29405, unit VR_Floor): default memcpy 6B DS:0x6504
     -> slot (55B0:DF1 at 0x295cf), then [0x30a8]=[es:0x10], [0x30aa]=[es:0x12]
     at 0x295ef/0x295f2; es = seg of the VRFLR module loaded at runtime
   selector word = static template 0xF7ED (DS:0x6504+4; never written at runtime)
   targets: unknown; the .32 engine modules are not embedded in ITSDEMO.EXE
   blocked: not statically resolvable; passthrough. */
void dyn_far_30a8(void)
{
    call_far32_mem(l_ds, 0x30a8); /* passthrough: target in external VRFLR engine */
}
