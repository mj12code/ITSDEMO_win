#include "runtime.h"
#include "calls.h"

/* file 0x48F38  va 0x51038  catalog 47F7:1128  runtime 5007:1128 */
/* far retf 0x2; arg a_bp_6 = segment handle. lsl eax,ax: the 32-bit segment
 * limit of the LDT entry in DX:AX. SetSegLenType (0x48CD1) stores the limit
 * pre-scaled by >>12 when entry+6 bit 7 (granularity) is set, so rebuild:
 * limit = (entry+6 bits 0-3)<<16 | entry+0, scaled <<12|0xFFF when gran. */
#define a_bp_6 mem16(l_ss, (uint16_t)(l_bp + 0x6))
FAR void GetSegLen(void)
{
    CsGuard cs_guard(0x5007);
    push(l_bp);
    l_bp = l_sp;
    l_ax = a_bp_6;
    uint32_t limit = 0;
    if (g.w_aa8e != 0) {
        uint8_t *entry = host_ptr32(g.w_aa8e, static_cast<uint32_t>(l_ax & 0xFFF8u));
        limit = (static_cast<uint32_t>(entry[6] & 0x0F) << 16) |
                *reinterpret_cast<uint16_t *>(entry);
        if (entry[6] & 0x80)
            limit = (limit << 12) | 0xFFF;
    }
    /* lsl with an unusable selector leaves eax unchanged; unknown here. */
    l_eax = limit;
    l_edx = l_eax;
    l_edx = (uint32_t)(l_edx >> 0x10);
    leave();
    ret_far(2);
    return; /* retf 0x2 */
}
#undef a_bp_6
