#include "runtime.h"
#include "calls.h"

/* slot CS:0x0849+si  (jmp far [cs:si+0x849], 2E FF A4 49 08 at file 0x298C4;
   named dyn_far_29912 per develop/analysis/procedures/call-far.md; si = (dx&3)<<1 in {0,2,4,6})
   call site: nosym_2979c tail (cylinder-map renderer dispatch)
   table: code segment 0x2908 (catalog 2979:000C), CS:0x849 = file 0x298C9;
     static words 0x0851 0x0884 0x0873 0x0862 0x6764 form four overlapping
     (offset,segment) pairs; the offsets are plausible intra-segment values
     but the segments (0x0884/0x0873/0x0862/0x6764) are not valid code
     segments; the four 17-byte 32-bit stub templates at CS:0x851-0x8C8
     (mov cl,[fs:ebx] ... add edi,0xF34; dec dx; jnz) are JIT code templates
   writes: no static writer: the byte pair 49 08 occurs in the image only at
     the jmp itself (plus far call imm32 operands); the table is patched at
     runtime (JIT cylinder-map renderer installed via CylMapSeg DS:68E4)
   targets: unknown; not statically resolvable; passthrough. */
void dyn_far_29912(void)
{
    /* jmp_far_mem tail-calls a registered target; if the JIT renderer ever gets
       registered, drop the manual epilogue below (the target would return
       through the caller's frame itself). */
    jmp_far_mem(l_cs, (uint16_t)(l_si + 0x849)); /* passthrough: JIT-patched table */
    /* The JIT renderer is not executed, so run the epilogue the renderer would have run:
       the tail jmp far replaced nosym_2979c's own `leave` + `ret 0x6`. leave() restores
       the caller's BP and puts SP on the saved-BP word; the extra 8 pops the near return
       IP (2) and the three pushed arguments (6). */
    leave();
    l_sp = (uint16_t)(l_sp + 8);
}
