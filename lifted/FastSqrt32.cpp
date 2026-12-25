#include "runtime.h"
#include "calls.h"

/* file 0x452CD  va 0x4D3CD  catalog 4174:3B8D  runtime 4984:3B8D
   PMUtil FastSqrt32 (handwritten); far, retf 4.
   The frame is push bp / mov bp,sp / leave (bytes 55 89 e5 at the start,
   c9 ca 04 00 at each exit). The one dword argument is at bp+6. The result
   is the dword in EAX.

   Table-seeded Newton (Babylonian) integer square root, lifted faithfully:
     * bsr/shrd/shrd fold the argument's leading-bit position and the two
       bits under it into a word index into the CS-relative table at
       cs:3bdf (file 0x4531F, 128 words, already present in the loaded
       image; cs 4984 -> linear 49840+3bdf = 4D41F = 4531F+8100).
     * two steps ebx = (ebx + x/ebx) / 2 (div + add + rcr; rcr by 1 acts as
       shr because DIV clears CF on 286+, and the add re-sets CF for the
       33-bit sum). Returns 0 when x == 0, or when the first step yields 0. */
FAR void FastSqrt32(void)
{
    CsGuard cs_guard(0x4984);
    push(l_bp);
    l_bp = l_sp;
    l_eax = mem32(l_ss, (uint16_t)(l_bp + 0x6)); /* x */
    bsr32(l_eax, l_ecx);                         /* ecx = index of MSB of x */
    if (l_zf)
        goto L_00045311;                         /* x == 0 */
    l_ebx = shrd32(l_ebx, l_eax, l_ecx);
    l_ebx = shrd32(l_ebx, l_ecx, 0x1e);
    l_bx = add16(l_bx, l_bx);                    /* add bx,bx (16-bit) */
    l_bx = mem16(l_cs, (uint16_t)(l_bx + 0x3bdf)); /* y0 = table word */
    l_ecx = l_eax;                               /* ecx = x */
    l_edx = (uint32_t)(l_edx ^ l_edx);
    flags_log32(l_edx);
    div32_edx_eax(l_edx, l_eax, l_ebx);          /* eax = x / y0 */
    cpu.cf = 0;                                  /* DIV clears CF on 286+ */
    l_ebx = add32(l_ebx, l_eax);                 /* y0 + x/y0 */
    l_ebx = rcr32(l_ebx, 1);                     /* y1 = (y0 + x/y0) / 2 */
    l_ebx = (uint32_t)(l_ebx | l_ebx);
    flags_log32(l_ebx);
    if (l_zf)
        goto L_00045318;                         /* y1 == 0 */
    l_eax = l_ecx;                               /* x */
    l_edx = (uint32_t)(l_edx ^ l_edx);
    flags_log32(l_edx);
    div32_edx_eax(l_edx, l_eax, l_ebx);          /* eax = x / y1 */
    cpu.cf = 0;
    l_eax = add32(l_eax, l_ebx);                 /* x/y1 + y1 */
    l_eax = rcr32(l_eax, 1);                     /* y2 = (y1 + x/y1) / 2 */
    leave();
    ret_far(4);
    return; /* retf 4 */
L_00045311:
    l_eax = (uint32_t)(l_eax ^ l_eax);
    flags_log32(l_eax);
    leave();
    ret_far(4);
    return; /* retf 4 */
L_00045318:
    l_eax = l_ebx;
    leave();
    ret_far(4);
    return; /* retf 4 */
}
