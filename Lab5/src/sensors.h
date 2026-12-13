
#ifndef SENSORS_H
#define SENSORS_H

#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <zephyr/devicetree.h>

#define rain_threshold 500 //threshold for water detection in mV

typedef struct{

    uint16_t buf;
    int32_t val_mv;
    int32_t vref_mv;

}AnalogSensor_t; 

int sensors_init(AnalogSensor_t *AnalogData);
int steam_sensor_read_raw(AnalogSensor_t *AnalogData);
bool steam_sensor_water_detected(AnalogSensor_t *AnalogData);


#endif /* SENSORS_H */
