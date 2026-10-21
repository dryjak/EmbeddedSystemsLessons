#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/printk.h>

#define LED0 DT_ALIAS(led0)
#define LED1 DT_ALIAS(led1)

static const struct gpio_dt_spec Led0 = GPIO_DT_SPEC_GET(LED0, gpios);
static const struct gpio_dt_spec Led1 = GPIO_DT_SPEC_GET(LED1, gpios);	


int main(void)
{
	int counter = 0;
	int counter1 = 0;
	int counter_long_toggle = 0;
	
	if(!gpio_is_ready_dt(&Led0)) 
	{
		printk("LED0 device not ready\n");
		return 0;
	}
		if(!gpio_is_ready_dt(&Led1)) 
	{
		printk("LED1 device not ready\n");
		return 0;
	}

	gpio_pin_configure_dt(&Led0, GPIO_OUTPUT_INACTIVE);
	gpio_pin_configure_dt(&Led1, GPIO_OUTPUT_ACTIVE);

	while (1)
	{
		gpio_pin_toggle_dt(&Led0);
		gpio_pin_toggle_dt(&Led1);

		if(counter1 == 10)
		{
			gpio_pin_toggle_dt(&Led0);
			gpio_pin_toggle_dt(&Led1);
			k_sleep(K_MSEC(5000));
			gpio_pin_toggle_dt(&Led0);
			gpio_pin_toggle_dt(&Led1);

			printk("Long toggle: %d\n", counter_long_toggle++);
			counter1 = 0;
		}

		printk("LED0 toggle: %d\n", counter++);
		counter1++;
		k_sleep(K_MSEC(500));
	}
	return 0;
}
