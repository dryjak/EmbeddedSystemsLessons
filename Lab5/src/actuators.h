#ifndef ACTUATORS_H
#define ACTUATORS_H

#include <stdio.h>
#include <stdbool.h>
//#include <zephyr/kernel.h>

int actuators_init(void);
void alarm_led_set(bool on);
void buzzer_set(bool on);
void fan_set(bool on);
void window_open(void);
void window_close(void);
void door_open(void);
void door_close(void);

void buzzer_set(bool on);
void buzzer_pwm_set(bool on);


#endif /* ACTUATORS_H */