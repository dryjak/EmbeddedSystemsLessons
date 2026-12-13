#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/printk.h>
#include "actuators.h"
#include "sensors.h"
#include <zephyr/drivers/adc.h>

#define YELLOW_LED_NODE DT_ALIAS(yellowled)
#define BUTTON_LEFT_NODE DT_ALIAS(buttonleft)
#define BUTTON_RIGHT_NODE DT_ALIAS(buttonright)
#define PIR_SENSOR_NODE DT_ALIAS(pirsensor)
#define BUTTON_GAS_NODE DT_ALIAS(buttongas)

static const struct gpio_dt_spec led_yellow = GPIO_DT_SPEC_GET(YELLOW_LED_NODE, gpios);
static const struct gpio_dt_spec button_left = GPIO_DT_SPEC_GET(BUTTON_LEFT_NODE, gpios);
static const struct gpio_dt_spec button_right = GPIO_DT_SPEC_GET(BUTTON_RIGHT_NODE, gpios);
static const struct gpio_dt_spec pir_sensor = GPIO_DT_SPEC_GET(PIR_SENSOR_NODE, gpios);
static const struct gpio_dt_spec button_gas = GPIO_DT_SPEC_GET(BUTTON_GAS_NODE, gpios);

//variables
AnalogSensor_t AnalogData;
static volatile bool slow_blink_enabled = false;
static volatile bool fast_blink_enabled = false;

//define callbacks
static struct gpio_callback pir_sensor_cb_data;
static struct gpio_callback button_left_cb_data;
static struct gpio_callback button_right_cb_data;
static struct gpio_callback button_gas_cb_data;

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
static void gas_sensor_callback(const struct device *dev,
                         struct gpio_callback *cb,
                         uint32_t pins);
//events
enum app_event_type {
    APP_EVENT_ARM_BUTTON,
    APP_EVENT_ACK_BUTTON,
    APP_EVENT_MOTION,
    APP_EVENT_RAIN,
    APP_EVENT_GAS,
    APP_EVENT_TIMEOUT,
};
struct app_event {
    enum app_event_type type; 
    int64_t timestamp_ms;
};

typedef enum {
    STATE_DISARMED,
    STATE_ARMED,
    STATE_ALARM,
    STATE_ACKNOWLEDGED,
}CurrentState_t;

//private variables
CurrentState_t current_state = STATE_DISARMED;
volatile uint8_t WindowState = 0; //0 - closed, 1 - open
volatile uint8_t FanState = 0; //0 - off, 1 - on
volatile uint8_t PIRState = 0; //0 - no motion, 1 - motion detected
volatile uint8_t BuzzerState = 0; //0 - off, 1 - on

typedef struct{
    uint8_t State;
    uint16_t Rain;
    uint8_t Motion;
    uint8_t Fan;
    uint8_t Window;
    uint32_t Uptime;
}SystemInfo_t;
SystemInfo_t SystemInfo;

K_MUTEX_DEFINE(status_mutex);

//private functions prototypes
void handle_arm_button(void);
void handle_ack_button(void);
void handle_motion_detected(void);
void handle_rain_detected(void);
void handle_gas_detected(void);
void handle_timeout(void);

K_SEM_DEFINE(alarm_sem, 0, 1);
static void AlarmThread(void *p1, void *p2, void *p3)
{
    while (1)
    {
        static uint8_t buzzer_prev = 0;

        if (current_state == STATE_ALARM) 
        {
            slow_blink_enabled = 0;

            //blink yellow led fast and turn on buzzer
            BuzzerState = 1;
            if(buzzer_prev == 0)
            {
                gpio_pin_set_dt(&led_yellow, 1);
                buzzer_pwm_set(true);
                //buzzer_set(true);
                buzzer_prev = 1;
            }
            else
            {
                gpio_pin_set_dt(&led_yellow, 0);
                //buzzer_set(false);
                buzzer_pwm_set(false);
                buzzer_prev = 0;
            }
            
            printk("ALARM: LED toggle\n");
            printk("ALARM: Buzzer beep\n");

            k_sem_take(&alarm_sem, K_MSEC(500));
            //k_sleep(K_MSEC(500));
            
        }

        else
        {
            //k_sleep(K_MSEC(1000));
            //buzzer_set(false);
            buzzer_pwm_set(false);
            buzzer_prev = 0;
            k_sem_take(&alarm_sem, K_FOREVER);
        }
        
    }
}
K_THREAD_DEFINE(alarm_thread_id, 1024, AlarmThread, NULL, NULL, NULL, 3, 0, 0);


static void LoggerThread(void *p1, void *p2, void *p3)
{
    while (1)
    {
        k_sleep(K_MSEC(2000));
        k_mutex_lock(&status_mutex, K_FOREVER);
        uint8_t State = SystemInfo.State;
        uint16_t Rain = SystemInfo.Rain;
        uint8_t Motion = SystemInfo.Motion;
        uint8_t Fan = SystemInfo.Fan;
        uint8_t Window = SystemInfo.Window;
        uint32_t Uptime = k_uptime_get();

        k_mutex_unlock(&status_mutex);
        switch (State) {
            case STATE_DISARMED:
                printk("System State: Disarmed\n");
                break;
            case STATE_ARMED:
                printk("System State: Armed\n");
                break;
            case STATE_ALARM:
                printk("System State: Alarm\n");
                break;
            case STATE_ACKNOWLEDGED:
                printk("System State: Acknowledged\n");
                break;
            default:
                printk("System State: Unknown\n");
                break;
        }
        printk("Rain:   %d,\nMotion: %d,\n", Rain, Motion);
        printk("Window: %s\n", (Window == 1) ? "Open" : "Closed");
        printk("Fan:    %s\n", (Fan == 1) ? "On" : "Off");
        printk("Uptime: %d\n\n", Uptime);
    }
}
K_THREAD_DEFINE(logger_thread_id, 1024, LoggerThread, NULL, NULL, NULL, 8, 0, 0);

K_MSGQ_DEFINE(app_msgq, sizeof(struct app_event), 16, 4);
static void send_event(enum app_event_type type) 
{
    struct app_event event = {
        .type = type,
        .timestamp_ms = k_uptime_get(),
    };
    k_msgq_put(&app_msgq, &event, K_NO_WAIT);
}

//control thread
static void ControlThread(void *p1, void *p2, void *p3)
{
    struct app_event event;
    while (1) {
        k_msgq_get(&app_msgq, &event, K_FOREVER);

        int64_t latency = k_uptime_get() - event.timestamp_ms;
        //printk("Event latency: %lld ms\n", latency);

        switch (event.type) {
            case APP_EVENT_ARM_BUTTON:
                handle_arm_button();
                break;
            case APP_EVENT_ACK_BUTTON:
                handle_ack_button();
                break;
            case APP_EVENT_MOTION:
                handle_motion_detected();
                break;
            case APP_EVENT_RAIN:
                handle_rain_detected();
                break;
            case APP_EVENT_GAS:
                handle_gas_detected();
                break;
            case APP_EVENT_TIMEOUT:
                handle_timeout();
                break;
            default:
                printk("Unknown event type: %d\n", event.type);
                break;
        }

        k_mutex_lock(&status_mutex, K_FOREVER);
        SystemInfo.State = current_state;
        //stemInfo.Rain = AnalogData.val_mv;
        SystemInfo.Motion = PIRState;
        SystemInfo.Fan = FanState;
        SystemInfo.Window = WindowState;
        //SystemInfo.Uptime = latency;
        k_mutex_unlock(&status_mutex);  
    }
}
K_THREAD_DEFINE(control_thread_id, 1024, ControlThread, NULL, NULL, NULL, 5, 0, 0);

//timer 
static void ack_timeout_handler(struct k_timer *timer_id)
{
    send_event(APP_EVENT_TIMEOUT);
}
K_TIMER_DEFINE(timeout_timer, ack_timeout_handler, NULL);

//sensor thread
static void SensorThread(void *p1, void *p2, void *p3)
{
static bool rain_active_prev = false;
    while (1) 
    {
        //each 500ms read rain sensor
        if (steam_sensor_read_raw(&AnalogData) == 0)
        {
            bool rain = steam_sensor_water_detected(&AnalogData);
            
            k_mutex_lock(&status_mutex, K_FOREVER);
            SystemInfo.Rain = AnalogData.val_mv;
            k_mutex_unlock(&status_mutex);

            if (rain && !rain_active_prev) 
            {
                send_event(APP_EVENT_RAIN);
            }
            else if (!rain && rain_active_prev) 
            {
                send_event(APP_EVENT_RAIN);
            }

            rain_active_prev = rain;
        };

        
        k_sleep(K_MSEC(500));
    }
}
K_THREAD_DEFINE(sensor_thread_id, 1024, SensorThread, NULL, NULL, NULL, 6, 0, 0);

void led_blink_thread(void *p1, void *p2, void *p3)
{
    while (1) {
        if (slow_blink_enabled) {
            gpio_pin_toggle_dt(&led_yellow);
            k_sleep(K_MSEC(1000));
        }
         else {
            k_sleep(K_MSEC(100));
        }
    }
}
K_THREAD_DEFINE(led_blink_thread_id, 1024, led_blink_thread, NULL, NULL, NULL, 7, 0, 0);

void actuator_thread(void *p1, void *p2, void *p3)
{
    while (1) {
        if (FanState == 1) {
            fan_set(true);
        } else {
            fan_set(false);
        }

        if (WindowState == 1) {
            window_open();
        } else {
            window_close();
        }

        k_sleep(K_MSEC(1000));
    }
}
K_THREAD_DEFINE(actuator_thread_id, 1024, actuator_thread, NULL, NULL, NULL, 6, 0, 0);

int main(void)
{

    if (!gpio_is_ready_dt(&led_yellow)) {
        printk("Yellow LED device not ready\n");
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

    if (sensors_init(&AnalogData) != 0) {
        printk("Error initializing sensors\n");
        return 0;
    }

    if (!gpio_is_ready_dt(&button_gas)) {
        printk("Gas button device not ready\n");
        return 0;
    }

    //actuators init
    actuators_init();

    gpio_pin_configure_dt(&led_yellow, GPIO_OUTPUT_INACTIVE);
    gpio_pin_configure_dt(&button_left, GPIO_INPUT);
    gpio_pin_configure_dt(&button_right, GPIO_INPUT);
    gpio_pin_configure_dt(&pir_sensor, GPIO_INPUT);
    gpio_pin_configure_dt(&button_gas, GPIO_INPUT);


    //configure interrupts for buttons and pir sensor
    gpio_pin_interrupt_configure_dt(&button_left, GPIO_INT_EDGE_TO_ACTIVE);
    gpio_pin_interrupt_configure_dt(&button_right, GPIO_INT_EDGE_TO_ACTIVE);
    gpio_pin_interrupt_configure_dt(&pir_sensor, GPIO_INT_EDGE_TO_ACTIVE);
    gpio_pin_interrupt_configure_dt(&button_gas, GPIO_INT_EDGE_TO_ACTIVE);
    
    //callbacks for gpios
    gpio_init_callback(&button_left_cb_data, button_left_callback, BIT(button_left.pin));
    gpio_add_callback(button_left.port, &button_left_cb_data);

    gpio_init_callback(&button_right_cb_data, button_right_callback, BIT(button_right.pin));
    gpio_add_callback(button_right.port, &button_right_cb_data);

    gpio_init_callback(&pir_sensor_cb_data, pir_sensor_callback, BIT(pir_sensor.pin));
    gpio_add_callback(pir_sensor.port, &pir_sensor_cb_data);

    gpio_init_callback(&button_gas_cb_data, gas_sensor_callback, BIT(button_gas.pin));
    gpio_add_callback(button_gas.port, &button_gas_cb_data);

    while (1) {
        k_sleep(K_MSEC(1000));
    }
}

//callbacks functions
static void button_left_callback(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
    static int64_t last_press_button_left = 0;
    int64_t now = k_uptime_get();

    if ((now - last_press_button_left) < 200) {
        return;
    }

    last_press_button_left = now;
    send_event(APP_EVENT_ARM_BUTTON);
}

static void button_right_callback(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
    static int64_t last_press_button_right = 0;
    int64_t now = k_uptime_get();

    if ((now - last_press_button_right) < 200) {
        return;
    }

    last_press_button_right = now;
    send_event(APP_EVENT_ACK_BUTTON);
}

static void pir_sensor_callback(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
    static int64_t last_press_pir_sensor = 0;
    int64_t now = k_uptime_get();

    if ((now - last_press_pir_sensor) < 200) {
        return;
    }

    last_press_pir_sensor = now;
    PIRState = 1;
    send_event(APP_EVENT_MOTION);
}

static void gas_sensor_callback(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
    static int64_t last_press_gas_sensor = 0;
    int64_t now = k_uptime_get();

    if ((now - last_press_gas_sensor) < 200) {
        return;
    }

    last_press_gas_sensor = now;
    send_event(APP_EVENT_GAS);
}


//private functions
void handle_arm_button(void)
{
    if(current_state == STATE_DISARMED) 
    {
        current_state = STATE_ARMED;
        slow_blink_enabled = true;
        printk("Left button\n");
    } 
    else if (current_state == STATE_ARMED) 
    {
        current_state = STATE_DISARMED;
        gpio_pin_set_dt(&led_yellow, 0);
        slow_blink_enabled = false;
        printk("Left button\n");
        //window_open();
        WindowState = 1;
        //fan_set(false);
        FanState = 0;
    }
}

void handle_ack_button(void)
{
    // Implementation for handling ack button event
    //gpio_pin_toggle_dt(&led_red);
    if (current_state == STATE_ALARM) {
        current_state = STATE_ACKNOWLEDGED;
        printk("ACKNOWLEDGED\n");
        k_sem_give(&alarm_sem);
        gpio_pin_set_dt(&led_yellow, 0);

        //start the timer
        k_timer_start(&timeout_timer, K_MSEC(5000), K_NO_WAIT);
        printk("Timeout\n");

        //buzzer_off();
        PIRState = 0;
        FanState = 0;
        BuzzerState = 0;


    }
}

void handle_motion_detected(void)
{
    if(current_state == STATE_ARMED) {
        current_state = STATE_ALARM;
        k_sem_give(&alarm_sem);

        fast_blink_enabled = true;
        printk("Motion detected! Alarm triggered!\n");
        
    }
}

void handle_rain_detected(void)
{
    // Implementation for handling rain detected event
    printk("Rain detected, value: %d\n", AnalogData.val_mv);
    if (current_state == STATE_ARMED || current_state == STATE_ALARM) {
        //current_state = STATE_ARMED;

        if (AnalogData.val_mv > rain_threshold)
        {//close the window
            printk("Rain detected!\n");
            printk("Closing window\n");
            //window_close();
            //fan_set(false);
            WindowState = 0;
        }
        else if(AnalogData.val_mv <= rain_threshold)
        {//open window
            printk("Rain stopped!\n");
            printk("Opening window\n");
            //window_open();
            //fan_set(true);
            WindowState = 1;
        }
    }
}

void handle_gas_detected(void)
{
    // Implementation for handling gas detected event
    if (current_state != STATE_ALARM)
    {
        current_state = STATE_ALARM;
        k_sem_give(&alarm_sem);
    }
    printk("Gas detected! Alarm triggered!\n");
    //fan_set(true);
    FanState = 1;
}

void handle_timeout(void)
{
    if (current_state == STATE_ACKNOWLEDGED) {
        current_state = STATE_ARMED;
        slow_blink_enabled = true;
        printk("ARMED\n");
    }
}