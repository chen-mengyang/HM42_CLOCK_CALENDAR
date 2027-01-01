#include "app_easy_timer.h"
#include "arch_api.h"
#include "hm42.h"
#include "epd.h"
#include <string.h>
#define H(addr) (*(volatile u16 *)(addr))
#define res diag
#include "../../calendar/layout.h"
#include "../../calendar/panel_io.h"
#include "../out/prompt.h"
int fb_w,fb_h;
void dbg_print(const char *fmt,...){(void)fmt;}
void select_layout(int a,int b){(void)a;(void)b;}
enum job {IDLE,UNIT,MINUTES,TIME,DAY,PROMPT};
static enum job pending;
static bool ready,valid;
static timer_hnd work;
static unsigned polls;
static void drive(void);
static void queue(enum job mode){
    if(mode>pending)pending=mode;
    if(ready&&work==EASY_TIMER_INVALID_TIMER)work=app_easy_timer(30,drive);
}
static void prompt(void){
    unsigned p=0;
    // prompt.py packs literal and repeated runs of scanline differences.
    for(unsigned i=0;i<sizeof startup_rle;){
        unsigned code=startup_rle[i++],n=code&127;
        if(code&128)memset(fb_bw+p,startup_rle[i++],n);
        else {memcpy(fb_bw+p,startup_rle+i,n);i+=n;}
        p+=n;
    }
    for(unsigned i=50;i<sizeof fb_bw;i++)fb_bw[i]^=fb_bw[i-50];
    memset(fb_rr,0,sizeof fb_rr);
    startup_color();
}
static void pause_ms(unsigned ms){while(ms--)arch_asm_delay_us(1000);}
static int wait_ready(void){
    pause_ms(3);
    for(int i=0;i<70;i++){
        if(!epd_busy())return 1;
        pause_ms(1);
    }
    return 0;
}
static void done(int error){
    if(!error){epd_sleep();pause_ms(10);diag[7]++;}
    off();
    diag[8]=error;diag[9]=polls;diag[10]=0;
    work=EASY_TIMER_INVALID_TIMER;
    arch_set_sleep_mode(ARCH_EXT_SLEEP_ON);
    if(pending)queue(pending);
}
static void check_panel(void){
    ++polls;
    if(!epd_busy()){done(0);return;}
    if(polls>=600){done(4);return;}
    work=app_easy_timer(10,check_panel);
}
static void drive(void){
    const enum job mode=pending;
    pending=IDLE;
    diag[10]=mode;diag[11]=mode;polls=0;
    if(mode==PROMPT)prompt();
    else if(mode==DAY){if(!render_day()){done(5);return;}}
    else{
        for(int y=0;y<80;y++)memset(fb_bw+50*y,255,30);
        draw_time();
    }
    arch_set_sleep_mode(ARCH_SLEEP_OFF);
    epd_hw_open();gpio_config(0x11,0x300,0);gpio_config(0x20,0x200,0);
    epd_power(1);pause_ms(20);epd_reset(1);pause_ms(20);
    epd_reset(0);pause_ms(10);epd_reset(1);pause_ms(20);
    epd_cmd(0x12);
    if(!wait_ready()){done(1);return;}
    u8 id=0;
    epd_cmd_read(0x2f,&id,1);
    diag[12]=id;
    if(id!=0x21){done(2);return;}
    epd_init();
    epd_cmd1(0x22,0xb1);epd_cmd(0x20);
    if(!wait_ready()){done(3);return;}
    struct window w=screen;
    if(mode<DAY){
        w=clock_area;
        if(mode==UNIT)w.left=23;
        if(mode==MINUTES)w.left=16;
        epd_cmd1(0x3c,0x80);
        epd_cmd(0x32);epd_data_array(erase_write,70);
        epd_cmd1(0x46,0xe6);
        if(!wait_ready()){done(6);return;}
        epd_cmd1(0x41,1);
        u8 tmp[5];
        cursor(44,299);epd_cmd_read(0x27,tmp,5);epd_cmd1(0x41,0);
        for(int i=1;i<=4;i++)if(tmp[i]!=255){done(7);return;}
    }
    set_window(w);
    burst(0x24,fb_bw,50,w);burst(0x26,fb_rr,50,w);
    epd_cmd1(0x22,0xc7);epd_cmd(0x20);
    pause_ms(3);
    if(!epd_busy()){done(8);return;}
    work=app_easy_timer(10,check_panel);
}
void screen_boot(void){
    epd_hw_init(0x23200700,0x05210006,400,300,EPD_BWR);
    off();ready=true;work=EASY_TIMER_INVALID_TIMER;
    diag[4]=1;
    queue(valid?DAY:PROMPT);
}
void screen_set(unsigned days,unsigned h,unsigned m){
    bool refresh_day=!valid||days!=diag[5]||diag[8];
    valid=true;
    diag[5]=days;diag[6]=h*100+m;diag[15]=0;
    year=2025;month=0;date=0;wday=3;
    l_year=4;l_month=11;l_date=1;
    hour=h;minute=m;
    while(days--){date_inc();ldate_inc();}
    if(pending==PROMPT)pending=IDLE;
    queue(refresh_day?DAY:TIME);
}
void screen_minute(void){
    if(!valid)return;
    enum job mode=UNIT;
    if(++minute==60){
        minute=0;mode=TIME;
        if(++hour==24){
            hour=0;
            date_inc();
            if(year>2051){valid=false;queue(PROMPT);return;}
            ldate_inc();diag[5]++;mode=DAY;
        }
    }else if(minute%10==0)mode=MINUTES;
    diag[6]=hour*100+minute;
    queue(diag[8]?DAY:mode);
}
