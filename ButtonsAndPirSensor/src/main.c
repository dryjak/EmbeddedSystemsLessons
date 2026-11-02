#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/printk.h>

#define YELLOW_LED_NODE DT_ALIAS(yellowled)
static const struct gpio_dt_spec led_yellow = GPIO_DT_SPEC_GET(YELLOW_LED_NODE, gpios);

#define RED_LED_NODE DT_ALIAS(redled)
static const struct gpio_dt_spec led_red = GPIO_DT_SPEC_GET(RED_LED_NODE, gpios);

#define BUTTON_LEFT_NODE DT_ALIAS(buttonleft)
static const struct gpio_dt_spec button_left = GPIO_DT_SPEC_GET(BUTTON_LEFT_NODE, gpios);

#define BUTTON_RIGHT_NODE DT_ALIAS(buttonright)
static const struct gpio_dt_spec button_right = GPIO_DT_SPEC_GET(BUTTON_RIGHT_NODE, gpios);

#define PIR_SENSOR_NODE DT_ALIAS(pirsensor)
static const struct gpio_dt_spec pir_sensor = GPIO_DT_SPEC_GET(PIR_SENSOR_NODE, gpios);

//define timer
static void alarm_timeout_handler(struct k_timer *timer_id);
K_TIMER_DEFINE(alarm_timer, alarm_timeout_handler, NULL);

static struct gpio_callback pir_sensor_cb_data;
static struct gpio_callback button_left_cb_data;
static struct gpio_callback button_right_cb_data;

//callback functions
static void button_left_callback(const struct device *dev,
                         struct gpio_callback *cb,
                         uint32_t pins);
static void button_right_callback(const struct device *dev,
                         struct gpio_callback *cb,
                         uint32_t pins);
static void pir_sensor_callback(const struct device *dev,
                         struct gpio_callback *cb,
                         uint32_t pins);


enum alarm_state {
    ALARM_OFF,
    ALARM_ON,
};

static enum alarm_state alarm = ALARM_OFF;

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
    if (!gpio_is_ready_dt(&button_right)) {
        printk("Right button device not ready\n");
        return 0;
    }
    if (!gpio_is_ready_dt(&pir_sensor)) {
        printk("PIR sensor device not ready\n");
        return 0;
    }
    gpio_pin_configure_dt(&led_yellow, GPIO_OUTPUT_INACTIVE);
    gpio_pin_configure_dt(&led_red, GPIO_OUTPUT_INACTIVE);
    gpio_pin_configure_dt(&button_left, GPIO_INPUT);
    gpio_pin_configure_dt(&button_right, GPIO_INPUT);
    gpio_pin_configure_dt(&pir_sensor, GPIO_INPUT);

    //callbacks
    gpio_pin_interrupt_configure_dt(&button_left, GPIO_INT_EDGE_TO_ACTIVE);
    gpio_pin_interrupt_configure_dt(&button_right, GPIO_INT_EDGE_TO_ACTIVE);
    gpio_pin_interrupt_configure_dt(&pir_sensor, GPIO_INT_EDGE_TO_ACTIVE);

    gpio_init_callback(&button_left_cb_data, button_left_callback, BIT(button_left.pin));
    gpio_add_callback(button_left.port, &button_left_cb_data);

    gpio_init_callback(&button_right_cb_data, button_right_callback, BIT(button_right.pin));
    gpio_add_callback(button_right.port, &button_right_cb_data);

    gpio_init_callback(&pir_sensor_cb_data, pir_sensor_callback, BIT(pir_sensor.pin));
    gpio_add_callback(pir_sensor.port, &pir_sensor_cb_data);

    while(1)
    {
        // if(gpio_pin_get_dt(&button_left))
        // {
        //     gpio_pin_set_dt(&led_yellow, 1);
        //     gpio_pin_set_dt(&led_red, 0);
        //     printk("Left button pressed, Yellow LED on, Red LED off\n");
        // }
        // if(gpio_pin_get_dt(&button_right))
        // {
        //     gpio_pin_set_dt(&led_yellow, 0);
        //     gpio_pin_set_dt(&led_red, 1);
        //     printk("Right button pressed, Yellow LED off, Red LED on\n");
        // }

        k_msleep(500);
    }
}


//callbacks
static void button_left_callback(const struct device *dev,
                         struct gpio_callback *cb,
                         uint32_t pins)
{
    gpio_pin_set_dt(&led_red, 1);
    alarm = ALARM_ON;
    printk("Left button pressed\n");
    printk("LED + buzzer on\n");
}

static void button_right_callback(const struct device *dev,
                         struct gpio_callback *cb,
                         uint32_t pins)
{
    gpio_pin_set_dt(&led_red, 0);
    alarm = ALARM_OFF;
    printk("Right button pressed\n");
    printk("LED + buzzer off\n");
}

static void pir_sensor_callback(const struct device *dev,
                         struct gpio_callback *cb,
                         uint32_t pins)
{
    printk("Motion detected, alarm on\n");
    gpio_pin_set_dt(&led_red, 1);
    alarm = ALARM_ON;
    k_timer_start(&alarm_timer, K_SECONDS(5), K_NO_WAIT);
}

static void alarm_timeout_handler(struct k_timer *timer_id)
{
    alarm = ALARM_OFF;
    gpio_pin_set_dt(&led_red, 0);
    //gpio_pin_set_dt(&buzzer, 0);
    printk("Alarm timeout, alarm off\n");
}