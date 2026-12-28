/* RISC-V coprocessor side. Built by max78002-build and linked into the Arm .elf;
 * it runs once the Arm core calls MXC_SYS_RISCVRun().
 *
 * This core is meant for moving data while the M4 sleeps - reading a sensor,
 * feeding the CNN accelerator - so a real task would do that here. This one
 * counts in a mailbox the Arm core prints, which shows that it runs. */
#include "mxc_device.h"
#include "mxc_delay.h"
#include "sema_regs.h"

int main(void)
{
    unsigned int ticks = 0;

    while (1) {
        MXC_Delay(MXC_DELAY_MSEC(100));
        MXC_SEMA->mail0 = ++ticks;
    }
}
