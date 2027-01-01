#pragma once
#include <stdint.h>
#include <stddef.h>
#include "hmtime.inc"
#include "sfont16.h"
#include "font66.h"

// Same two-plane format as HMCLOCK. The verified 4.2" panel uses white
// in its B/W plane under red. Rewriting both bits also allows knockout text.
u8 fb_bw[15000] __attribute__((section(".planes.bw"),aligned(4)));
u8 fb_rr[15000] __attribute__((section(".planes.rr"),aligned(4)));
static void pixel(int x,int y,int col){
    if((unsigned)x>=400 || (unsigned)y>=300){res[15]++;return;}
    int n=y*50+x/8, m=128>>(x&7);
    if(col==BLACK)fb_bw[n]&=~m;else fb_bw[n]|=m;
    if(col==RED)fb_rr[n]|=m;else fb_rr[n]&=~m;
}
static void box(int x,int y,int w,int h,int col){
    for(int j=0;j<h;j++)for(int i=0;i<w;i++)pixel(x+i,y+j,col);
}
// HMCLOCK epd_gui glyph format: advance, width, height, x/y bearing, MSB first.
static const u8 *glyph(const u8 *font,int code){
    int n=font[0]+256*font[1];
    for(int i=0;i<n;i++){
        const u8 *r=font+2+4*i;
        if(r[0]+256*r[1]==code)return font+r[2]+256*r[3];
    }
    res[15]++;return NULL;
}
static int next_code(const u8 **s){
    int a=*(*s)++;
    if(a<128)return a;
    int b=*(*s)++&63;
    if(a<224)return (a&31)*64+b;
    return (a&15)*4096+b*64+(*(*s)++&63);
}
// Scale in eighths. Measure and paint using the same bearings.
static int text_run(const u8 *font,const char *str,int x,int y,int scale,int col){
    const u8 *s=(const u8*)str;
    int advance=0;
    while(*s){
        const u8 *f=glyph(font,next_code(&s));if(!f)continue;
        int width=f[1],height=f[2],left=advance+(int8_t)f[3],top=(int8_t)f[4];
        if(col>=0)for(int j=0;j<height;j++)for(int i=0;i<width;i++){
            if(!(f[5+j*((width+7)/8)+i/8]&(128>>(i&7))))continue;
            int u=(left+i)*scale/8,v=(top+j)*scale/8;
            box(x+u,y+v,(left+i+1)*scale/8-u,(top+j+1)*scale/8-v,col);
        }
        advance+=f[0];
    }
    return advance*scale/8;
}
static void center(const char *s,int cx,int y,int scale,int col){
    int w=text_run(sfont16,s,0,0,scale,-1);
    text_run(sfont16,s,cx-w/2,y,scale,col);
}
static char *cat(char *p,const char *s){while(*s)*p++=*s++;*p=0;return p;}
static char *num(char *p,int n,int digits){
    if(n>=10||digits>1)p=num(p,n/10,digits-1);
    *p++='0'+n%10;*p=0;return p;
}
static void draw_time(void){
    char t[6];char *p=num(t,hour,2);*p++=':';num(p,minute,2);
    text_run(F_DSEG7_66,t,5,12,8,BLACK);
}
static void heading(void){
    char t[80];char *p;
    draw_time();
    box(240,12,2,66,BLACK);
    p=cat(num(t,year,4),"年");p=cat(num(p,month+1,1),"月");cat(num(p,date+1,1),"日");
    center(t,320,6,text_run(sfont16,t,0,0,10,-1)<=148?10:9,BLACK);
    p=cat(cat(t,"星期"),wday_str[wday]);
    if(holiday_str)p=cat(cat(p,"  "),holiday_str);
    if(jieqi_str && !holiday_str)cat(cat(p,"  "),jieqi_str);
    center(t,320,32,text_run(sfont16,t,0,0,10,-1)<=148?10:8,RED);
    int lm=l_month&127,hi=l_date/10,lo=l_date%10;
    if(lo==9&&hi>0)hi+=2;
    p=cat(t,(l_month&128)?"闰":"");
    p=cat(cat(p,lday_str_lo[lm?lm:12]),"月");
    p=cat(cat(p,lday_str_hi[hi]),lday_str_lo[lo]);
    if(jieqi_str&&holiday_str)cat(cat(p," "),jieqi_str);
    center(t,320,57,9,BLACK);
}
static void calendar_grid(void){
    int first=(wday-date%7+13)%7; // Monday = 0
    int days=get_month_day(month);
    int rows=(first+days+6)/7;
    box(11,90,270,28,BLACK);
    box(281,90,108,28,RED);
    for(int k=0;k<7;k++)center(wday_str[(k+1)%7],38+54*k,94,9,WHITE);
    for(int r=1;r<rows;r++)box(11,121+174*r/rows,378,1,BLACK);
    for(int d=0;d<days;d++){
        int pos=first+d,c=pos%7,r=pos/7;
        int x=38+c*54,y=121+(2*r+1)*87/rows;
        int scale=rows==6?13:16, color=c>=5?RED:BLACK;
        if(d==date){
            int h=rows==6?26:32;
            box(x-21,y-h/2,42,h,RED);
            color=WHITE;
        }
        char t[4];num(t,d+1,1);
        center(t,x,y-10*scale/8,scale,color);
    }
}
static int render_day(void){
    get_holiday();
    res[13]=year*10000+(month+1)*100+date+1;
    res[14]=((l_year+2020)<<16)|((l_month+1)<<8)|(l_date+1);
    memset(fb_bw,255,sizeof fb_bw);memset(fb_rr,0,sizeof fb_rr);
    heading();calendar_grid();
    return !res[15];
}
// Packed mailbox: days since 2025-01-01, hour and minute, plus a valid bit.
static int render_clock(u32 stamp){
    if(!(stamp>>31))return 0;
    unsigned days=(stamp>>16)&32767;
    hour=(stamp>>8)&255;minute=stamp&255;
    if(days>=9861||hour>=24||minute>=60)return 0;
    for(unsigned i=0;i<days;i++){date_inc();ldate_inc();}
    return render_day();
}
