#include "runtime.h"
#include "calls.h"

/* file 0x390F3  PM_VESA VESA_SetBankOptimal (drop); far, retf 4.
   One dword argument at bp+6. The bank size is DS:9FE8 << 10. Returns in EAX
   the offset inside the bank (arg mod bank size). The VESA_SetBank call for a
   new bank is dropped. */
FAR void VESA_SetBankOptimal(void)
{
    enter(0x0);
    uint32_t arg = mem32(l_ss, static_cast<uint16_t>(l_bp + 0x6));
    uint32_t bank_size = static_cast<uint32_t>(g.w_9fe8) << 10;
    l_eax = arg % bank_size;
    leave();
    ret_far(4);
    return; /* retf 0x4 */
}
