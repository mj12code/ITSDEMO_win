#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x42E95  va 0x4AF95  catalog 4174:1755  runtime 4984:1755 */
/* far retf 0x4 */
/* args a_bp_6, a_bp_8 */
#define a_bp_6 mem16(l_ss, (uint16_t)(l_bp + 0x6))
#define a_bp_8 mem16(l_ss, (uint16_t)(l_bp + 0x8))
#define l_bp_2 mem16(l_ss, (uint16_t)(l_bp - 0x2))
FAR void RemoveTimerProc(void)
{
    CsGuard cs_guard(0x4984);
    enter(0x2);
    push(a_bp_8);
    push(a_bp_6);
    push(0);
    nosym_42d28();
    l_bp_2 = l_ax;
    push(l_cs);
    push(0);
    PushIRQState();
    l_ax = g.w_1b8a;
    l_ax = dec16(l_ax);
    flags_sub16(l_ax, l_bp_2);
    if ((l_zf || (l_sf != l_of))) goto L_00042eda;
    l_ax = l_bp_2;
    l_ax = inc16(l_ax);
    l_di = imul16(l_ax, (uint16_t)(int16_t)(0x12));
    l_di = add16(l_di, 0xa7b2);
    push(l_ds);
    push(l_di);
    l_di = imul16(l_bp_2, (uint16_t)(int16_t)(0x12));
    l_di = add16(l_di, 0xa7b2);
    push(l_ds);
    push(l_di);
    l_ax = g.w_1b8a;
    l_ax = sub16(l_ax, l_bp_2);
    l_ax = dec16(l_ax);
    l_ax = imul16(l_ax, (uint16_t)(int16_t)(0x12));
    push(l_ax);
    push(l_cs);
    push(0);
    nosym_4fa5a();
L_00042eda:
    g.w_1b8a = dec16(g.w_1b8a);
    push(l_cs);
    push(0);
    PopIRQState();
    /* ホスト側スロットも解除する(ゲストの登録表が正なので AddTimerProc 側は
       表を見て再登録を判定する)。見つからなかった場合は l_bp_2=0xFFFF。 */
    if (l_bp_2 != 0xffff)
        HostRemoveTimerProc(a_bp_8, a_bp_6);
    flags_sub16(g.w_1b8a, (uint16_t)(int16_t)(0x0));
    if (!l_zf) goto L_00042eed;
    push(0);
    nosym_42ce0();
L_00042eed:
    leave();
    ret_far(4);
    return; /* retf 0x4 */
}
#undef a_bp_6
#undef a_bp_8
#undef l_bp_2
