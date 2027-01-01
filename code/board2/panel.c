#include "core.h"
#ifdef HM_CALENDAR
#include "calendar/layout.h"
#endif
// DA14585 packed pins: CS, BS, RST, SCLK, SDI, D/C, BUSY, EN
static const u8 a[]={0x21,0x11,7,0,6,5,0x20,0x23};
static const u8 b[]={0x21,0x22,0x10,1,0x20,7,0x11,0x23};
static const u8 *pin;
static int same(const u8 *x,const u8 *y){
    for(int i=0;i<8;i++)if(x[i]!=y[i])return 0;
    return 1;
}
static u32 status(int cmd,int pull){
    epd_cmd(cmd);
    gpio_config(pin[4],pull,0);
    gpio_set(pin[5],1);gpio_set(pin[0],0);
    u32 val=0;
    for(int i=0;i<8;i++){
        gpio_set(pin[3],0);
        for(volatile int k=0;k<5;k++){}
        val=val*2+gpio_get(pin[4]);
        gpio_set(pin[3],1);
    }
    gpio_set(pin[0],1);gpio_config(pin[4],0x300,0);
    return val;
}
static int wait_busy(int timeout,int index){
    for(int i=0;i<timeout;i++){
        if(epd_busy())res[index]=i+1;
        else if(i>20)return 1;
        ms(1);
    }
    return 0;
}
int fb_w,fb_h;
static __attribute__((noreturn)) void stop(u32 code){
    epd_hw_close();gpio_config(pin[1],0,0);res[0]=code;
    for(;;){}
}
static void draw(void){
    epd_init();
    epd_cmd1(0x22,0xb1);epd_cmd(0x20);
    if(!wait_busy(2500,9))stop(0xbad00009);
    for(int p=0;p<2;p++){
        epd_cmd1(0x4e,0);epd_cmd2(0x4f,0,0);epd_cmd(p?0x26:0x24);
#ifdef HM_CALENDAR
        epd_data_array(p?fb_rr:fb_bw,15000);
#else
        for(int y=0;y<300;y++){
            for(int x=0;x<50;x++){
                int border=y<5||y>=295||!x||x==49;
                int solid=y<230?x<17:((x/3+y/20)&1);
                int red=!border&&y<230&&x>=33;
                epd_data(p?(red?255:0):(border||solid?0:255));
            }
        }
#endif
    }
    res[0]=0x44524157;
    epd_cmd1(0x22,0xc7);epd_cmd(0x20);
    if(!wait_busy(55000,10))stop(0xbad0000a);
    ms(100);epd_cmd1(0x10,1);ms(50);
    stop(res[10]>200?0x444f4e45:0xbad0000b);
}
int main(void){
    init();res[1]=flash();
    u8 cfg[16];sf_read(0x39000,16,cfg);
    if(cfg[0]!=3 || (cfg[1]!=1&&cfg[1]!=0xff&&cfg[1]!=0)){
        res[0]=0xbad00001;for(;;){}
    }
    pin=a;
    if(cfg[1]==1){
        if(same(cfg+8,b))pin=b;
        else if(!same(cfg+8,a)){res[0]=0xbad00002;for(;;){}}
    }
    res[2]=pin==a?0xa:0xb;
#ifdef HM_CALENDAR
    // Keep EN low until the host has validated the rendered two-plane image.
    gpio_config(pin[7],0x300,0);
    res[0]=0x54494d45;
    while(!res[12]){}
    if(!render_clock(res[12])){res[0]=0xbad00006;for(;;){}}
    res[0]=0x50524556;
    while(res[8]!=0x474f3432){}
#endif
    epd_hw_init(pin==a?0x23200700:0x23111000,pin==a?0x05210006:0x07210120,400,300,EPD_BWR);
    epd_hw_open();gpio_config(pin[1],0x300,0);
    gpio_config(pin[6],0x200,0);
    epd_power(1);ms(100);
    epd_reset(1);ms(100);epd_reset(0);ms(1);
    if(gpio_get(pin[2])){gpio_config(pin[2],0,0);epd_power(0);res[0]=0xbad00003;for(;;){}}
    ms(99);epd_reset(1);ms(100);
    epd_cmd(0x12);
    if(!wait_busy(1000,3))stop(0xbad00004);
    res[4]=status(0x2f,0x100);res[5]=status(0x2f,0x200);
    gpio_config(pin[6],0x100,0);ms(2);res[6]=epd_busy();
    gpio_config(pin[6],0x200,0);ms(2);res[7]=epd_busy();
    if(!res[3] && (res[4]!=res[5]||res[4]==0xff||res[6]!=res[7]))stop(0xbad00005);
    res[0]=0x52445931;
    for(int i=0;i<600;i++){
        if(res[8]==0x474f3432)draw();
        ms(100);
    }
    stop(0x49444c45);
}
