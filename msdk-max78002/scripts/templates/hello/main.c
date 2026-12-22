/******************************************************************************
 * Hello World for the MAX78002 Evaluation Kit (MAX78002EVKIT)
 *
 * Target : MAX78002  (Arm Cortex-M4F + RISC-V + CNN accelerator)
 *
 * Clock  : out of reset the part runs from the ISO at 60 MHz, which is what
 *          SystemCoreClock reports below. The IPO (120 MHz) and IPLL (100 MHz)
 *          are available via MXC_SYS_Clock_Select() if you need the speed.
 * Board  : EvKit_V1
 *
 * What it does:
 *   - prints a banner over the UART0 console (CN2 "USB/UART", 115200 8N1)
 *   - alternates the two board LEDs
 *   - prints a heartbeat line once a second
 *
 * Note: main() does not call Board_Init(). The MSDK startup code calls it
 * from SystemInit(), so the console UART and the LEDs are already live when
 * main() runs, and printf() is retargeted to the console UART by the BSP.
 * The stock MSDK Hello_World relies on the same thing.
 ******************************************************************************/

/***** Includes *****/
#include <stdio.h>
#include <stdint.h>
#include "mxc_device.h"
#include "led.h"
#include "board.h"
#include "mxc_delay.h"

/***** Definitions *****/

/* MXC_Delay() takes microseconds; MXC_DELAY_MSEC() is from mxc_delay.h. */

#define BLINK_MS 250 /* per LED; two LEDs => one 1 s heartbeat per cycle */

/***** Globals *****/

/* num_leds comes from led.h; the EvKit_V1 BSP defines it as 2. */

/***** Functions *****/

// *****************************************************************************
int main(void)
{
    uint32_t beat = 0;

    printf("\n\n");
    printf("*************************************\n");
    printf("*   MAX78002 EV Kit - Hello World   *\n");
    printf("*************************************\n");
    printf("Built    : " __DATE__ " " __TIME__ "\n");
    printf("Core clk : %u Hz\n", (unsigned int)SystemCoreClock);
    printf("LEDs     : %u\n", num_leds);
    printf("Console  : UART0 on CN2, 115200 8N1\n\n");

    LED_Off(LED1);
    LED_Off(LED2);

    while (1) {
        LED_On(LED1);
        MXC_Delay(MXC_DELAY_MSEC(BLINK_MS));
        LED_Off(LED1);

        LED_On(LED2);
        MXC_Delay(MXC_DELAY_MSEC(BLINK_MS));
        LED_Off(LED2);

        MXC_Delay(MXC_DELAY_MSEC(2 * BLINK_MS));

        printf("hello world  #%u\n", (unsigned int)beat++);
    }
}
