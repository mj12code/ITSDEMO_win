#include "runtime.h"
#include "calls.h"

/* slot DS:0x65d8  size 6  (dword offset 0x65d8, selector word 0x65dc)
   (no DATA public name; sits inside an unnamed static signed-int16 table,
    DS:~0x65a0-0x6640, sine-like deltas; static bytes are NOT a far pointer)
   call sites: nosym_9d2b L_00009d7b (call_far32_mem, branch when
     [es:bx+0xe]==0xffff; wraps the call with ZeroDivideException DS:1BD7=0/1)
   writes: none found in ITSDEMO.EXE: no disp16/disp32 store, no imm16 load,
     and the byte pair D8 65 occurs exactly once in the image (the call site
     itself); no code writes anywhere in DS:0x65c0-0x65ef
   targets: run 302 dispatches WALL_320:00006496 (the branch is taken).
     No writer in ITSDEMO.EXE; the slot is installed at runtime.
   passthrough. */
void dyn_far_65d8(void)
{
    call_far32_mem(l_ds, 0x65d8); /* passthrough: target unknown (external engine or dead branch) */
}
