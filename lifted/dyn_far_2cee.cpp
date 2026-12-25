#include "runtime.h"
#include "calls.h"

/* slot DS:0x2cee  size 6  (dword offset 0x2cee, selector word 0x2cf2)
   (DATA public "VRSPR_DrawObject")
   call sites: SSRVC_DrawObject (call_far32_mem)
   writes: sole fill 0x1f351-0x1f365 inside VRSPR_Init (0x1F204):
     [0x2cf2]=[0x2cec]; [0x2cee]=[es:0], [0x2cf0]=[es:2] (dword); es=[0x2cec]
     [0x2cec] = segment of the VRSPR module loaded at runtime
     (VRSPRTWK.32 + VRSPR640/800/1024.32, strings 0x1F173-0x1F1C6; written
     by loader 55B0:F1E; no direct stores to [0x2cec])
   targets: run 302 reads B208:00001CC0 (VRSPR320, registered). SSRVC did not call it.
   passthrough. */
void dyn_far_2cee(void)
{
    call_far32_mem(l_ds, 0x2cee); /* passthrough: target in external VRSPR engine */
}
