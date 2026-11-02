#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/printk.h>

#define YELLOW_LED_NODE DT_ALIAS(yellowled)
static const struct gpio_dt_spec led_yellow = GPIO_DT_SPEC_GET(YELLOW_LED_NODE, gpios);

#define RED_LED_NODE DT_ALIAS(redled)
static const struct gpio_dt_spec led_red = GPIO_DT_SPEC_GET(RED_LED_NODE, gpios);

#define BUTTON_LEFT_NODE DT_ALIAS(buttonleft)
static const struct gpio_dt_spec button_left = GPIO_DT_SPEC_GET(BUTTON_LEFT_NODE, gpios);

int main(void)
{
    if (!gpio_is_ready_dt(&led_yellow)) {
        printk("Yellow LED device not ready\n");
        return 0;
    }
    if (!gpio_is_ready_dt(&led_red)) {
        printk("Red LED device not ready\n");
        return 0;
    }
    if (!gpio_is_ready_dt(&button_left)) {
        printk("Left button device not ready\n");
        return 0;
    }
    gpio_pin_configure_dt(&led_yellow, GPIO_OUTPUT_INACTIVE);
    gpio_pin_configure_dt(&led_red, GPIO_OUTPUT_INACTIVE);
    gpio_pin_configure_dt(&button_left, GPIO_INPUT);

    while(1)
    {
        if(gpio_pin_get_dt(&button_left))
        {
            gpio_pin_set_dt(&led_yellow, 1);
            gpio_pin_set_dt(&led_red, 0);
            printk("Button pressed, Yellow LED on, Red LED off\n");
        }
        else
        {
            gpio_pin_set_dt(&led_yellow, 0);
            gpio_pin_set_dt(&led_red, 1);
            printk("Button released, Yellow LED off, Red LED on\n");
        }

        k_msleep(50);
    }
}
