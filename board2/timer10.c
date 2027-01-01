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
    H(0x50000004)|=8; CTRL=0;
    ON=4905;M=127;N=127;
    CLEAR=IRQ;
    W(0xe000e100)=IRQ;
    CTRL=1;
    ms(3);ON=32758;
    res[1]=PEND;
    res[2]=M;
    res[3]=(H(0x50000024)<<16)|H(0x50000012);
    CLEAR=IRQ;
    res[4]=ON;
    CLK=2;
    while(CLK&128){}
    CLK|=4;
    for(int j=0;j<3;j++){
        unsigned st=W(0xe000e018);tick();
        res[5+j]=(st-W(0xe000e018))&0xffffff;
        res[8+j]=ON;
    }
    CLK&=~4;
    while(!(H(0x50000014)&0x80)){}
    CLK=0;
    CTRL=0;res[0]=0x444f4e45;
    for(;;){}
}
