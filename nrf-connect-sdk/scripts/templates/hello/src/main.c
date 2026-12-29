/* Prints on the console (the DK's USB serial port, 115200 8N1) and blinks LED1. */
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/printk.h>

static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);

int main(void)
{
	gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);
	printk("hello world from %s\n", CONFIG_BOARD_TARGET);
	for (int i = 1; ; i++) {
		gpio_pin_toggle_dt(&led);
		printk("tick %d\n", i);
		k_msleep(500);
	}
}
