#include "runtime.h"
#include "calls.h"

/* file 0x48D6C  va 0x50E6C  catalog 47F7:0DFC  runtime 5007:0DFC
   PM Move32 (handwritten, PM unit); far, retf 0x10.
   The frame is push bp, mov bp,sp, push ds (bytes 55 89 e5 1e); the end is
   pop ds, leave, retf 0x10 (bytes 1f c9 ca 10 00 at file 0x48DC7).
   Arguments: the count longint at bp+6; the destination far pointer is the
   32-bit offset at bp+0xA with the selector at bp+0xE; the source far pointer
   is the 32-bit offset at bp+0x10 with the selector at bp+0x14.

   Lifted faithfully: a signed count <= 0 does nothing (ES left unchanged).
   Otherwise DS=src_sel, ES=dst_sel. When the selectors are equal and
   src_off < dst_off < src_off+count the ranges overlap forward, so the copy
   runs high-to-low (std; rep a32 movsb). Otherwise it runs low-to-high:
   count/4 dwords (rep a32 movsd) then the count&3 tail bytes (rep a32 movsb).
   DS is restored by pop ds, so only ES is left changed. */
FAR void Move32(void)
{
    CsGuard cs_guard(0x5007);
    push(l_bp);
    l_bp = l_sp;
    push(l_ds);
    l_ecx = mem32(l_ss, (uint16_t)(l_bp + 0x6)); /* count */
    l_ecx = (uint32_t)(l_ecx | l_ecx);
    flags_log32(l_ecx);
    if ((l_zf || (l_sf != l_of))) goto L_00048dc7; /* jng: signed count <= 0 */
    l_ax = mem16(l_ss, (uint16_t)(l_bp + 0x14));   /* src_sel */
    l_bx = mem16(l_ss, (uint16_t)(l_bp + 0xe));    /* dst_sel */
    l_ds = l_ax;
    l_es = l_bx;
    l_esi = mem32(l_ss, (uint16_t)(l_bp + 0x10));  /* src_off */
    l_edi = mem32(l_ss, (uint16_t)(l_bp + 0xa));   /* dst_off */
    l_df = 1;                                      /* cld */
    flags_sub16(l_ax, l_bx);
    if (!l_zf) goto L_00048db1;                    /* selectors differ -> forward */
    flags_sub32(l_esi, l_edi);
    if ((l_sf == l_of)) goto L_00048db1;           /* src_off >= dst_off -> forward */
    l_edx = l_esi;
    l_edx = add32(l_edx, l_ecx);
    flags_sub32(l_edx, l_edi);
    if ((l_zf || (l_sf != l_of))) goto L_00048db1; /* src+count <= dst -> forward */
    l_esi = add32(l_esi, l_ecx);                   /* overlap: copy high-to-low */
    l_esi = dec32(l_esi);
    l_edi = add32(l_edi, l_ecx);
    l_edi = dec32(l_edi);
    l_df = -1;                                     /* std */
    rep_movsb_a32(l_ds, l_esi, l_es, l_edi, l_cx);
    l_df = 1;                                      /* cld */
    goto L_00048dc7;
L_00048db1:
    l_ecx = shr32(l_ecx, 0x2);
    if (l_zf) goto L_00048dbb;
    rep_movsd32(l_ds, l_esi, l_es, l_edi, l_ecx);
L_00048dbb:
    l_cx = mem16(l_ss, (uint16_t)(l_bp + 0x6));    /* count low word */
    l_cx = (uint16_t)(l_cx & 0x3);
    flags_log16(l_cx);
    if (l_zf) goto L_00048dc7;
    rep_movsb_a32(l_ds, l_esi, l_es, l_edi, l_cx);
L_00048dc7:
    l_ds = pop();
    leave();
    ret_far(16);
    return; /* retf 0x10 */
}
