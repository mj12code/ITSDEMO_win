#include "runtime.h"
#include "calls.h"

/* file 0x4B58C  PMUtil DosErrorStr (win32, handwritten); far, enter 0x200 / leave, retf 0x2.
   bp+6 is the error code word; bp+8/bp+0xa is the caller's destination far
   pointer (the caller keeps those two words, only the code word is popped by
   retf 0x2). For the 32 codes below the EXE copies a CS Pascal string from the
   System unit (l_cs:0x33A5..0x3603) into the frame buffer at bp-0x100 with
   nosym_4e938 (src far, dst far, count). The default case formats the code as
   a decimal string into bp-0x100 with nosym_4f8bc, then runs the nosym_4e91e /
   nosym_4e99d / nosym_4e938 sequence with the same unbalanced push the
   original leaves on the stack (the ss:bp-0x200 pair survives into the next
   callee's argument slots). The tail copies bp-0x100 to the caller's far
   pointer. The string at CS:0x3610 is the default-case prefix. */
#define a_bp_6 mem16(l_ss, (uint16_t)(l_bp + 0x6))
#define a_bp_8 mem16(l_ss, (uint16_t)(l_bp + 0x8))
#define a_bp_a mem16(l_ss, (uint16_t)(l_bp + 0xa))
FAR void DosErrorStr(void)
{
    enter(0x200);
    uint16_t msg = (uint16_t)(l_bp - 0x100);
    uint16_t num = (uint16_t)(l_bp - 0x200);
    uint16_t code = a_bp_6;
    uint16_t text = 0;
    switch (code) {
    case 0x2: text = 0x33a5; break;
    case 0x3: text = 0x33b4; break;
    case 0x4: text = 0x33c3; break;
    case 0x5: text = 0x33d7; break;
    case 0x6: text = 0x33e5; break;
    case 0x8: text = 0x33f4; break;
    case 0xa: text = 0x3406; break;
    case 0xb: text = 0x341a; break;
    case 0xc: text = 0x3429; break;
    case 0xf: text = 0x3442; break;
    case 0x10: text = 0x3457; break;
    case 0x11: text = 0x3477; break;
    case 0x12: text = 0x3493; break;
    case 0x64: text = 0x34a1; break;
    case 0x65: text = 0x34b1; break;
    case 0x66: text = 0x34c2; break;
    case 0x67: text = 0x34d4; break;
    case 0x68: text = 0x34e2; break;
    case 0x69: text = 0x34fa; break;
    case 0x6a: text = 0x3513; break;
    case 0x96: text = 0x352a; break;
    case 0x97: text = 0x3542; break;
    case 0x98: text = 0x3562; break;
    case 0x9a: text = 0x3572; break;
    case 0x9c: text = 0x3584; break;
    case 0x9d: text = 0x3594; break;
    case 0x9e: text = 0x35a7; break;
    case 0x9f: text = 0x35b8; break;
    case 0xa0: text = 0x35cd; break;
    case 0xa1: text = 0x35e0; break;
    case 0xa2: text = 0x35f2; break;
    case 0x100: text = 0x3603; break;
    default:
        push((uint16_t)0);
        push(code);
        push((uint16_t)0);
        push(l_ss);
        push(msg);
        push(0xff);
        push(l_cs);
        push(0);
        nosym_4f8bc();
        push(l_ss);
        push(num);
        push(l_cs);
        push(0x3610);
        push(l_cs);
        push(0);
        nosym_4e91e();
        push(l_ss);
        push(msg);
        push(l_cs);
        push(0);
        nosym_4e99d();
        push(l_ss);
        push(msg);
        push(0xff);
        push(l_cs);
        push(0);
        nosym_4e938();
        text = 0;
        break;
    }
    if (text != 0) {
        push(l_cs);
        push(text);
        push(l_ss);
        push(msg);
        push(0xff);
        push(l_cs);
        push(0);
        nosym_4e938();
    }
    push(l_ss);
    push(msg);
    push(a_bp_a);
    push(a_bp_8);
    push(0xff);
    push(l_cs);
    push(0);
    nosym_4e938();
    leave();
    ret_far(2);
    return; /* retf 0x2 */
}
