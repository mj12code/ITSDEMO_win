#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x42875  PMUtil InitMouse (win32 family, handwritten); far, no arguments,
   retf (proven from the 0xCB byte at the end of the body). The frame is
   push bp / mov bp,sp / leave.
   Proven from the bytes: MouseX = MouseMaxX div 2 and MouseY = MouseMaxY div 2,
   both signed (cwd + idiv by 2). The mouse event handler is set through the
   INT 33h AX=0Ch register block at DS:AA76 (mask 0x7F, handler offset 0x1111);
   that part is HostInitMouse. */
FAR void InitMouse(void)
{
    push(l_bp);
    l_bp = l_sp;
    g.MouseX = (uint16_t)((int16_t)g.MouseMaxX / 2);
    g.MouseY = (uint16_t)((int16_t)g.MouseMaxY / 2);
    HostInitMouse(0x7F, 0x1111);
    leave();
    ret_far(0);
    return; /* retf */
}
