#ifndef ALARM_H
#define ALARM_H

#include <stdio.h>
#include <stdbool.h>
//#include <zephyr/kernel.h>
enum system_state {
    STATE_DISARMED,
    STATE_ARMED,
    STATE_ALARM,
    STATE_ACKNOWLEDGED,
};


#endif /* ALARM_H */