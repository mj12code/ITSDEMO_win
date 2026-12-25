#include "runtime.h"
#include "calls.h"

/* slot DS:0x30ae  size 6  (dword offset 0x30ae, selector word 0x30b2)
   (DATA public "HorizLines3DPtr")
   call sites: nosym_29104 (jmp_far32_mem)
   writes: InitFloor32 (0x29405, unit VR_Floor): default memcpy 6B DS:0x6504
     -> slot (55B0:DF1 at 0x295f6), then [0x30ae]=[es:0x14], [0x30b0]=[es:0x16]
     at 0x29616/0x29619; es = seg of the VRFLR module loaded at runtime
   selector word = static template 0xF7ED (DS:0x6504+4; never written at runtime)
   targets: unknown; the .32 engine modules are not embedded in ITSDEMO.EXE
   blocked: not statically resolvable; passthrough. */
void dyn_far_30ae(void)
{
    jmp_far32_mem(l_ds, 0x30ae); /* passthrough: target in external VRFLR engine */
}
