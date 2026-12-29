// Finds the ESP32-S3-BOX-3's chips on its I2C bus (SDA GPIO8, SCL GPIO18) and its PSRAM.
//   0x18 ES8311 speaker codec, 0x40 ES7210 microphone ADC, 0x68 6-axis IMU, 0x5D or 0x14 GT911 touch
// The GT911 shares its reset with the LCD: GPIO48, active high.
#include <stdio.h>
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_err.h"
#include "esp_psram.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static i2c_master_bus_handle_t bus;

static int read_reg(int addr, const uint8_t *reg, int reg_len, uint8_t *out, int n)
{
    i2c_master_dev_handle_t dev;
    i2c_device_config_t dc = { .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = addr, .scl_speed_hz = 100000 };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &dc, &dev));
    int r = i2c_master_transmit_receive(dev, reg, reg_len, out, n, 100);
    i2c_master_bus_rm_device(dev);
    return r;
}

void app_main(void)
{
    gpio_set_direction(48, GPIO_MODE_OUTPUT);
    gpio_set_level(48, 1);
    vTaskDelay(pdMS_TO_TICKS(20));
    gpio_set_level(48, 0);
    vTaskDelay(pdMS_TO_TICKS(100));

    i2c_master_bus_config_t bc = { .i2c_port = I2C_NUM_1, .sda_io_num = 8, .scl_io_num = 18,
        .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7, .flags.enable_internal_pullup = true };
    ESP_ERROR_CHECK(i2c_new_master_bus(&bc, &bus));
    int touch = 0;
    for (int a = 0x08; a < 0x78; a++)
        if (i2c_master_probe(bus, a, 50) == ESP_OK) {
            printf("i2c 0x%02x\n", a);
            if (a == 0x5D || a == 0x14) touch = a;
        }
    uint8_t v[5] = {0};
    if (read_reg(0x68, (uint8_t[]){0x75}, 1, v, 1) == ESP_OK) printf("imu who_am_i 0x%02x\n", v[0]);
    if (touch && read_reg(touch, (uint8_t[]){0x81, 0x40}, 2, v, 4) == ESP_OK) printf("touch id GT%s\n", (char *)v);
    printf("psram %u MB\n", (unsigned)(esp_psram_get_size() >> 20));
    printf("probe done\n");
}
