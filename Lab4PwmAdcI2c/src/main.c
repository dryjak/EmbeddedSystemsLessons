#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/printk.h>
#include "actuators.h"
#include "sensors.h"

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
volatile uint8_t ButtonLeftFlag = 0;
volatile uint8_t ButtonRightFlag = 0;
volatile uint8_t PIRSensorFlag = 0;
volatile uint8_t AlarmFlag = 0;
volatile uint8_t AlarmTimeoutFlag = 0;

    enum app_event_type {
    APP_EVENT_LEFT_BUTTON,
    APP_EVENT_RIGHT_BUTTON,
    APP_EVENT_MOTION,
    APP_EVENT_TIMEOUT,
};

struct app_event {
    enum app_event_type type;
    int64_t timestamp_ms;
};


//threads
static void HeartbeatThread(void *p1, void *p2, void *p3)
{
    while (1)
    {
        //printk("Heartbeat: %lld ms\n", k_uptime_get()); 
        k_sleep(K_MSEC(1000));  
    }
}

K_THREAD_DEFINE(heartbeat_tid, 
    HEARTBEAT_STACK_SIZE,
    HeartbeatThread,
    NULL, NULL, NULL,
    HEARTBEAT_PRIORITY, 0, 0);

static void AlarmThread(void *p1, void *p2, void *p3)
{
    //TODO: I want to add buzzer that performs action:
    //100ms on, 100 ms off, 100 ms on, 700ms off
    //In order to do that could i just make somethiing like this :
    //
    // uint16_t buzzer_table[4] = {100, 100, 100, 700};
    // uint8_t buzzer_action[4] = {1, 0, 1, 0};
    // for(uint8_t i = 0; i < 4; i++)
    // {
    //     if(buzzer_action[i] == 1)
    //     {
    //         //turn buzzer on
    //         k_sleep(buzzer_table[i]);
    //     }
    //     else
    //     {
    //         //turn buzzer off
    //         ksleep(buzzer_table[i]);
    //     }
    // }
    //is that idea correct?



    //if alarm is on then toggle led fast
    while (1)
    {
        //k_sem_take(&alarm_sem, K_FOREVER);

        if (alarm == ALARM_ON)
        {
            printk("Alarm thread activated\n");
                for (int i = 0; i < 10; i++) 
                {
                    gpio_pin_toggle_dt(&led_red);
                    //gpio_pin_toggle_dt(&buzzer);
                    k_sleep(K_MSEC(250));
                }
            //TODO: add buzzer on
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
        k_sleep(K_MSEC(2000));

    }
}

K_THREAD_DEFINE(logger_tid, 
    LOGGER_STACK_SIZE,
    LoggerThread,
    NULL, NULL, NULL,
    LOGGER_PRIORITY, 0, 0);

K_MSGQ_DEFINE(app_msgq, sizeof(struct app_event), 10, 4);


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
            printk("ARM/ALARM event\n");
            break;

        case APP_EVENT_RIGHT_BUTTON:
            printk("ACK/OFF event\n");
            break;

        case APP_EVENT_MOTION:
            printk("MOTION event\n");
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



static void send_event(enum app_event_type type)
{
    struct app_event event = {
        .type = type,
        .timestamp_ms = k_uptime_get(),
    };

    k_msgq_put(&app_msgq, &event, K_NO_WAIT);
}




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
        if(ButtonLeftFlag)
        {
            fan_set(true);
            ButtonLeftFlag = 0;
            printk("Left button pressed, Yellow LED on, Red LED off, fan on\n");
        }
        if(ButtonRightFlag) 
        {
            fan_set(false);

            ButtonRightFlag = 0;
            printk("Right button pressed, Yellow LED off, Red LED on, fan off\n");
        }
        if(PIRSensorFlag)
        {
            PIRSensorFlag = 0;
            printk("Motion detected, alarm on\n");
        }
        if(AlarmTimeoutFlag)    
        {
            AlarmTimeoutFlag = 0;
            printk("Alarm timeout, alarm off\n");
        }   
        k_msleep(500);
    }
}


//callbacks functions
static void button_left_callback(const struct device *dev,
                         struct gpio_callback *cb,
                         uint32_t pins)
{
    ButtonLeftFlag = 1;
    //gpio_pin_set_dt(&led_red, 1);
    alarm = ALARM_ON;
    send_event(APP_EVENT_LEFT_BUTTON);
    //printk("Left button pressed\n");
    //printk("LED + buzzer on\n");
}

static void button_right_callback(const struct device *dev,
                         struct gpio_callback *cb,
                         uint32_t pins)
{
    ButtonRightFlag = 1;
    gpio_pin_set_dt(&led_red, 0);
    alarm = ALARM_OFF;
    send_event(APP_EVENT_RIGHT_BUTTON);
    //printk("Right button pressed\n");
    //printk("LED + buzzer off\n");
}

static void pir_sensor_callback(const struct device *dev,
                         struct gpio_callback *cb,
                         uint32_t pins)
{
    PIRSensorFlag = 1;
    //printk("Motion detected, alarm on\n");
    //gpio_pin_set_dt(&led_red, 1);
    alarm = ALARM_ON;
    send_event(APP_EVENT_MOTION);
    k_timer_start(&alarm_timer, K_SECONDS(5), K_NO_WAIT);
    //k_sem_give(&alarm_sem);
}

static void alarm_timeout_handler(struct k_timer *timer_id)
{
    AlarmTimeoutFlag = 1;
    alarm = ALARM_OFF;
    gpio_pin_set_dt(&led_red, 0);
    //gpio_pin_set_dt(&buzzer, 0);
    send_event(APP_EVENT_TIMEOUT);
    //printk("Alarm timeout, alarm off\n");
}
