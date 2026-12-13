#include "sensors.h"

#include <zephyr/device.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/sys/printk.h>

#define MY_ADC_CH DT_ALIAS(my_adc_channel)
#define MY_ADC DT_ALIAS(my_adc)

static const struct device *adc = DEVICE_DT_GET(MY_ADC);
static const struct adc_channel_cfg adc_ch = ADC_CHANNEL_CFG_DT(MY_ADC_CH); 

int sensors_init(AnalogSensor_t *AnalogData)
{
    //get Vref (mV) from Devicetree property
    AnalogData->vref_mv = DT_PROP(MY_ADC_CH, zephyr_vref_mv);

    //Make sure that ADC was initialized
    if(!device_is_ready(adc)){
        printk("ADC not ready!\n\r");
        return -1;
    }

    //configure ADC channel
    int ret = adc_channel_setup(adc, &adc_ch);
    if(ret < 0)
    {
        printk("ADC did not set up properly \n\r");
        return -1;
    }

    //initialization succeeded
    return 0;
}

//read adc value
//adc value is stored in AnalogData->buf
int steam_sensor_read_raw(AnalogSensor_t *AnalogData)
{
    //Buffer and options for ADC (defined in adc.h)
    struct adc_sequence seq = {
        .options = NULL,
        .channels = BIT(adc_ch.channel_id),
        .buffer = &AnalogData->buf,
        .buffer_size = sizeof(AnalogData->buf),
        .resolution = DT_PROP(MY_ADC_CH, zephyr_resolution),
        .oversampling = 0,
        .calibrate = false
    };

    /*
     * Implementation:
     * - configure ADC channel
     * - read raw value
     * - return ADC sample
     */
    int ret1 = adc_read(adc, &seq);
    if(ret1 < 0)
    {
        printk("Could not read ADC: %d\n\r",ret1);
        return ret1;
    }
    AnalogData->val_mv = (int32_t)AnalogData->buf;
    int ret = adc_raw_to_millivolts(adc_ref_internal(adc), adc_ch.gain, 12, &AnalogData->val_mv);
    if(ret < 0)
    {
        printk("Could not read ADC: %d\n\r",ret);
        return ret;
    }

     return 0;
}

bool steam_sensor_water_detected(AnalogSensor_t *AnalogData)
{
    if (AnalogData->val_mv > rain_threshold) //threshold for water detection
    {
        return true;
    }
    else
    {
        return false;
    }
}