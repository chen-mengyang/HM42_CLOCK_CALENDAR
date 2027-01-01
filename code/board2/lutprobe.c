#define main panel_test_main
#include "panel.c"
#undef main
int main(void){
    init();
    res[1]=flash();
    pin=a;
    epd_hw_init(0x23200700,0x05210006,400,300,EPD_BWR);
    epd_hw_open();gpio_config(0x11,0x300,0);gpio_config(0x20,0x200,0);
    epd_power(1);ms(20);epd_reset(1);ms(20);epd_reset(0);ms(10);epd_reset(1);ms(20);
    epd_cmd(0x12);
    if(!wait_busy(500,3))stop(0xbad00004);
    res[4]=status(0x2f,0x100);res[5]=status(0x2f,0x200);
    if(res[4]!=0x21||res[5]!=0x21)stop(0xbad00005);
    epd_init();
    epd_cmd1(0x22,0xb1);epd_cmd(0x20);
    if(!wait_busy(500,6))stop(0xbad00006);
    epd_cmd_read(0x33,buf,200);
    epd_cmd_read(0x1b,buf+200,2);
    epd_cmd_read(0x2d,buf+208,12);
    res[7]=epd_lut_size();
    epd_cmd_read(0x33,buf+256,180);
    epd_cmd(0x12);ms(30);
    epd_cmd1(0x10,1);ms(30);
    res[8]=H(0x50000020);
    res[9]=H(0x50000024);
    res[10]=H(0x5000000a);
    res[11]=H(0x50000012);
    stop(0x4c555431);
}
