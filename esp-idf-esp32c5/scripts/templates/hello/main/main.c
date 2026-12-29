// Prints on the ESP32-C5-DevKitC-1's console (the USB port's USB Serial/JTAG) once a second.
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void app_main(void)
{
    for (int n = 1;; n++) {
        printf("hello %d\n", n);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
