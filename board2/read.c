#include "core.h"
int main(void){
    init();
    res[1]=flash();
    sf_read(0x39000,16,(u8*)&res[4]);
    sf_read(0x3a000,32,(u8*)&res[8]);
    res[0]=0x424f4f54;
    for(;;){
        u32 req=res[2];
        if(!req||req>64)continue;
        u32 addr=(req-1)*32768;
        gpio_set(3,0);
        fspi_trans(3);fspi_trans(addr>>16);fspi_trans((addr>>8)&255);fspi_trans(0);
        for(int i=0;i<32768;i++){
            unsigned v=0;
            for(int j=0;j<8;j++){
                H(0x50003004)=1;
                __asm volatile("nop");
                H(0x50003002)=1;
                v=2*v+((H(0x50003000)>>5)&1);
            }
            buf[i]=(u8)v;
        }
        H(0x50003004)=1;gpio_set(3,1);
        u32 hash=2166136261u;
        for(int i=0;i<32768;i++) hash=(hash^buf[i])*16777619u;
        res[3]=hash;
        __asm volatile("dmb":::"memory");
        res[2]=0;
        res[0]=0x52440000|req;
    }
}
