/* gfx01m2: X-NUCLEO-GFX01M2 on the NUCLEO-U385RG-Q. See gfx01m2.h. */
#include "gfx01m2.h"
#include "gfx01m2_font.h"

#ifndef HAL_SPI_MODULE_ENABLED
#error "gfx01m2 needs HAL_SPI_MODULE_ENABLED in stm32u3xx_hal_conf.h"
#endif

SPI_HandleTypeDef gfx_spi_lcd, gfx_spi_flash;
static gfx_lcd_t lcd;

#define LCD_CS(v)    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_7, (v) ? GPIO_PIN_SET : GPIO_PIN_RESET)
#define LCD_DC(v)    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_10, (v) ? GPIO_PIN_SET : GPIO_PIN_RESET)
#define LCD_RST(v)   HAL_GPIO_WritePin(GPIOA, GPIO_PIN_1, (v) ? GPIO_PIN_SET : GPIO_PIN_RESET)
#define FLASH_CS(v)  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, (v) ? GPIO_PIN_SET : GPIO_PIN_RESET)

static void clocks_on(void)
{
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
}

static void pin(GPIO_TypeDef *port, uint32_t pins, uint32_t mode, uint32_t pull, uint32_t af)
{
  GPIO_InitTypeDef g = {0};
  g.Pin = pins;
  g.Mode = mode;
  g.Pull = pull;
  g.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  g.Alternate = af;
  HAL_GPIO_Init(port, &g);
}

static void spi_setup(SPI_HandleTypeDef *h, SPI_TypeDef *spi, uint32_t prescaler)
{
  h->Instance = spi;
  h->Init.Mode = SPI_MODE_MASTER;
  h->Init.Direction = SPI_DIRECTION_2LINES;
  h->Init.DataSize = SPI_DATASIZE_8BIT;
  h->Init.CLKPolarity = SPI_POLARITY_LOW;
  h->Init.CLKPhase = SPI_PHASE_1EDGE;
  h->Init.NSS = SPI_NSS_SOFT;
  h->Init.NSSPMode = SPI_NSS_PULSE_DISABLE;
  h->Init.BaudRatePrescaler = prescaler;
  h->Init.FirstBit = SPI_FIRSTBIT_MSB;
  h->Init.TIMode = SPI_TIMODE_DISABLE;
  h->Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  h->Init.FifoThreshold = SPI_FIFO_THRESHOLD_01DATA;
  h->Init.MasterKeepIOState = SPI_MASTER_KEEP_IO_STATE_ENABLE;
  HAL_SPI_Init(h);
}

/* the slowest prescaler that is no faster than hz */
static uint32_t prescaler_for(uint32_t clock, uint32_t hz)
{
  static const uint32_t p[] = {SPI_BAUDRATEPRESCALER_2, SPI_BAUDRATEPRESCALER_4, SPI_BAUDRATEPRESCALER_8,
                               SPI_BAUDRATEPRESCALER_16, SPI_BAUDRATEPRESCALER_32, SPI_BAUDRATEPRESCALER_64,
                               SPI_BAUDRATEPRESCALER_128, SPI_BAUDRATEPRESCALER_256};
  int i = 0;
  while (i < 7 && (clock >> (i + 1)) > hz) i++;
  return p[i];
}

/* ---- LCD ---- */

static void lcd_speed(uint32_t hz)
{
  spi_setup(&gfx_spi_lcd, SPI1, prescaler_for(HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_SPI1), hz));
}

static void lcd_cmd(uint8_t cmd, const uint8_t *data, uint16_t len)
{
  LCD_CS(0);
  LCD_DC(0);
  HAL_SPI_Transmit(&gfx_spi_lcd, &cmd, 1, 100);
  LCD_DC(1);
  if (len) HAL_SPI_Transmit(&gfx_spi_lcd, data, len, 100);
  LCD_CS(1);
}
#define CMD(c, ...) do { static const uint8_t d_[] = {__VA_ARGS__}; lcd_cmd((c), d_, sizeof d_); } while (0)

void gfx_lcd_read(uint8_t cmd, uint8_t *data, uint16_t len)
{
  lcd_speed(3000000);                     /* reads are slower than writes */
  LCD_CS(0);
  LCD_DC(0);
  HAL_SPI_Transmit(&gfx_spi_lcd, &cmd, 1, 100);
  LCD_DC(1);
  HAL_SPI_Receive(&gfx_spi_lcd, data, len, 1000);
  LCD_CS(1);
  lcd_speed(24000000);
}

static void window(int x, int y, int w, int h, uint8_t cmd)
{
  uint8_t c[4] = {x >> 8, x, (x + w - 1) >> 8, x + w - 1};
  uint8_t r[4] = {y >> 8, y, (y + h - 1) >> 8, y + h - 1};
  lcd_cmd(0x2A, c, 4);
  lcd_cmd(0x2B, r, 4);
  if (cmd) lcd_cmd(cmd, 0, 0);
}

gfx_lcd_t gfx_lcd_init(void)
{
  uint8_t id[4] = {0};

  clocks_on();
  __HAL_RCC_SPI1_CLK_ENABLE();
  LCD_CS(1); LCD_DC(1); LCD_RST(1);
  pin(GPIOC, GPIO_PIN_7, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL, 0);
  pin(GPIOB, GPIO_PIN_10, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL, 0);
  pin(GPIOA, GPIO_PIN_1, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL, 0);
  pin(GPIOA, GPIO_PIN_0, GPIO_MODE_INPUT, GPIO_NOPULL, 0);
  pin(GPIOA, GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7, GPIO_MODE_AF_PP, GPIO_NOPULL, GPIO_AF5_SPI1);
  lcd_speed(24000000);

  LCD_RST(0); HAL_Delay(10);
  LCD_RST(1); HAL_Delay(120);

  /* ST7789V (shield $AZ1) reports its ID as 85 85 52, after a dummy bit or byte. The ILI9341V
   * (shield $AZ2) has a blank ID here and its 0xD3 register is switched off, so it is known by
   * keeping the pixel format it is given, with a blank ID. */
  lcd = GFX_LCD_UNKNOWN;
  gfx_lcd_read(0x04, id, 4);
  uint32_t v = ((uint32_t)id[0] << 24) | ((uint32_t)id[1] << 16) | ((uint32_t)id[2] << 8) | id[3];
  if ((v >> 8) == 0x858552 || (v & 0xFFFFFF) == 0x858552 || ((v >> 7) & 0xFFFFFF) == 0x858552) {
    lcd = GFX_LCD_ST7789;
  } else if (v == 0) {
    uint8_t f = 0;
    CMD(0x3A, 0x55);
    gfx_lcd_read(0x0C, &f, 1);
    if ((f & 0x07) == 0x05) lcd = GFX_LCD_ILI9341;
  }

  lcd_cmd(0x01, 0, 0); HAL_Delay(120);    /* software reset */
  lcd_cmd(0x11, 0, 0); HAL_Delay(120);    /* sleep out */
  CMD(0x3A, 0x55);                        /* 16 bits per pixel */
  if (lcd == GFX_LCD_ST7789) {
    CMD(0x36, 0xC0);                      /* set from the datasheet: only the $AZ2 shield was tried */
    lcd_cmd(0x21, 0, 0);                  /* an IPS-style panel: inverted */
  } else {
    CMD(0xC0, 0x23); CMD(0xC1, 0x10);     /* power control */
    CMD(0xC5, 0x3E, 0x28); CMD(0xC7, 0x86);  /* VCOM */
    CMD(0x36, 0x88);                      /* rows bottom to top, BGR panel */
    CMD(0xB1, 0x00, 0x18);                /* 79 Hz */
    CMD(0x26, 0x01);
  }
  CMD(0x35, 0x00);                        /* tearing effect output on */
  gfx_lcd_fill(0, 0, GFX_LCD_WIDTH, GFX_LCD_HEIGHT, GFX_BLACK);
  lcd_cmd(0x29, 0, 0);                    /* display on */
  return lcd;
}

static int clip(int *x, int *y, int *w, int *h)
{
  if (*x < 0) { *w += *x; *x = 0; }
  if (*y < 0) { *h += *y; *y = 0; }
  if (*x + *w > GFX_LCD_WIDTH) *w = GFX_LCD_WIDTH - *x;
  if (*y + *h > GFX_LCD_HEIGHT) *h = GFX_LCD_HEIGHT - *y;
  return *w > 0 && *h > 0;
}

void gfx_lcd_fill(int x, int y, int w, int h, uint16_t color)
{
  uint8_t row[2 * GFX_LCD_WIDTH];

  if (!clip(&x, &y, &w, &h)) return;
  for (int i = 0; i < w; i++) { row[2 * i] = color >> 8; row[2 * i + 1] = (uint8_t)color; }
  window(x, y, w, h, 0x2C);
  LCD_CS(0);
  while (h--) HAL_SPI_Transmit(&gfx_spi_lcd, row, 2 * w, 100);
  LCD_CS(1);
}

void gfx_lcd_bitmap(int x, int y, int w, int h, const uint16_t *pixels)
{
  uint8_t row[2 * GFX_LCD_WIDTH];

  if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > GFX_LCD_WIDTH || y + h > GFX_LCD_HEIGHT) return;
  window(x, y, w, h, 0x2C);
  LCD_CS(0);
  while (h--) {
    for (int i = 0; i < w; i++, pixels++) { row[2 * i] = *pixels >> 8; row[2 * i + 1] = (uint8_t)*pixels; }
    HAL_SPI_Transmit(&gfx_spi_lcd, row, 2 * w, 100);
  }
  LCD_CS(1);
}

void gfx_lcd_text(int x, int y, const char *text, uint16_t fg, uint16_t bg, int scale)
{
  for (; *text; text++, x += 8 * scale) {
    int c = (unsigned char)*text;
    const uint8_t *g = gfx01m2_font[(c < 0x20 || c > 0x7E ? '?' : c) - 0x20];
    for (int r = 0; r < 8; r++)
      for (int b = 0; b < 8; b++)
        gfx_lcd_fill(x + b * scale, y + r * scale, scale, scale, (g[r] >> b) & 1 ? fg : bg);
  }
}

uint16_t gfx_lcd_pixel(int x, int y)
{
  uint8_t d[4] = {0};                     /* a dummy byte, then red, green, blue */

  window(x, y, 1, 1, 0);
  gfx_lcd_read(0x2E, d, 4);
  return GFX_RGB(d[1], d[2], d[3]);
}

/* ---- joystick ---- */

void gfx_joy_init(void)
{
  clocks_on();
  pin(GPIOC, GPIO_PIN_0 | GPIO_PIN_6 | GPIO_PIN_9, GPIO_MODE_INPUT, GPIO_PULLUP, 0);
  pin(GPIOB, GPIO_PIN_0 | GPIO_PIN_4, GPIO_MODE_INPUT, GPIO_PULLUP, 0);
}

uint8_t gfx_joy_read(void)
{
  uint32_t b = GPIOB->IDR, c = GPIOC->IDR;
  return (c & GPIO_PIN_9 ? 0 : GFX_JOY_LEFT) | (b & GPIO_PIN_0 ? 0 : GFX_JOY_RIGHT)
       | (c & GPIO_PIN_0 ? 0 : GFX_JOY_UP) | (b & GPIO_PIN_4 ? 0 : GFX_JOY_DOWN)
       | (c & GPIO_PIN_6 ? 0 : GFX_JOY_CENTER);
}

/* ---- NOR flash ---- */

static void flash_cmd(const uint8_t *cmd, uint16_t n, const uint8_t *tx, uint8_t *rx, uint32_t len)
{
  FLASH_CS(0);
  HAL_SPI_Transmit(&gfx_spi_flash, cmd, n, 100);
  while (len) {
    uint16_t k = len > 0x8000 ? 0x8000 : len;
    if (tx) { HAL_SPI_Transmit(&gfx_spi_flash, tx, k, 1000); tx += k; }
    else { HAL_SPI_Receive(&gfx_spi_flash, rx, k, 1000); rx += k; }
    len -= k;
  }
  FLASH_CS(1);
}

static void flash_wait(void)
{
  uint8_t c = 0x05, s;
  do flash_cmd(&c, 1, 0, &s, 1); while (s & 1);
}

static void flash_write_enable(void)
{
  uint8_t c = 0x06;
  flash_cmd(&c, 1, 0, 0, 0);
}

void gfx_flash_init(void)
{
  uint8_t wake = 0xAB;

  clocks_on();
  __HAL_RCC_SPI2_CLK_ENABLE();
  FLASH_CS(1);
  pin(GPIOA, GPIO_PIN_8, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL, 0);
  pin(GPIOB, GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15, GPIO_MODE_AF_PP, GPIO_NOPULL, GPIO_AF5_SPI2);
  spi_setup(&gfx_spi_flash, SPI2, prescaler_for(HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_SPI2), 24000000));
  flash_cmd(&wake, 1, 0, 0, 0);
  HAL_Delay(1);
}

uint32_t gfx_flash_id(void)
{
  uint8_t c = 0x9F, id[3] = {0};
  flash_cmd(&c, 1, 0, id, 3);
  return ((uint32_t)id[0] << 16) | ((uint32_t)id[1] << 8) | id[2];
}

void gfx_flash_read(uint32_t addr, void *data, uint32_t len)
{
  uint8_t c[4] = {0x03, addr >> 16, addr >> 8, addr};
  flash_cmd(c, 4, 0, data, len);
}

void gfx_flash_erase_sector(uint32_t addr)
{
  uint8_t c[4] = {0x20, addr >> 16, addr >> 8, addr};
  flash_write_enable();
  flash_cmd(c, 4, 0, 0, 0);
  flash_wait();
}

void gfx_flash_write(uint32_t addr, const void *data, uint32_t len)
{
  const uint8_t *p = data;
  while (len) {
    uint32_t k = 256 - (addr & 255);
    uint8_t c[4] = {0x02, addr >> 16, addr >> 8, addr};
    if (k > len) k = len;
    flash_write_enable();
    flash_cmd(c, 4, p, 0, k);
    flash_wait();
    addr += k; p += k; len -= k;
  }
}
