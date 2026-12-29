// The ESP32-S3-BOX-3's 320x240 LCD: an ILI9342C, driven by esp_lcd_ili9341 with Espressif's own
// init sequence for this board. Lights the backlight and draws four colored bars.
//   SPI MOSI GPIO6, SCK GPIO7, CS GPIO5, DC GPIO4, no MISO; reset GPIO48 (active high, shared with
//   the touch chip); backlight GPIO47 (high = on)
#include <stdio.h>
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_lcd_ili9341.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_heap_caps.h"

#define W 320
#define H 240

static const ili9341_lcd_init_cmd_t init_cmds[] = {
    {0xC8, (uint8_t[]){0xFF, 0x93, 0x42}, 3, 0},
    {0xC0, (uint8_t[]){0x0E, 0x0E}, 2, 0},
    {0xC5, (uint8_t[]){0xD0}, 1, 0},
    {0xC1, (uint8_t[]){0x02}, 1, 0},
    {0xB4, (uint8_t[]){0x02}, 1, 0},
    {0xE0, (uint8_t[]){0x00, 0x03, 0x08, 0x06, 0x13, 0x09, 0x39, 0x39, 0x48, 0x02, 0x0a, 0x08, 0x17, 0x17, 0x0F}, 15, 0},
    {0xE1, (uint8_t[]){0x00, 0x28, 0x29, 0x01, 0x0d, 0x03, 0x3f, 0x33, 0x52, 0x04, 0x0f, 0x0e, 0x37, 0x38, 0x0F}, 15, 0},
    {0xB1, (uint8_t[]){0x00, 0x1B}, 2, 0},
    {0x36, (uint8_t[]){0x08}, 1, 0},
    {0x3A, (uint8_t[]){0x55}, 1, 0},
    {0xB7, (uint8_t[]){0x06}, 1, 0},
    {0x11, NULL, 0, 120},
    {0x29, NULL, 0, 20},
};

void app_main(void)
{
    spi_bus_config_t bus = { .sclk_io_num = 7, .mosi_io_num = 6, .miso_io_num = -1, .quadwp_io_num = -1,
                             .quadhd_io_num = -1, .max_transfer_sz = W * 20 * 2 };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_CH_AUTO));
    esp_lcd_panel_io_handle_t io;
    esp_lcd_panel_io_spi_config_t ioc = { .dc_gpio_num = 4, .cs_gpio_num = 5, .pclk_hz = 40 * 1000 * 1000,
                                          .lcd_cmd_bits = 8, .lcd_param_bits = 8, .trans_queue_depth = 1 };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI3_HOST, &ioc, &io));
    ili9341_vendor_config_t vendor = { .init_cmds = init_cmds, .init_cmds_size = sizeof init_cmds / sizeof init_cmds[0] };
    esp_lcd_panel_dev_config_t pc = { .reset_gpio_num = 48, .flags.reset_active_high = 1,
                                      .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR, .bits_per_pixel = 16,
                                      .vendor_config = &vendor };
    esp_lcd_panel_handle_t panel;
    ESP_ERROR_CHECK(esp_lcd_new_panel_ili9341(io, &pc, &panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel, true, true));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));

    static const uint16_t colors[4] = { 0xF800, 0x07E0, 0x001F, 0xFFFF };   // red, green, blue, white
    uint16_t *lines = heap_caps_malloc(W * 20 * 2, MALLOC_CAP_DMA);
    assert(lines);
    for (int y = 0; y < H; y += 20) {
        uint16_t c = __builtin_bswap16(colors[y / 60]);                     // the LCD takes big-endian pixels
        for (int i = 0; i < W * 20; i++) lines[i] = c;
        ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(panel, 0, y, W, y + 20, lines));
        // waits for the queued pixels: a parameter transfer is sent after them, before lines[] changes
        ESP_ERROR_CHECK(esp_lcd_panel_io_tx_param(io, 0x00, NULL, 0));
    }
    gpio_set_direction(47, GPIO_MODE_OUTPUT);
    gpio_set_level(47, 1);
    printf("lcd done\n");
}
