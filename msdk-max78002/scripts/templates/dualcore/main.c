/* Arm Cortex-M4F side of a dual-core MAX78002 application.
 *
 * max78002-build sees the riscv/ folder next to this file, builds it for the
 * coprocessor and links it into this same .elf (the MSDK's RISCV_LOAD=1). The
 * MSDK's startup code loads the RISC-V code space and releases that core, so
 * both are running by the time main() here gets going. */
#include <stdio.h>
#include "mxc_device.h"
#include "mxc_delay.h"
#include "board.h"
#include "led.h"

int main(void)
{
    printf("\nARM: Cortex-M4F up at %u Hz\n", (unsigned int)SystemCoreClock);

    while (1) {
        LED_Toggle(LED1);
        MXC_Delay(MXC_DELAY_MSEC(500));
    }
}
