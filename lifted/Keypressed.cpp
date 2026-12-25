#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x42262  va 0x4A362  catalog 4174:0B22  runtime 4984:0B22 */
/* far retf */
#define l_bp_1 mem8(l_ss, (uint16_t)(l_bp - 0x1))
FAR void Keypressed(void)
{
    CsGuard cs_guard(0x4984);
    /* The real machine's IRQ0 timer fires while the guest spins on this BIOS
       keyboard poll (D1_EndText's wait loops call D1_TestQuit -> Keypressed
       with no SetPage seam); the host services the AddTimerProc table here.
       In the walking scene Keypressed is only the ~2/frame key-drain poll, so
       the extra clock advance is negligible. */
    HostServiceTimers();
    enter(0x2);
    l_ax = g.KBP1;
    flags_sub16(l_ax, g.KBP2);
    l_al = 0x0;
    if (l_zf) goto L_00042272;
    l_ax = inc16(l_ax);
L_00042272:
    l_bp_1 = l_al;
    l_al = l_bp_1;
    leave();
    ret_far(0);
    return; /* retf */
}
#undef l_bp_1
