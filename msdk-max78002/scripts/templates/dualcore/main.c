/* Arm Cortex-M4F side of a dual-core MAX78002 application.
 *
 * max78002-build sees the riscv/ folder next to this file, builds it for the
 * coprocessor and links it into this same .elf (the MSDK's RISCV_LOAD=1).
 *
 * The RISC-V core does not start by itself: main() here must call
 * MXC_SYS_RISCVRun(). Without it the image builds, flashes and runs, and the
 * RISC-V code never does. */
#include <stdio.h>
#include "mxc_device.h"
#include "mxc_delay.h"
#include "mxc_sys.h"
#include "board.h"
#include "led.h"
#include "sema_regs.h"

int main(void)
{
    printf("\nARM: Cortex-M4F up at %u Hz\n", (unsigned int)SystemCoreClock);

    /* the two cores share the semaphore block's mailboxes; it needs its clock */
    MXC_SYS_ClockEnable(MXC_SYS_PERIPH_CLOCK_SMPHR);
    MXC_SEMA->mail0 = 0;

    MXC_SYS_RISCVRun();

    while (1) {
        LED_Toggle(LED1);
        MXC_Delay(MXC_DELAY_MSEC(500));
        printf("RISC-V: %u ticks\n", (unsigned int)MXC_SEMA->mail0);
    }
}
