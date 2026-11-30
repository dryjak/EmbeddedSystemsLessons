#include "sensors.h"

static const struct device *adc = DEVICE_DT_GET(MY_ADC);
static const struct adc_channel_cfg adc_ch = ADC_CHANNEL_CFG_DT(MY_ADC_CH); 

int sensors_init(AnalogSensor_t *AnalogData)
{
    //get Vref (mV) from Devicetree property
    AnalogData->vref_mv = DT_PROP(MY_ADC_CH, zephyr_vref_mv);

    //Buffer and options for ADC (defined in adc.h)
    struct adc_sequence seq = {
        .channels = BIT(adc_ch.channel_id),
        .buffer = AnalogData->buf,
        .buffer_size = sizeof(AnalogData->buf),
        .resolution = DT_PROP(MY_ADC_CH, zephyr_resolution)
    };

    //Make sure that ADC was initialized
    if(!device_is_ready(adc)){
        printk("ADC not ready!\n\r");
        return;
    }

    //configure ADC channel
    ret = adc_channel_setup(adc, &adc_ch);
    if(ret < 0)
    {
        printk("ADC did not set up properly \n\r");
        return;
    }
}

//read adc value
int steam_sensor_read_raw(AnalogSensor_t *AnalogData)
{

    /*
     * Implementation:
     * - configure ADC channel
     * - read raw value
     * - return ADC sample
     */
    ret = adc_read(adc, &seq);
    if(ret < 0)
    {
        printk("Could not read ADC: %d\n\r",ret);
        continue;
    }

    //return calculated adc value

     return AnalogData->buf;
     kdelay(ADC_SLEEP_TIME);
}