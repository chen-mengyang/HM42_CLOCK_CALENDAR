#include "core.h"
#define IRQ (1u<<15)
#define CLK H(0x5000000a)
#define PEND W(0xe000e200)
#define CLEAR W(0xe000e280)
#define CTRL H(0x50003400)
#define ON H(0x50003402)
#define M H(0x50003404)
#define N H(0x50003406)
static void tick(void){
    while(!(PEND&IRQ))__asm volatile("dsb\n wfi\n isb":::"memory");
    CLEAR=IRQ;
}
int main(void){
    init();
    res[0]=0x54494d52;
    W(0xe000e180)=~0u;
    W(0xe000ed10)=0;
    H(0x50003302)=2;
    H(0x50000004)|=8; CTRL=4;
    ON=16383;M=8191;N=8191;
    CLEAR=IRQ;
    W(0xe000e100)=IRQ;
    CTRL=5;
    ms(3);
    res[1]=PEND;
    res[2]=M;
    res[3]=(H(0x50000024)<<16)|H(0x50000012);
    CLEAR=IRQ;
    tick();
    for(int i=0;i<3;i++){
        unsigned st=W(0xe000e018);tick();
        res[4+i]=(st-W(0xe000e018))&0xffffff;
    }
    if(res[6]>7900000 && res[6]<8100000){
        CLK=(CLK&~3)|2;
        for(int i=0;i<50&&(CLK&0x80);i++){}
        res[7]=CLK;
        if(!(CLK&0x80))CLK|=4;
        res[8]=CLK;
        tick();
        unsigned st=W(0xe000e018);
        tick();
        res[9]=(st-W(0xe000e018))&0xffffff;
        CLK&=~4;
        unsigned timeout=5000;
        while(!(H(0x50000014)&0x80)&&--timeout){}
        res[10]=H(0x50000014);
        if(timeout)CLK&=~3;
        res[11]=CLK;
        tick();
        res[12]=CLK;
    }
    CTRL=0;
    res[0]=0x444f4e45;
    for(;;){}
}
