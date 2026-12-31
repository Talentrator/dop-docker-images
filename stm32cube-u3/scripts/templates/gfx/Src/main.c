/* gfx: tries every part of the X-NUCLEO-GFX01M2 shield: draws on the LCD and reads pixels back,
 * writes and reads the NOR flash (its last sector), reads the joystick. Prints over the
 * ST-LINK virtual COM port (USART1, 115200 8N1). Runs at 96 MHz. */
#include <stdio.h>
#include <string.h>
#include "main.h"
#include "gfx01m2.h"

static UART_HandleTypeDef huart1;

/* 96 MHz from the MSI, as ST's NUCLEO-U385RG-Q examples do */
static void clock_init(void)
{
  RCC_OscInitTypeDef osc = {0};
  RCC_ClkInitTypeDef clk = {0};

  __HAL_RCC_PWR_CLK_ENABLE();
  HAL_PWREx_ConfigSupply(PWR_SMPS_SUPPLY);
  HAL_RCCEx_EpodBoosterClkConfig(RCC_EPODBOOSTER_SOURCE_MSIS, RCC_EPODBOOSTER_DIV1);
  HAL_PWREx_EnableEpodBooster();
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1);
  __HAL_FLASH_SET_LATENCY(FLASH_LATENCY_2);
  osc.OscillatorType = RCC_OSCILLATORTYPE_MSIS;
  osc.MSISState = RCC_MSI_ON;
  osc.MSISSource = RCC_MSI_RC0;
  osc.MSISDiv = RCC_MSI_DIV1;
  HAL_RCC_OscConfig(&osc);
  clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2 | RCC_CLOCKTYPE_PCLK3;
  clk.SYSCLKSource = RCC_SYSCLKSOURCE_MSIS;
  clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
  clk.APB1CLKDivider = RCC_HCLK_DIV1;
  clk.APB2CLKDivider = RCC_HCLK_DIV1;
  clk.APB3CLKDivider = RCC_HCLK_DIV1;
  HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_2);
}

/* printf -> _write (the SDK's syscalls.c) -> __io_putchar -> USART1 */
int __io_putchar(int ch)
{
  uint8_t c = (uint8_t)ch;
  HAL_UART_Transmit(&huart1, &c, 1, HAL_MAX_DELAY);
  return ch;
}

void SysTick_Handler(void)
{
  HAL_IncTick();
}

static void console_init(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_USART1_CLK_ENABLE();
  gpio.Pin = GPIO_PIN_9 | GPIO_PIN_10;
  gpio.Mode = GPIO_MODE_AF_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  gpio.Alternate = GPIO_AF7_USART1;
  HAL_GPIO_Init(GPIOA, &gpio);

  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK) {
    for (;;) {}
  }
}

int main(void)
{
  static const char msg[] = "gfx01m2 flash check";
  static const uint16_t colors[] = {GFX_RED, GFX_GREEN, GFX_BLUE, GFX_WHITE};
  const uint32_t addr = GFX_FLASH_SIZE - GFX_FLASH_SECTOR;   /* the last sector: scratch */
  char back[sizeof msg] = {0};

  HAL_Init();
  clock_init();
  console_init();
  printf("gfx on the NUCLEO-U385RG-Q, SystemCoreClock=%lu\r\n", (unsigned long)SystemCoreClock);

  gfx_lcd_t c = gfx_lcd_init();
  printf("lcd %s\r\n", c == GFX_LCD_ILI9341 ? "ILI9341" : c == GFX_LCD_ST7789 ? "ST7789V" : "unknown");
  uint32_t t = HAL_GetTick();
  for (int i = 0; i < 4; i++) gfx_lcd_fill(0, 80 * i, GFX_LCD_WIDTH, 80, colors[i]);
  printf("full screen in %lu ms\r\n", (unsigned long)(HAL_GetTick() - t));
  gfx_lcd_text(16, 24, "hello world", GFX_WHITE, GFX_RED, 2);
  for (int i = 0; i < 4; i++) printf("pixel at y=%d: 0x%04X, wrote 0x%04X\r\n", 80 * i + 4, gfx_lcd_pixel(2, 80 * i + 4), colors[i]);

  gfx_flash_init();
  printf("flash id 0x%06lX\r\n", (unsigned long)gfx_flash_id());
  gfx_flash_erase_sector(addr);
  gfx_flash_write(addr, msg, sizeof msg);
  gfx_flash_read(addr, back, sizeof back);
  printf("flash read back: %s\r\n", strcmp(back, msg) ? "WRONG" : back);

  gfx_joy_init();
  HAL_Delay(1);
  printf("joystick 0x%02X\r\n", gfx_joy_read());
  printf("done\r\n");
  for (;;) {
    HAL_Delay(1000);
  }
}
