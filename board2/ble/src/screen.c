#include "app_easy_timer.h"
#include "arch_api.h"
#include "hm42.h"
#include "epd.h"
#include <string.h>
#define H(addr) (*(volatile u16 *)(addr))
#define res diag
#include "../../calendar/layout.h"
#include "../out/device.h"
#include "dashboard.h"
#include "transfer.h"
#include "../../calendar/panel_io.h"
#include "../out/prompt.h"
int fb_w,fb_h;
void dbg_print(const char *fmt,...){(void)fmt;}
void select_layout(int a,int b){(void)a;(void)b;}
enum job {IDLE,DAY=4,PROMPT,ALBUM};
static enum job pending;
static bool ready,valid,album;
static u8 card[AGENDA_SIZE];
static timer_hnd work;
static unsigned polls;
// Last measurement for SWD diagnostics. 0 unavailable, 3600 full scale.
static volatile unsigned calendar_battery_mv;
static void drive(void);
static void queue(enum job mode){
    pending=mode;
    if(ready && !rx.mode && work==EASY_TIMER_INVALID_TIMER)work=app_easy_timer(30,drive);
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
    else if(mode==DAY){
        // Sample at rest, before powering the panel's charge pump.
        calendar_battery_mv=measure_battery_mv();
        if(!render_dashboard(card,calendar_battery_mv)){done(5);return;}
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
void screen_abort(void){
    rx.mode=0;
    if(pending)queue(pending);
}
bool screen_queued(void){return pending!=IDLE;}
bool screen_receive(const u8 *p,unsigned n,bool start){
    // An active panel refresh has already consumed both buffers. A queued
    // image, however, still needs them and may not be overwritten.
    if(start)return ready && !pending && begin_frame(p,n);
    return append_frame(p,n,fb_bw,fb_rr);
}
bool screen_set(unsigned days,const u8 *stamp){
    if(!frame_ready(stamp))return false;
    album=rx.mode==PHOTO;
    // A plain FF01 write adjusts the clock without replacing stored events.
    // Select the format from the verified frame, never from user flag bits.
    if(rx.mode && !album){
        bool extended=rx.mode==AGENDA;
        unsigned size=extended ? AGENDA_SIZE : CARD_SIZE;
        memcpy(card,fb_bw,size);
        card[0]=(card[0] & 1) | (extended ? EXTENDED_AGENDA : 0);
    }
    rx.mode=0;
    valid=true;
    hour=stamp[5];minute=stamp[6];
    diag[5]=days;diag[6]=hour*100+minute;diag[15]=0;
    year=2025;month=0;date=0;wday=3;
    l_year=4;l_month=11;l_date=1;
    while(days--){date_inc();ldate_inc();}
    queue(album?ALBUM:DAY);
    return true;
}
void screen_minute(void){
    if(!valid||album)return;
    if(++minute==60){
        minute=0;
        if(++hour==24){
            hour=0;
            date_inc();
            if(year>2051){valid=false;queue(PROMPT);return;}
            ldate_inc();diag[5]++;
            queue(DAY);
        }
    }
    diag[6]=hour*100+minute;
}
