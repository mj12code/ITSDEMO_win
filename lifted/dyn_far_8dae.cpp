#include "runtime.h"
#include "calls.h"

/* slot DS:0x8dae  size 6  (dword offset 0x8dae, selector word 0x8db2)
   (DATA public "GroundCode", symbols 4FAC:8DAE; adjacent slots:
    DrawZLine DS:0x8db4 (called at 0x28DB0 in DrawGround), GroundObjTab DS:0x8dba)
   call sites: DrawGround L_00028d6e (call_far32_mem); DrawZLine call at 0x28db0
   static bytes at DS:0x8dae are not a far pointer (D3 80 FB 02 73 16)
   writes: none found in ITSDEMO.EXE: no disp16 store, no base+disp16 modrm
     (full-image modrm scan finds only the two call sites and GroundObjTab
     [bx+0x8dba] data accesses), no imm16 0x8d00 base setup; the slot must be
     filled at runtime (ground renderer installed by the external engine or
     the map/level loader via a non-static path)
   targets: unknown; not statically resolvable; passthrough. */
void dyn_far_8dae(void)
{
    call_far32_mem(l_ds, 0x8dae); /* passthrough: target unknown (runtime-installed ground renderer) */
}
