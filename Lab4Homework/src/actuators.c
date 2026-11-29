#include "actuators.h"

#include <errno.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/device.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/sys/printk.h>

#define FAN_ACTUATOR_NODE  DT_ALIAS(fancontrol)
#define SERVO_NODE         DT_NODELABEL(servo)

#define SERVO_MIN_PULSE_NS DT_PROP(SERVO_NODE, min_pulse)
#define SERVO_MAX_PULSE_NS DT_PROP(SERVO_NODE, max_pulse)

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

    //check timer once
    uint64_t cycles_per_sec = 0;

    ret = pwm_get_cycles_per_sec(servo.dev, servo.channel, &cycles_per_sec);
    if (ret < 0) {
        printk("ERROR: Failed to get PWM clock (err %d)\n", ret);
        return ret;
    }

    printk("Servo PWM clock: %llu Hz\n", cycles_per_sec);
    return 0;
}

void window_open(void)
{
    if (servo_set_pulse(SERVO_MIN_PULSE_NS) == 0) {
        printk("Window OPEN (pulse: %u ns)\n", current_pulse_ns);
    }
}

void window_close(void)
{
    if (servo_set_pulse(SERVO_MAX_PULSE_NS) == 0) {
        printk("Window CLOSED (pulse: %u ns)\n", current_pulse_ns);
    }
}

void fan_set(bool on)
{
    int ret = gpio_pin_set_dt(&fan_actuator, on ? 1 : 0);
    if (ret < 0) {
        printk("ERROR: Fan GPIO set failed (err %d)\n", ret);
        return;
    }

    printk("Fan %s\n", on ? "ON" : "OFF");
}

