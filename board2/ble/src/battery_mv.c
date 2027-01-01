#include "hm42.h"
#include "adc.h"
#include <stddef.h>

// DA14585 SDK adc_get_vbat_sample() sums two opposite-polarity 10-bit
// conversions at 3x attenuation and powers the ADC down on return.
unsigned measure_battery_mv(void){
    if(!GetBits16(SYS_STAT_REG,PER_IS_UP) || GetBits16(GP_ADC_CTRL_REG,GP_ADC_EN))
        return 0;
    const bool boost=GetBits16(ANA_STATUS_REG,BOOST_SELECTED)!=0;
    adc_init(NULL);
    adc_offset_calibrate(ADC_INPUT_MODE_SINGLE_ENDED);
    unsigned total=0;
    for(int i=0;i<3;i++){
        unsigned raw=adc_get_vbat_sample(boost);
        if(!raw || raw>2046u)return 0;
        total+=raw;
    }
    // Three clipped pairs: report the nominal range limit, never an
    // extrapolated value. No in-range code can yield 3600 mV.
    if(total==3u*2046u)return 3600u;
    // 3600 mV full scale / 2048 counts / 3 readings, rounded once.
    return (total*75u+64u)>>7;
}
