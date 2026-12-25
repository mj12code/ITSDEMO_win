#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x588B  va 0xD98B  catalog 0000:588B  runtime 0810:588B */
/* near ret */
#define l_bp_2 mem16(l_ss, (uint16_t)(l_bp - 0x2))
#define l_bp_4 mem16(l_ss, (uint16_t)(l_bp - 0x4))
void D1_Time(void)
{
    CsGuard cs_guard(0x0810);
    /* The real machine advances D1_TickTockTime from the IRQ0-driven timer
       while the guest spins on this function (D1_TritonLogo's waits); the
       host services the AddTimerProc table at this seam. */
    HostServiceTimers();
    enter(0x4);
    flags_sub8(g.GameMusic, 0x0);
    if (l_zf) goto L_000058b4;
    tmp = ds16(0xa1d8);
    tmp2 = ds16((uint16_t)(0xa1d8 + 2));
    l_es = tmp2;
    l_di = tmp;
    l_ax = mem16(l_es, (uint16_t)(l_di + 0xc));
    l_dx = mem16(l_es, (uint16_t)(l_di + 0xe));
    l_cx = 0x176;
    l_bx = (uint16_t)(l_bx ^ l_bx);
    flags_log16(l_bx);
    push(l_cs);
    push(0);
    nosym_4e846(); /* dx:ax, bx:cx */
    l_bp_4 = l_ax;
    l_bp_2 = l_dx;
    goto L_000058c1;
L_000058b4:
    l_ax = g.D1_TickTockTime;
    l_dx = g.w_29d8;
    l_bp_4 = l_ax;
    l_bp_2 = l_dx;
L_000058c1:
    l_ax = l_bp_4;
    l_dx = l_bp_2;
    leave();
    ret_near(0);
    return; /* ret */
}
#undef l_bp_2
#undef l_bp_4
