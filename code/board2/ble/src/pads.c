#include "gpio.h"
#include "user_periph_setup.h"
#include "arch.h"
#include "syscntl.h"
void GPIO_reservations(void){
    RESERVE_GPIO(FLASH_CS,GPIO_PORT_0,GPIO_PIN_3,PID_GPIO);
    RESERVE_GPIO(EPD_EN,GPIO_PORT_2,GPIO_PIN_3,PID_GPIO);
    RESERVE_GPIO(EPD_BS,GPIO_PORT_1,GPIO_PIN_1,PID_GPIO);
}
void set_pad_functions(void){
    GPIO_ConfigurePin(GPIO_PORT_0, GPIO_PIN_3, OUTPUT, PID_GPIO, true);
    GPIO_ConfigurePin(GPIO_PORT_2, GPIO_PIN_3, OUTPUT, PID_GPIO, false);
    GPIO_ConfigurePin(GPIO_PORT_1, GPIO_PIN_1, OUTPUT, PID_GPIO, false);
}
void periph_init(void){
    SetBits16(PMU_CTRL_REG, PERIPH_SLEEP, 0);
    while (!(GetWord16(SYS_STAT_REG) & PER_IS_UP)){}
    SetBits16(CLK_16M_REG, XTAL16_BIAS_SH_ENABLE, 1);
    patch_func();
    set_pad_functions();
    GPIO_set_pad_latch_en(true);
}
