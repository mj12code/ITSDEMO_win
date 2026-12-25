#include "runtime.h"
#include "calls.h"

/* file 0x44FBC  PMUtil FindKeyword (win32 family, handwritten); far, retf 8.
   The frame is enter 0x602, 0 (bytes c8 02 06 00); the end is leave, retf 8
   (bytes c9 ca 08 00 at file 0x4505A). Two far arguments: the keyword Pascal
   string at bp+6/bp+8 (copied to the local at bp-0x102) and the file record
   at bp+0xa/bp+0xc. The body reads lines with 55B0:0A44 ReadLn into the
   buffer at bp-0x202 until 55B0:0B6F Eof, and for each line runs a five
   buffer pipeline (all five pointers are pushed at once at file 0x44FEE;
   each 2-arg callee consumes only its input pointer and reads its output
   pointer from the next pushed slot): KillComment (near 0x4F5D, 202 to 302),
   Rtrim (near 0x4DEF, 302 to 402), Ltrim (near 0x4D87, 402 to 502) and the
   uppercase helper Versaler (near 0x505E, 502 to 602). Then 55B0:100F
   compares the keyword with the buffer at bp-0x602 (ZF when equal). On a
   match, or when Eof was already true at the loop head, the file is tested
   with Eof once more and the flag byte at bp-1 becomes 1 only when the file
   is not at Eof; AL returns that flag, so a keyword found on the last line
   of the file still reports false. ReadLn leaves the file pointer on the
   stack and 55B0:08A4 consumes it. The lifted frame-only body never set AL,
   which made every keyword lookup fail and sent TSA_Load into an endless
   "Unknown command" loop at end of file. */
FAR void FindKeyword(void)
{
    CsGuard cs_guard(0x4984);
    enter(0x602);
    {
        uint8_t *kw = host_ptr(mem16(l_ss, (uint16_t)(l_bp + 8)), mem16(l_ss, (uint16_t)(l_bp + 6)));
        uint8_t *loc = host_ptr(l_ss, (uint16_t)(l_bp - 0x102));
        loc[0] = kw[0];
        for (int i = 0; i < (int)kw[0]; ++i) {
            loc[1 + i] = kw[1 + i];
        }
    }
    mem8(l_ss, (uint16_t)(l_bp - 1)) = 0;
    mem8(l_ss, (uint16_t)(l_bp - 0x202)) = 0; /* the line buffer starts empty */
L_00044fe0:
    tmp = mem16(l_ss, (uint16_t)(l_bp + 0xa));
    tmp2 = mem16(l_ss, (uint16_t)(l_bp + 0xc));
    push(tmp2);
    push(tmp);
    push(l_cs);
    push(0);
    nosym_4e56f(); /* Eof(f) */
    if (l_al) goto L_00045043;
    push(l_ss);
    push((uint16_t)(l_bp - 0x602));
    push(l_ss);
    push((uint16_t)(l_bp - 0x502));
    push(l_ss);
    push((uint16_t)(l_bp - 0x402));
    push(l_ss);
    push((uint16_t)(l_bp - 0x302));
    push(l_ss);
    push((uint16_t)(l_bp - 0x202));
    push(l_cs);
    push(0);
    KillComment(); /* 202 to 302 */
    push(l_cs);
    push(0);
    Rtrim(); /* 302 to 402 */
    push(l_cs);
    push(0);
    Ltrim(); /* 402 to 502 */
    push(l_cs);
    push(0);
    Versaler(); /* 502 to 602, uppercase */
    push(l_ss);
    push((uint16_t)(l_bp - 0x102));
    push(l_cs);
    push(0);
    nosym_4ea0f(); /* compare keyword with bp-0x602, ZF when equal */
    if (l_zf) goto L_00045043;
    tmp = mem16(l_ss, (uint16_t)(l_bp + 0xa));
    tmp2 = mem16(l_ss, (uint16_t)(l_bp + 0xc));
    push(tmp2);
    push(tmp);
    push(l_ss);
    push((uint16_t)(l_bp - 0x202));
    push(0xff);
    push(l_cs);
    push(0);
    nosym_4e444(); /* ReadLn(f, line); leaves the file pointer */
    push(l_cs);
    push(0);
    nosym_4e2a4(); /* consumes the leftover file pointer */
    goto L_00044fe0;
L_00045043:
    tmp = mem16(l_ss, (uint16_t)(l_bp + 0xa));
    tmp2 = mem16(l_ss, (uint16_t)(l_bp + 0xc));
    push(tmp2);
    push(tmp);
    push(l_cs);
    push(0);
    nosym_4e56f(); /* Eof(f) */
    if (!l_al) {
        mem8(l_ss, (uint16_t)(l_bp - 1)) = 1;
    }
    l_al = mem8(l_ss, (uint16_t)(l_bp - 1));
    leave();
    ret_far(8);
    return; /* retf 8 */
}
