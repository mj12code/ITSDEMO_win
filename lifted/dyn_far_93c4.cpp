#include "runtime.h"
#include "calls.h"

/* slot DS:0x93c4  size 4  (offset,segment)  (DATA public "RndProc")
   call sites: VRWD_LightManager (x8, call_far_mem)
   writes: sole writer 0x18A (startup / Load32BitCode region): a PIC trick
     (call 0x184; pop bx; mov eax,[cs:bx-0xa]) loads the far-pointer immediate
     out of the preceding call 0x55b0:0x19f0 and stores it: mov [0x93c4],eax
   target: 0x55B0:0x19F0 = image linear 0x4F3F0, inside unit System (the
     Triton kernel; no publics). Host function: never lifted.
   single host target; the stub stays a passthrough. */
void dyn_far_93c4(void)
{
    call_far_mem(l_ds, 0x93c4); /* passthrough: target is a System-unit host routine */
}
