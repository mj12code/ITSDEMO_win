#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x4295A  PMUtil DetectJoystick (win32 family, handwritten); far, no
   arguments, retf (proven from the 0xCB byte at file 0x42A12; the text that
   follows is data, not code). The frame is enter 6 / leave.
   Proven from the bytes: JoystickInitialized[0] (DS:1B6A) is set to 1 before
   the port read; the button word is stored at DS:1B6C and returned in AX.
   The port trigger, the timing wait, and the port reads are HostDetectJoystick.
   Not implemented: the calibration that follows the button word. The EXE calls
   a near helper at file 0x428E8 with DS:A804, then stores DS:A804..A80A div 2
   into DS:A80C..A812. The helper's effect is unproven, so the call is left out. */
FAR void DetectJoystick(void)
{
    enter(6);
    g.JoystickInitialized = 1;
    const uint16_t buttons = HostDetectJoystick();
    g.JoystickDetected = buttons;
    l_ax = buttons;
    leave();
    ret_far(0);
    return; /* retf */
}
