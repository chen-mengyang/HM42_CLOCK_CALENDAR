#pragma once
// DA14585 TIMER0 from XTAL32K. PRIMASK stays set. On Cortex-M0 a pending
// enabled interrupt wakes WFI even with PRIMASK set; acknowledge it here
// instead of installing an IRQ table over the original firmware's vectors.
#define TIMER_IRQ (1u<<15)
#define CLK_CTRL H(0x5000000a)
#define PENDING W(0xe000e200)
#define ACK_IRQ W(0xe000e280)
#define TIMER_CTRL H(0x50003400)
#define TIMER_ON H(0x50003402)
#define TIMER_M H(0x50003404)
#define TIMER_N H(0x50003406)
#define SYSTICK W(0xe000e010)
#define SYSTICK_LOAD W(0xe000e014)
#define SYSTICK_VAL W(0xe000e018)
#define ICSR W(0xe000ed04)
#define WAIT_IRQ() __asm volatile("dsb\n wfi\n isb":::"memory")
static unsigned slot, due;

static void clock_start(unsigned ms_in_minute){
    if(ms_in_minute>=60000)fail(12);
    if(!(H(0x50000012)&8) || !(H(0x50000020)&1) || (H(0x50000024)&0x1000))fail(13);
    W(0xe000e180)=~0u;  // ICER
    W(0xe000ed10)=0;    // ordinary sleep, keep Timer0 powered
    ICSR=(1u<<25)|(1u<<27);
    H(0x50003302)=2;    // release SWTIM freeze
    H(0x50000004)|=8;   // timer clock gate
    slot=ms_in_minute/10000;
    unsigned first=10000-ms_in_minute%10000;
    if(first<30)first=30;
    // PWM period 256 LP ticks. The /10 ON counter expires just before the
    // last PWM boundary. 1280 periods = 327680 crystal ticks = 10 seconds.
    TIMER_CTRL=0;
    TIMER_ON=((first*128+500)/1000)*256/10-10;
    TIMER_M=TIMER_N=127;
    ACK_IRQ=TIMER_IRQ;
    W(0xe000e100)=TIMER_IRQ;
    TIMER_CTRL=1;
    ms(3);
    TIMER_ON=32758;
    if(!(PENDING&TIMER_IRQ))fail(14);
    ACK_IRQ=TIMER_IRQ;  // startup pulse, not an elapsed interval
    SYSTICK=0;
}
static void collect_ticks(void){
    if(PENDING&TIMER_IRQ){
        ACK_IRQ=TIMER_IRQ;
        ++res[16];
        if(++slot==6){slot=0;due++;}
        res[17]=slot;
    }
}
// Wait for short display delays with CPU halted. Count Timer0 pulses even
// during a long tricolour refresh, without moving the next minute deadline.
static void nap(unsigned duration_ms){
    SYSTICK_LOAD=duration_ms*16000u-1;
    SYSTICK_VAL=0;
    SYSTICK=7;
    while(!(ICSR&(1u<<26))){
        WAIT_IRQ();
        collect_ticks();
    }
    SYSTICK=0;
    ICSR=1u<<25;
    collect_ticks();
}
static void wait_minute(void){
    collect_ticks();
    if(!due){
        CLK_CTRL=(CLK_CTRL&~3u)|2;
        while(CLK_CTRL&0x80){}
        CLK_CTRL|=4; // stop XTAL16M only AFTER switching system clock
        res[18]=CLK_CTRL;
        while(!due){
            WAIT_IRQ();
            collect_ticks();
        }
        CLK_CTRL&=~4u;
        while(!(H(0x50000014)&0x80)){}
        CLK_CTRL&=~3u;
        while(!(CLK_CTRL&0x80)){}
        res[19]=CLK_CTRL;
    }
    --due;
}
