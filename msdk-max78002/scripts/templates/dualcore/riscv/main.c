/* RISC-V coprocessor side. Built by max78002-build and linked into the Arm .elf.
 *
 * This core is meant for moving data while the M4 sleeps - reading a sensor,
 * feeding the CNN accelerator - so a real task would do that here. */
#include <stdio.h>
#include "mxc_device.h"
#include "mxc_delay.h"

int main(void)
{
    volatile unsigned int ticks = 0;

    while (1) {
        MXC_Delay(MXC_DELAY_MSEC(500));
        ticks++;
    }
}
