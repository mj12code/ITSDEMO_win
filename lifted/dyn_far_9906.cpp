#include "runtime.h"
#include "calls.h"

/* slot DS:0x9906  size 6  (dword offset 0x9906, selector word 0x990a)
   (DATA public "VRVEC_SetScreenModulo")
   call sites: VRVEC_SetModulo (call_far32_mem)
   writes: unrolled fill 0x36282-0x36298 in the VRVEC_Init region:
     [0x990a]=[0x98f8]; [0x9906]=[es:8], [0x9908]=[es:0xa] (dword); es=[0x98f8]
   the list at [0x98f8]:0 lives in the vector engine module loaded at runtime
   (VRVECTWK.32 / VRVECLIN.32; see dyn_far_98fa)
   targets: unknown; the .32 engine modules are not embedded in ITSDEMO.EXE
   blocked: not statically resolvable; passthrough. */
void dyn_far_9906(void)
{
    call_far32_mem(l_ds, 0x9906); /* passthrough: target in external VRVEC engine */
}
