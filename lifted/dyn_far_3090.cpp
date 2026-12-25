#include "runtime.h"
#include "calls.h"

/* slot DS:0x3090  size 6  (dword offset 0x3090, selector word 0x3094)
   (DATA public "FloorInitPtr")
   call sites: nosym_29104 (call_far32_mem)
   writes: InitFloor32 (0x29405, unit VR_Floor): default memcpy 6B DS:0x6504
     -> slot (55B0:DF1 at 0x29534), then [0x3090]=[es:0x00], [0x3092]=[es:0x02]
     at 0x29553/0x29556; es = seg of the VRFLR module loaded at runtime
     ("VRFLRTWK.32" + VRFLR320/640/800.32 / VRFL1024.32, strings 0x293A7-0x293D7)
   selector word = static template 0xF7ED (DS:0x6504+4; never written at runtime)
   targets: unknown; the .32 engine modules are not embedded in ITSDEMO.EXE
   blocked: not statically resolvable; passthrough. */
void dyn_far_3090(void)
{
    call_far32_mem(l_ds, 0x3090); /* passthrough: target in external VRFLR engine */
}
