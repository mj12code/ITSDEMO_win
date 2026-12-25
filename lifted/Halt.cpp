#include "runtime.h"
#include "calls.h"
#include "platform.h"

/* file 0x4A371  PM Halt (win32); Pascal Halt(exitcode). The word argument is the exit code, and the process ends here. */
FAR void Halt(void)
{
    enter(0x0);
    HostHalt(mem16(l_ss, (uint16_t)(l_bp + 0x6)));
    leave();
    ret_far(2);
    return; /* retf 0x2 */
}
