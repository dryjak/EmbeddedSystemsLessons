#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/printk.h>
#include "actuators.h"
#include "sensors.h"
#include <zephyr/drivers/adc.h>

#define YELLOW_LED_NODE DT_ALIAS(yellowled)
#define RED_LED_NODE DT_ALIAS(redled)
#define BUTTON_LEFT_NODE DT_ALIAS(buttonleft)
#define BUTTON_RIGHT_NODE DT_ALIAS(buttonright)
#define PIR_SENSOR_NODE DT_ALIAS(pirsensor)
    
static const struct gpio_dt_spec led_yellow = GPIO_DT_SPEC_GET(YELLOW_LED_NODE, gpios);
static const struct gpio_dt_spec led_red = GPIO_DT_SPEC_GET(RED_LED_NODE, gpios);
static const struct gpio_dt_spec button_left = GPIO_DT_SPEC_GET(BUTTON_LEFT_NODE, gpios);
static const struct gpio_dt_spec button_right = GPIO_DT_SPEC_GET(BUTTON_RIGHT_NODE, gpios);
static const struct gpio_dt_spec pir_sensor = GPIO_DT_SPEC_GET(PIR_SENSOR_NODE, gpios);

//define timer
static void alarm_timeout_handler(struct k_timer *timer_id);
K_TIMER_DEFINE(alarm_timer, alarm_timeout_handler, NULL);

//define callbacks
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
    ALARM_ON
};

static enum alarm_state alarm = ALARM_OFF;

//K_SEM_DEFINE(alarm_sem, 0, 1);

//defines
#define HEARTBEAT_PRIORITY 5
#define HEARTBEAT_STACK_SIZE 1024
#define ALARM_PRIORITY 3

#define ALARM_STACK_SIZE 1024
#define LOGGER_STACK_SIZE 1024
#define LOGGER_PRIORITY   8

//variables
AnalogSensor_t AnalogData;


    enum app_event_type {
    APP_EVENT_LEFT_BUTTON,
    APP_EVENT_RIGHT_BUTTON,
    APP_EVENT_MOTION,
    APP_EVENT_RAIN,
    APP_EVENT_TIMEOUT,
};

struct app_event {
    enum app_event_type type;
    int64_t timestamp_ms;
};

K_MSGQ_DEFINE(app_msgq, sizeof(struct app_event), 10, 4);


static void send_event(enum app_event_type type)
{
    struct app_event event = {
        .type = type,
        .timestamp_ms = k_uptime_get(),
    };

    k_msgq_put(&app_msgq, &event, K_NO_WAIT);
}


//threads
static void HeartbeatThread(void *p1, void *p2, void *p3)
{
    while (1)
    {
        //printk("Heartbeat: %lld ms\n", k_uptime_get()); 
        k_sleep(K_MSEC(1000));  
    }
}

static void RainThread(void *p1, void *p2, void *p3)
{
    while (1) {
    if (steam_sensor_water_detected(&AnalogData)) {
        send_event(APP_EVENT_RAIN);
    }
    else
    {
        alarm = ALARM_OFF;
    }

    k_sleep(K_MSEC(500));
    }
}
K_THREAD_DEFINE(rain_tid, 
    1024,
    RainThread,
    NULL, NULL, NULL,
    7, 0, 0);

K_THREAD_DEFINE(heartbeat_tid, 
    HEARTBEAT_STACK_SIZE,
    HeartbeatThread,
    NULL, NULL, NULL,
    HEARTBEAT_PRIORITY, 0, 0);

static void AlarmThread(void *p1, void *p2, void *p3)
{
    //if alarm is on then toggle led (led  = buzzer)
    while (1)
    {
        if (alarm == ALARM_ON)
        {
            printk("Alarm thread activated\n");
            gpio_pin_set_dt(&led_red, 1);
            k_sleep(K_MSEC(100));
            gpio_pin_set_dt(&led_red, 0);
            k_sleep(K_MSEC(100));
            gpio_pin_set_dt(&led_red, 1);
            k_sleep(K_MSEC(100));
            gpio_pin_set_dt(&led_red, 0);
            k_sleep(K_MSEC(700));
        }
        else
        {
        gpio_pin_set_dt(&led_red, 0);
        k_sleep(K_MSEC(250));
        }
    }
}

K_THREAD_DEFINE(alarm_tid,
    ALARM_STACK_SIZE,
    AlarmThread,
    NULL, NULL, NULL,
    ALARM_PRIORITY, 0, 0);


static void LoggerThread(void *p1, void *p2, void *p3)
{
    while (1)
    {
        printk("System alive\n");
        if(alarm == ALARM_ON)
        {
            printk("Alarm state: ON\n");
        }
        else
        {
            printk("Alarm state: OFF\n");
        }
        printk("Uptime: %lld ms\n\n", k_uptime_get()  );
        steam_sensor_read_raw(&AnalogData);
        printk("Steam sensor raw value: %d, mv: %d\n", AnalogData.buf, AnalogData.val_mv);

        k_sleep(K_MSEC(2000));

    }
}

K_THREAD_DEFINE(logger_tid, 
    LOGGER_STACK_SIZE,
    LoggerThread,
    NULL, NULL, NULL,
    LOGGER_PRIORITY, 0, 0);



static void ControlThread(void *p1, void *p2, void *p3)
{
    struct app_event event;

        while(1)
        {
        k_msgq_get(&app_msgq, &event, K_FOREVER);

        int64_t latency = k_uptime_get() - event.timestamp_ms;
        printk("Event latency: %lld ms\n", latency);

        switch (event.type) {
        case APP_EVENT_LEFT_BUTTON:
            alarm = ALARM_ON;
            printk("ARM/ALARM event\n");
            fan_set(true);
            window_close();

            break;

        case APP_EVENT_RIGHT_BUTTON:
            alarm = ALARM_OFF;
            printk("ACK/OFF event\n");
            fan_set(false);
            window_open();
            
            break;

        case APP_EVENT_MOTION:
            alarm = ALARM_ON;
            printk("MOTION event\n");
            break;

        case APP_EVENT_TIMEOUT:
            alarm = ALARM_OFF;
            printk("Alarm timeout, alarm off\n");
            break;

        case APP_EVENT_RAIN:
            alarm = ALARM_ON;
            printk("Rain detected\n");
            window_close();
            break;

        default:
            break;
        }
    }
}

K_THREAD_DEFINE(control_tid, 
    1024,
    ControlThread,
    NULL, NULL, NULL,
    6, 0, 0);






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


    if (actuators_init() != 0) {
        printk("Failed to initialize actuators\n");
        return 0;
    }

    //initialize sensors
    if (sensors_init(&AnalogData) != 0) {
        printk("Failed to initialize sensors\n");
        return 0;
    }

    
    while(1)
    {
        k_msleep(500);
    }
}


//callbacks functions
static void button_left_callback(const struct device *dev,
                         struct gpio_callback *cb,
                         uint32_t pins)
{
    send_event(APP_EVENT_LEFT_BUTTON);
    //printk("Left button pressed\n");
    //printk("LED + buzzer on\n");
}

static void button_right_callback(const struct device *dev,
                         struct gpio_callback *cb,
                         uint32_t pins)
{
    gpio_pin_set_dt(&led_red, 0);
    send_event(APP_EVENT_RIGHT_BUTTON);
    //printk("Right button pressed\n");
    //printk("LED + buzzer off\n");
}

static void pir_sensor_callback(const struct device *dev,
                         struct gpio_callback *cb,
                         uint32_t pins)
{
    //printk("Motion detected, alarm on\n");
    send_event(APP_EVENT_MOTION);
    k_timer_start(&alarm_timer, K_SECONDS(5), K_NO_WAIT);
}

static void alarm_timeout_handler(struct k_timer *timer_id)
{
    gpio_pin_set_dt(&led_red, 0);
    send_event(APP_EVENT_TIMEOUT);
    //printk("Alarm timeout, alarm off\n");
}
