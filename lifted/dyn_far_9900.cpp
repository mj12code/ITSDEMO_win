#include "runtime.h"
#include "calls.h"

/* slot DS:0x9900  size 6  (dword offset 0x9900, selector word 0x9904)
   (DATA public "VRVEC_DrawObj32")
   call sites: VRVEC_Draw, VSRVC_DrawObject (call_far32_mem)
   writes: unrolled fill 0x36266-0x3627B in the VRVEC_Init region:
     [0x9904]=[0x98f8]; [0x9900]=[es:4], [0x9902]=[es:6] (dword); es=[0x98f8]
   the list at [0x98f8]:0 lives in the vector engine module loaded at runtime
   (VRVECTWK.32 / VRVECLIN.32; see dyn_far_98fa)
   targets: unknown; the .32 engine modules are not embedded in ITSDEMO.EXE
   blocked: not statically resolvable; passthrough. */
void dyn_far_9900(void)
{
    call_far32_mem(l_ds, 0x9900); /* passthrough: target in external VRVEC engine */
}
