/* gfx01m2: X-NUCLEO-GFX01M2 display shield on the NUCLEO-U385RG-Q.
 *
 *   2.2" 240x320 LCD   SPI1  SCK PA5, MISO PA6, MOSI PA7, CS PC7, D/C PB10, RESET PA1, TE PA0
 *   64-Mbit NOR flash  SPI2  SCK PB13, MISO PB14, MOSI PB15, CS PA8   (Macronix MX25L6433F)
 *   joystick (active low)    LEFT PC9, RIGHT PB0, UP PC0, DOWN PB4, CENTER PC6
 *
 * The LCD controller is an ILI9341V on shield XNGFX01M2$AZ2 (the bench's) and an ST7789V on $AZ1.
 *
 * PA5 is also the board's green LED LD2: it flickers with the LCD's clock and can't be
 * used as an LED while the LCD is in use.
 *
 * Add it to a project with the GFX01M2 option of stm32u3_firmware(). Blocking, polled SPI:
 * everything goes through the two handles below, so a project can add DMA itself.
 * Needs HAL_SPI_MODULE_ENABLED and a running HAL tick.
 */
#ifndef GFX01M2_H
#define GFX01M2_H

#include <stdint.h>
#include "stm32u3xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

#define GFX_LCD_WIDTH   240
#define GFX_LCD_HEIGHT  320
#define GFX_RGB(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
#define GFX_BLACK  0x0000
#define GFX_WHITE  0xFFFF
#define GFX_RED    0xF800
#define GFX_GREEN  0x07E0
#define GFX_BLUE   0x001F

typedef enum { GFX_LCD_UNKNOWN = 0, GFX_LCD_ILI9341, GFX_LCD_ST7789 } gfx_lcd_t;

extern SPI_HandleTypeDef gfx_spi_lcd;    /* SPI1 */
extern SPI_HandleTypeDef gfx_spi_flash;  /* SPI2 */

/* LCD: RGB565, (0,0) top left with the joystick below the screen */
gfx_lcd_t gfx_lcd_init(void);            /* pins, reset, controller set-up; returns the controller found */
void gfx_lcd_read(uint8_t cmd, uint8_t *data, uint16_t len);   /* read a controller register */
void gfx_lcd_fill(int x, int y, int w, int h, uint16_t color);
void gfx_lcd_bitmap(int x, int y, int w, int h, const uint16_t *pixels);
void gfx_lcd_text(int x, int y, const char *text, uint16_t fg, uint16_t bg, int scale);  /* 8x8 font */
uint16_t gfx_lcd_pixel(int x, int y);    /* read one pixel back from the controller's memory */

/* joystick: a mask of the directions held down */
#define GFX_JOY_LEFT    0x01
#define GFX_JOY_RIGHT   0x02
#define GFX_JOY_UP      0x04
#define GFX_JOY_DOWN    0x08
#define GFX_JOY_CENTER  0x10
void gfx_joy_init(void);
uint8_t gfx_joy_read(void);

/* NOR flash: 8 MB, 4 kB sectors. Its content survives a reset, a flash of the STM32 and a mass erase */
#define GFX_FLASH_SIZE    0x800000UL
#define GFX_FLASH_SECTOR  4096UL
void gfx_flash_init(void);
uint32_t gfx_flash_id(void);             /* 0xC22017 on the MX25L6433F */
void gfx_flash_read(uint32_t addr, void *data, uint32_t len);
void gfx_flash_erase_sector(uint32_t addr);
void gfx_flash_write(uint32_t addr, const void *data, uint32_t len);  /* into erased sectors */

#ifdef __cplusplus
}
#endif
#endif
