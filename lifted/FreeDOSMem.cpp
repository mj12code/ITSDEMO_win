#include "runtime.h"
#include "calls.h"

/* file 0x41D57 (PMUtil FreeDOSMem). The far pointer of the caller's pointer
   variable is on the stack: offset at bp+6, segment at bp+8. The EXE body does
   les di,[bp+6] and clears the pointer at es:[di] / es:[di+2] after releasing the
   block; this port hands out no DOS block, so it only clears the pointer.
   retf 4 (the var pointer; the return address is popped by ret_far). */
FAR void FreeDOSMem(void)
{
    enter(0);
    const uint16_t var_off = mem16(l_ss, static_cast<uint16_t>(l_bp + 0x6));
    const uint16_t var_seg = mem16(l_ss, static_cast<uint16_t>(l_bp + 0x8));
    DosMemFreeSeg(mem16(var_seg, static_cast<uint16_t>(var_off + 2)));
    mem16(var_seg, var_off) = 0;
    mem16(var_seg, static_cast<uint16_t>(var_off + 2)) = 0;
    leave();
    ret_far(4);
    return; /* retf 4 */
}
