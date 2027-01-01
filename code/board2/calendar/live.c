#include "../core.h"
#include "layout.h"

int fb_w, fb_h;
enum { TIME_ROWS=80, WIDTH_BYTES=50, TIME_BYTES=30 };
static const u8 pins[8]={0x21,0x11,7,0,6,5,0x20,0x23};
#include "panel_io.h"
static void fail(u32 code){
    if(code>2)off();
    res[0]=0xbad00000|code;
    for(;;)__asm volatile("wfi");
}
#include "clock.h"
static void wait_panel(unsigned limit,int idx){
    unsigned step=idx==10?10:1;
    unsigned n=2;
    nap(2);
    while(epd_busy()){
        if(n>=limit)fail(idx);
        nap(step);
        n+=step;
    }
    res[idx]=n;
}
static void open_panel(void){
    epd_hw_open();gpio_config(0x11,0x300,0);gpio_config(0x20,0x200,0);
    epd_power(1);nap(20);epd_reset(1);nap(20);epd_reset(0);nap(10);epd_reset(1);nap(20);
    epd_cmd(0x12);
    wait_panel(500,3);
    u8 id;
    epd_cmd_read(0x2f,&id,1);
    res[4]=id;
    if(id!=0x21)fail(4);
    epd_init();
    epd_cmd1(0x22,0xb1);epd_cmd(0x20);
    wait_panel(500,9);
}
static void mask_screen(void){
    epd_cmd1(0x46,0xe6);  // controller fills all 400x300 mask bits with 1
    wait_panel(500,5);
    epd_cmd1(0x41,1);
    u8 check[5];
    for(int i=0;i<3;i++){
        cursor(i*22,i==2?299:i*120);
        epd_cmd_read(0x27,check,sizeof check);
        for(int j=1;j<5;j++)if(check[j]!=255)fail(20+i);
    }
    epd_cmd1(0x41,0);
}
enum mode { FULL, FIRST, DIGIT, CLEAN };
static void paint(enum mode mode,struct window w){
    res[0]=0x44524157;
    res[6]=mode;
    res[7]=(w.left<<24)|(w.right<<16)|(w.top<<8)|w.bottom;
    res[8]=2*(w.right-w.left+1)*(w.bottom-w.top+1);
    open_panel();
    if(mode!=FULL){
        epd_cmd1(0x3c,0x80);
        epd_cmd(0x32);epd_data_array(erase_write,70);
        mask_screen();
    }
    set_window(w);
    burst(0x24,fb_bw,WIDTH_BYTES,w);
    // No red in the clock area. Its zero red bits select the two driven
    // entries, while the mask outside this window stays all ones.
    burst(0x26,fb_rr,WIDTH_BYTES,w);
    epd_cmd1(0x22,0xc7);epd_cmd(0x20);
    wait_panel(mode==FULL?60000:5000,10);
    if(res[10]<20)fail(11);
    nap(10);epd_sleep();nap(10);
    off();
    res[20]++;
    res[21]=(hour<<8)|minute;
    res[0]=0x444f4e45;
}
void next_minute(void){
    if(++minute>=60){
        minute=0;
        if(++hour>=24){
            hour=0;
            date_inc();
            if(year>2051)fail(23);
            ldate_inc();
            if(!render_day())fail(6);
            paint(FULL,screen);
            return;
        }
    }
    for(int y=0;y<TIME_ROWS;y++)memset(fb_bw+y*WIDTH_BYTES,255,TIME_BYTES);
    draw_time();
    if(res[15])fail(6);
    // Byte boundaries for DSEG7_66 at (5,12). Clean the whole digit cell
    // including erased strokes, even after 8 -> 9 -> 0 or 0 -> 1.
    struct window w=clock_area;
    if(minute%10){
        w.left=23;  // x=184..239, minute units
        paint(DIGIT,w);
    }else{
        if(minute)w.left=16; // x=128..239, both minute digits
        paint(CLEAN,w);
    }
}
int main(void){
    init();res[1]=flash();
    u8 cfg[16];sf_read(0x39000,16,cfg);
    gpio_set(3,0);fspi_trans(0xb9);gpio_set(3,1);fspi_exit();
    if(cfg[0]!=3 || (cfg[1]!=1&&cfg[1]!=0xff&&cfg[1]!=0))fail(1);
    if(cfg[1]==1)for(int i=0;i<8;i++)if(cfg[8+i]!=pins[i])fail(2);
    epd_hw_init(0x23200700,0x05210006,400,300,EPD_BWR);
    off();
    // A fresh boot can leave only RC32K enabled. Start the fitted crystal
    // before publishing TIME so that startup delay is not added to the clock.
    if(!(H(0x50000020)&1)){
        H(0x50000020)|=1;
        ms(1500);
    }
    H(0x50000012)|=8;
    H(0x50000020)&=~0x80u;
    if(CLK_CTRL&0x80)H(0x50000022)&=~1u; // RC16M is unused on XTAL16M
    res[0]=0x54494d45;
    while(!res[12]){}
    u32 sync=res[11];
    clock_start(sync&0xffff);
    if(!render_clock(res[12]))fail(6);
    if(sync>>31)paint(FULL,screen);
    else paint(FIRST,clock_area);
    for(;;){
        wait_minute();
        next_minute();
    }
}
