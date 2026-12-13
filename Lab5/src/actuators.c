#include "actuators.h"

#include <errno.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/device.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/sys/printk.h>
#include <zephyr/drivers/buzzer.h>

#define FAN_ACTUATOR_NODE  DT_ALIAS(fancontrol)
#define SERVO_NODE         DT_NODELABEL(servo)

#define SERVO_MIN_PULSE_NS DT_PROP(SERVO_NODE, min_pulse)
#define SERVO_MAX_PULSE_NS DT_PROP(SERVO_NODE, max_pulse)
#define RED_LED_NODE DT_ALIAS(redled)
#define BUZZER_NODE DT_ALIAS(buzzer0)

#define TONE_C5_HZ 523U
#define TONE_E5_HZ 659U
#define TONE_G5_HZ 784U

static const struct gpio_dt_spec led_red = GPIO_DT_SPEC_GET(RED_LED_NODE, gpios);
static const struct device  *buzzer       = DEVICE_DT_GET(BUZZER_NODE);

static const struct gpio_dt_spec fan_actuator = GPIO_DT_SPEC_GET(FAN_ACTUATOR_NODE, gpios);
static const struct pwm_dt_spec  servo        = PWM_DT_SPEC_GET(SERVO_NODE);

/* Prywatny stan pozycji szyby — aktualizowany dopiero po potwierdzeniu zapisu przez sprzęt */
static uint32_t current_pulse_ns = SERVO_MAX_PULSE_NS;

enum direction {
	DOWN,
	UP,
};

/* Prywatna funkcja pomocnicza (enkapsulacja + brak duplikacji obsługi błędów) */
static int servo_set_pulse(uint32_t pulse_ns)
{
    int ret = pwm_set_pulse_dt(&servo, pulse_ns);
    if (ret < 0) {
        printk("ERROR: Failed to set servo pulse to %u ns (err %d)\n", pulse_ns, ret);
        return ret;
    }

    current_pulse_ns = pulse_ns;
    return 0;
}

int actuators_init(void)
{
    int ret;

    if (!gpio_is_ready_dt(&fan_actuator)) {
        printk("ERROR: Fan actuator device not ready\n");
        return -ENODEV;
    }

    if (!pwm_is_ready_dt(&servo)) {
        printk("ERROR: Servo PWM device not ready\n");
        return -ENODEV;
    }

    if (!device_is_ready(buzzer)) {
        printk("ERROR: Buzzer PWM device not ready\n");
        return -ENODEV;
    }
    ret = buzzer_set_volume(buzzer, 50);
    if (ret < 0)
        {
            printk("ERROR: Buzzer GPIO set failed (err %d)\n", ret);
            return ret;
        }

    if (!gpio_is_ready_dt(&led_red)) {
        printk("Red LED device not ready\n");
        return -ENODEV;
    }

    ret = gpio_pin_configure_dt(&fan_actuator, GPIO_OUTPUT_INACTIVE);
    if (ret < 0) {
        printk("ERROR: Fan GPIO configure failed (err %d)\n", ret);
        return ret;
    }

    /* Bezpieczna pozycja startowa: szyba zamknięta (max_pulse) */
    ret = servo_set_pulse(SERVO_MAX_PULSE_NS);
    if (ret < 0) {
        return ret;
    }

    ret = gpio_pin_configure_dt(&led_red, GPIO_OUTPUT_INACTIVE);
    if (ret < 0) {
        printk("ERROR: LED GPIO configure failed (err %d)\n", ret);
        return ret;
    }

    //check timer once
    uint64_t cycles_per_sec = 0;

    ret = pwm_get_cycles_per_sec(servo.dev, servo.channel, &cycles_per_sec);
    if (ret < 0) {
        //printk("ERROR: Failed to get PWM clock (err %d)\n", ret);
        return ret;
    }

    printk("Servo PWM clock: %llu Hz\n", cycles_per_sec);
    return 0;
}

void window_open(void)
{
    if (servo_set_pulse(SERVO_MAX_PULSE_NS) == 0) {
        //printk("Window OPEN (pulse: %u ns)\n", current_pulse_ns);
    }
}

void window_close(void)
{
    if (servo_set_pulse(SERVO_MIN_PULSE_NS) == 0) {
        //printk("Window CLOSED (pulse: %u ns)\n", current_pulse_ns);
    }
}

void fan_set(bool on)
{
    int ret = gpio_pin_set_dt(&fan_actuator, on ? 1 : 0);
    if (ret < 0) {
        printk("ERROR: Fan GPIO set failed (err %d)\n", ret);
        return;
    }

    //printk("Fan %s\n", on ? "ON" : "OFF");
}

void buzzer_set(bool on)
{
    int ret = gpio_pin_set_dt(&led_red, on ? 1 : 0);
    if (ret < 0) {
        printk("ERROR: Buzzer GPIO set failed (err %d)\n", ret);
        return;
    }

}

void buzzer_pwm_set(bool on)
{
    if (on)
    {
        int ret = 		buzzer_tone(buzzer, TONE_C5_HZ, BUZZER_DURATION_FOREVER);
        if (ret < 0)
        {
            printk("ERROR: Buzzer GPIO set failed (err %d)\n", ret);
            return;
        }
    }
    else
    {
        int ret = buzzer_stop(buzzer);
        if (ret < 0)
        {
            printk("ERROR: Buzzer GPIO set failed (err %d)\n", ret);
            return;
        }
    }
}
