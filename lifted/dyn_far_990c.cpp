#include "runtime.h"
#include "calls.h"

/* slot DS:0x990c  size 6  (dword offset 0x990c, selector word 0x9910)
   (DATA public "VRVEC_RotateLamps")
   call sites: nosym_26e53, nosym_2751f (call_far32_mem)
   writes: unrolled fill 0x3629e-0x362b3 in the VRVEC_Init region:
     [0x9910]=[0x98f8]; [0x990c]=[es:0xc], [0x990e]=[es:0xe] (dword); es=[0x98f8]
   the list at [0x98f8]:0 lives in the vector engine module loaded at runtime
   (VRVECTWK.32 / VRVECLIN.32; see dyn_far_98fa)
   targets: unknown; the .32 engine modules are not embedded in ITSDEMO.EXE
   blocked: not statically resolvable; passthrough. */
void dyn_far_990c(void)
{
    call_far32_mem(l_ds, 0x990c); /* passthrough: target in external VRVEC engine */
}
