#include "runtime.h"
#include "calls.h"

/* file 0x49E88  va 0x51F88  catalog 47F7:1F18  runtime 5007:1F18
 * Triton: SetLDT(sel) -- make sel the current LDT.
 * The lifted runtime keeps every LDT as a plain memory table (the VMM bank
 * descriptor tables at DS:A184), so loading it into the host CPU is a no-op;
 * only the bookkeeping matters. */
FAR void SetLDT(void)
{
    CsGuard cs_guard(0x5007);
    /* original prologue: push bp; mov bp,sp (55 89 e5) */
    push(l_bp);
    l_bp = l_sp;
    l_es = l_ds;
    l_fs = l_ds;
    l_gs = l_ds;
    uint16_t sel = mem16(l_ss, (uint16_t)(l_bp + 0x6));
    g.w_1f58 = sel;   /* current LDT selector */
    g.w_aebe = sel;
    /* lldt ax -- no host-side LDT to load */
    leave();
    ret_far(2);
    return; /* retf 0x2 */
}
