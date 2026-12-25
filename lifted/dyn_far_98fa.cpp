#include "runtime.h"
#include "calls.h"

/* slot DS:0x98fa  size 6  (dword offset 0x98fa, selector word 0x98fe)
   (DATA public "VRVEC_FrameInit")
   call sites: VRVEC_CameraReset, VRVEC_InitFrame (call_far32_mem)
   writes: unrolled fill 0x3624B-0x3625F in the VRVEC_Init region:
     [0x98fa]=[es:0], [0x98fc]=[es:2] (dword), [0x98fe]=[0x98f8]; es=[0x98f8]
     sole writer of [0x98f8]: 0x3610A (ax = result of call 4984:0617)
   the list at [0x98f8]:0 lives in the vector engine module loaded at runtime
   (VRVECTWK.32 / VRVECLIN.32, strings at 0x36110/0x3611C; module far pointer
   kept at [0x98f4]:[0x98f6], written by loader 55B0:F1E)
   targets: unknown; the .32 engine modules are not embedded in ITSDEMO.EXE
   blocked: not statically resolvable; passthrough. */
void dyn_far_98fa(void)
{
    call_far32_mem(l_ds, 0x98fa); /* passthrough: target in external VRVEC engine */
}
