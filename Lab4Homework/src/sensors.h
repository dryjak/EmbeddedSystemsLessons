
#ifndef SENSORS_H
#define SENSORS_H

#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>

#define MY_ADC_CH DT_ALIAS(my_adc_channel)
#define MY_ADC DT_ALIAS(my_adc)
#define ADC_SLEEP_TIME  100
static const struct device *adc = DEVICE_DT_GET(MY_ADC);
static const struct adc_channel_cfg adc_ch = ADC_CHANNEL_CFG_DT(MY_ADC_CH); 
 
typedef struct{

    int ret;
    uint16_t buf;
    uint16_t val_mv;
    int32_t vref_mv;

}AnalogSensor_t; 

int sensors_init(AnalogSensor_t *AnalogData);
int steam_sensor_read_raw(AnalogSensor_t *AnalogData);

#endif /* SENSORS_H */
