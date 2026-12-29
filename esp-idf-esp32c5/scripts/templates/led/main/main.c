// Cycles the ESP32-C5-DevKitC-1's RGB LED (one WS2812 on GPIO27) through red, green, blue and off.
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "led_strip.h"

void app_main(void)
{
    led_strip_handle_t led;
    led_strip_config_t strip = { .strip_gpio_num = 27, .max_leds = 1, .led_model = LED_MODEL_WS2812 };
    led_strip_rmt_config_t rmt = { .resolution_hz = 10 * 1000 * 1000 };
    ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip, &rmt, &led));
    static const struct { const char *name; uint8_t r, g, b; } c[] = {
        {"red", 20, 0, 0}, {"green", 0, 20, 0}, {"blue", 0, 0, 20}, {"off", 0, 0, 0},
    };
    for (int i = 0;; i = (i + 1) % 4) {
        ESP_ERROR_CHECK(led_strip_set_pixel(led, 0, c[i].r, c[i].g, c[i].b));
        ESP_ERROR_CHECK(led_strip_refresh(led));
        printf("LED %s\n", c[i].name);
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
