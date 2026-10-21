#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/printk.h>

#define LED0 		DT_ALIAS(led0)
#define LED1 		DT_ALIAS(led1)
#define SW0_NODE    DT_ALIAS(sw0)
#define SW1_NODE    DT_ALIAS(sw1)

static const struct gpio_dt_spec Led0 = GPIO_DT_SPEC_GET(LED0, gpios);
static const struct gpio_dt_spec Led1 = GPIO_DT_SPEC_GET(LED1, gpios);
static const struct gpio_dt_spec Sw0 = GPIO_DT_SPEC_GET(SW0_NODE, gpios);
static const struct gpio_dt_spec Sw1 = GPIO_DT_SPEC_GET(SW1_NODE, gpios);


static struct gpio_callback button_left_cb;
static struct gpio_callback button_right_cb;

static void button_left_callback(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
	printk("Left button pressed\n");
	gpio_pin_set_dt(&Led0, 1);
}

static void button_right_callback(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
	printk("Right button pressed\n");
	gpio_pin_set_dt(&Led0, 0);
}



int main(void)
{
	// int counter = 0;
	// int counter1 = 0;
	// int counter_long_toggle = 0;
	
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

	//configure leds as output
	gpio_pin_configure_dt(&Led0, GPIO_OUTPUT_INACTIVE);
	gpio_pin_configure_dt(&Led1, GPIO_OUTPUT_ACTIVE);

	//configure buttons as inputs
	gpio_pin_configure_dt(&Sw0, GPIO_INPUT);
	gpio_pin_configure_dt(&Sw1, GPIO_INPUT);

	gpio_pin_interrupt_configure_dt(&Sw0, GPIO_INT_EDGE_TO_ACTIVE);
	gpio_pin_interrupt_configure_dt(&Sw1, GPIO_INT_EDGE_TO_ACTIVE);

	//register callbacks for buttons
	gpio_init_callback(&button_left_cb, button_left_callback, BIT(Sw0.pin));
	gpio_init_callback(&button_right_cb, button_right_callback, BIT(Sw1.pin));


	gpio_add_callback(Sw0.port, &button_left_cb);
	gpio_add_callback(Sw1.port, &button_right_cb);



	while (1)
	{
		// int left = gpio_pin_get_dt(&Sw0);
		// int right = gpio_pin_get_dt(&Sw1);
		
		// printk("Left = %d\n", left);
		// printk("Right = %d\n", right);



		// gpio_pin_toggle_dt(&Led0);
		// gpio_pin_toggle_dt(&Led1);

		// if(counter1 == 10)
		// {
		// 	gpio_pin_toggle_dt(&Led0);
			// 	gpio_pin_toggle_dt(&Led1);
		// 	k_sleep(K_MSEC(5000));
		// 	gpio_pin_toggle_dt(&Led0);
		// 	gpio_pin_toggle_dt(&Led1);

		// 	printk("Long toggle: %d\n", counter_long_toggle++);
		// 	counter1 = 0;
		// }

		// printk("LED0 toggle: %d\n", counter++);
		// counter1++;



		 k_sleep(K_MSEC(500));
	}
	return 0;
}
