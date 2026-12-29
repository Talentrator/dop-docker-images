#ifndef MAIN_H
#define MAIN_H

#include "stm32u3xx_hal.h"

/* NUCLEO-U385RG-Q: user LED LD2 (green) on PA5, user button B1 on PC13,
 * ST-LINK virtual COM port on USART1: TX PA9, RX PA10, alternate function 7 */
#define LED_PORT      GPIOA
#define LED_PIN       GPIO_PIN_5
#define BUTTON_PORT   GPIOC
#define BUTTON_PIN    GPIO_PIN_13

#endif
