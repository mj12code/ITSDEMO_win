#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x45423  PMUtil FastSqrt64 (handwritten); far, retf 8.
   The frame is push bp / mov bp,sp / leave (bytes 55 89 e5 at the start,
   c9 ca 08 00 at each exit). The qword argument is pushed low dword first,
   so bp+6 is the HIGH dword and bp+0xA the LOW dword.

   It is a table-seeded Newton (Babylonian) integer square root:
     * bsr/shrd/shrd fold the argument's leading-bit position and the two
       bits under it into an index into one of two CS-relative tables:
       the dword table at cs:3eb2 (file 0x455F2, 64 entries, 16.16 fixed
       point, used when the high dword is non-zero) and the word table at
       cs:3db2 (file 0x454F2, 128 entries, used when it is zero).  Both
       loads are [bx+disp16] with no index scaling, so the effective entry
       index is bx/4 and bx/2 respectively.
     * each step is ebx = (ebx + n/ebx) / 2 (div + add + rcr, where rcr by
       1 acts as shr because DIV clears CF on 286+).  Branch A runs three
       steps on the full edx:eax dividend, branch B two steps with edx=0.
   tmp/sim_fastsqrt.py models this and reproduces isqrt exactly for every
   n below 2^44 that the tables cover; the result is returned in EAX with
   EDX = EAX >> 16 (branch B only clears DX). */
FAR void FastSqrt64(void)
{
    CsGuard cs_guard(0x4984);
    push(l_bp);
    l_bp = l_sp;
    l_eax = mem32(l_ss, (uint16_t)(l_bp + 0x6)); /* high dword */
    bsr32(l_eax, l_ecx);
    if (l_zf)
        goto L_00045498;
    l_ebx = shrd32(l_ebx, l_eax, l_ecx);
    l_ebx = shrd32(l_ebx, l_ecx, 0x1e);
    l_bx = shl16(l_bx, (uint16_t)(int16_t)(0x2)); /* shl bx,2 (16-bit) */
    flags_log16(l_bx);
    l_ebx = mem32(l_cs, (uint16_t)(l_bx + 0x3eb2));
    l_edx = mem32(l_ss, (uint16_t)(l_bp + 0xa)); /* low dword */
    tmp32 = l_eax; l_eax = l_edx; l_edx = tmp32;    /* xchg eax,edx */
    l_esi = l_eax;
    l_edi = l_edx;
    div32_edx_eax(l_edx, l_eax, l_ebx);
    cpu.cf = 0; /* DIV clears CF on 286+, so rcr below is a plain shr */
    l_ebx = add32(l_ebx, l_eax);
    l_ebx = rcr32(l_ebx, 1);
    l_ebx = (uint32_t)(l_ebx | l_ebx);
    flags_log32(l_ebx);
    if (l_zf)
        goto L_0004548a;
    l_eax = l_esi;
    l_edx = l_edi;
    div32_edx_eax(l_edx, l_eax, l_ebx);
    cpu.cf = 0;
    l_ebx = add32(l_ebx, l_eax);
    l_ebx = rcr32(l_ebx, 1);
    l_ebx = (uint32_t)(l_ebx | l_ebx);
    flags_log32(l_ebx);
    if (l_zf)
        goto L_0004548a;
    l_eax = l_esi;
    l_edx = l_edi;
    div32_edx_eax(l_edx, l_eax, l_ebx);
    cpu.cf = 0;
    l_eax = add32(l_eax, l_ebx);
    l_eax = rcr32(l_eax, 1);
    l_edx = l_eax;
    l_edx = shr32(l_edx, 0x10);
    goto L_00045497;
L_0004548a:
    l_eax = l_ebx;
    l_edx = l_eax;
    l_edx = shr32(l_edx, 0x10);
L_00045497:
    leave();
    ret_far(8);
    return; /* retf 0x8 */
L_00045498:
    l_eax = mem32(l_ss, (uint16_t)(l_bp + 0xa)); /* low dword */
    bsr32(l_eax, l_ecx);
    if (l_zf)
        goto L_000454db;
    l_ebx = shrd32(l_ebx, l_eax, l_ecx);
    l_ebx = shrd32(l_ebx, l_ecx, 0x1e);
    l_bx = add16(l_bx, l_bx);                    /* add bx,bx (16-bit) */
    l_bx = mem16(l_cs, (uint16_t)(l_bx + 0x3db2));
    l_ecx = l_eax;
    l_edx = (uint32_t)(l_edx ^ l_edx);
    flags_log32(l_edx);
    div32_edx_eax(l_edx, l_eax, l_ebx);
    cpu.cf = 0;
    l_ebx = add32(l_ebx, l_eax);
    l_ebx = rcr32(l_ebx, 1);
    l_ebx = (uint32_t)(l_ebx | l_ebx);
    flags_log32(l_ebx);
    if (l_zf)
        goto L_000454e4;
    l_eax = l_ecx;
    l_edx = (uint32_t)(l_edx ^ l_edx);
    flags_log32(l_edx);
    div32_edx_eax(l_edx, l_eax, l_ebx);
    cpu.cf = 0;
    l_eax = add32(l_eax, l_ebx);
    l_eax = rcr32(l_eax, 1);
    l_dx = (uint16_t)(l_dx ^ l_dx);
    flags_log16(l_dx);
    leave();
    ret_far(8);
    return; /* retf 0x8 */
L_000454db:
    l_eax = (uint32_t)(l_eax ^ l_eax);
    flags_log32(l_eax);
    l_dx = (uint16_t)(l_dx ^ l_dx);
    flags_log16(l_dx);
    leave();
    ret_far(8);
    return; /* retf 0x8 */
L_000454e4:
    l_eax = l_ebx;
    l_edx = l_eax;
    l_edx = shr32(l_edx, 0x10);
    leave();
    ret_far(8);
    return; /* retf 0x8 */
}
