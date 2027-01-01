#pragma once
// Included after calendar/layout.h. Coordinates and 1-bit label masks are for
// the native 400x300 panel. The two 15 kB planes remain available for photos.
#include "dashboard_art.h"

static void dash_blit(const u8 *bits, int x, int y, int w, int h, int ink){
    for(int j=0;j<h;j++,bits+=(w+7)/8)
        for(int i=0;i<w;i++)
            if(bits[i/8] & (128>>(i&7)))
                pixel(x+i,y+j,ink);
}

// Fixed-size cells keep the grid and percentages aligned without linking the
// clock display's large segment font or its full holiday dictionary.
static int dash_label(int x, int y, const char *label, int ink){
    const u8 *s=(const u8 *)label;
    while(*s){
        int code=next_code(&s);
        unsigned i=0;
        while(i<sizeof dash_codes/sizeof *dash_codes && dash_codes[i]!=code)i++;
        if(i==sizeof dash_codes/sizeof *dash_codes){res[15]++;break;}
        dash_blit(dash_labels+32*i,x,y,16,16,ink);
        x+=16;
    }
    return x;
}

// size 0 = weather detail, 1 = normal numbers, 2 = large temperature or date.
static int dash_num(int x, int y, int v, int digits, int size, int ink){
    char t[8];
    char *s=t;
    if(v<0){*s++='-';v=-v;}
    num(s,v,digits);
    for(s=t;*s;s++){
        int index=*s=='-'?10:*s-'0';
        if(size==2){
            dash_blit(dash_big+176*index,x,y,32,44,ink);
            x+=32;
        }else if(size==1){
            dash_blit(dash_numbers+32*index,x,y,10,16,ink);
            x+=10;
        }else{
            dash_blit(dash_small+14*index,x,y,8,14,ink);
            x+=8;
        }
    }
    return x;
}

static int dash_count(int v){
    return (v<0)+(v<=-10 || v>=10)+1;
}

static void dash_heading(void){
    dash_blit(dash_title,9,7,112,24,RED);
    dash_blit(dash_subtitle,128,19,96,10,BLACK);
    int x=dash_num(249,12,year,4,1,BLACK);
    dash_num(x,12,-(month+1),2,1,BLACK);
    dash_num(x+30,12,-(date+1),2,1,BLACK);
    dash_label(359,12,"周",BLACK);
    dash_label(375,12,wday_str[wday],BLACK);
    box(10,37,380,1,BLACK);
}

static void dash_lunar(void){
    int m=l_month&127,h=l_date/10,l=l_date%10;
    if(l==9 && h)h+=2;
    if(l_month&128)dash_label(120,46,"闰",BLACK);
    dash_label(136,46,lday_str_lo[m?m:12],BLACK);
    dash_label(152,46,"月",BLACK);
    dash_label(168,46,lday_str_hi[h],BLACK);
    dash_label(184,46,lday_str_lo[l],BLACK);
}

static void dash_month(int sunday, unsigned marks){
    int x=dash_num(10,46,year,4,1,BLACK);
    x=dash_label(x+1,46,"年",BLACK);
    x=dash_num(x+1,46,month+1,1,1,BLACK);
    dash_label(x+1,46,"月",BLACK);
    dash_lunar();
    for(int k=0;k<7;k++){
        int wd=(k+1-sunday)%7;
        dash_label(13+28*k,72,wday_str[wd],wd==0 || wd==6?RED:BLACK);
    }
    int first=(wday+13+sunday-date%7)%7;
    int days=get_month_day(month), rows=(first+days+6)/7;
    for(int i=0;i<days;i++){
        int at=first+i;
        int cx=21+28*(at%7), cy=91+(2*(at/7)+1)*69/rows;
        int today=i==date;
        if(today)box(cx-12,cy-11,24,22,RED);
        int colour=today?WHITE:BLACK;
        dash_num(cx-(i<9?5:10),cy-9,i+1,1,1,colour);
        if(marks&(1u<<i))box(cx-3,cy+7,6,3,today?WHITE:RED);
    }
}

// An agenda entry has a calendar date in bytes 20..25 and a private 256x16
// text mask at 32 or 544. Both empty and already elapsed entries are omitted.
static unsigned dash_agenda(const u8 *data){
    unsigned marks=0;
    int lines=0;
    for(int i=0;i<2;i++){
        const u8 *e=data+20+i*3;
        int yr=2000+e[0],mo=e[1],day=e[2];
        if(yr>2051 || mo<1 || mo>12 || day<1)continue;
        int limit=mo==2?28+(yr%4==0):get_month_day(mo-1);
        if(day>limit)continue;
        int rel=(yr-year)*12+mo-month-1;
        if(rel<0 || (rel==0 && day<=date))continue;
        if(!rel)marks|=1u<<(day-1);
        int y=244+lines*26;
        int ink=!rel && day==date+1?RED:BLACK;
        dash_num(70,y,mo,2,1,ink);
        dash_num(90,y,-day,2,1,ink);
        dash_blit(data+32+i*512,134,y,256,16,BLACK);
        lines++;
    }
    dash_label(13,244,"近期",RED);
    dash_label(13,270,"日程",RED);
    box(56,244,1,42,BLACK);
    if(!lines)dash_label(70,257,"暂无日程",BLACK);
    return marks;
}

static int dash_temp(u8 value){
    int n=(int8_t)value;
    return n>=-99 && n<=99;
}

static void dash_percent_at(int x, int y, const char *label, int value){
    x=dash_label(x,y,label,BLACK)+3;
    if(value<=100){
        x=dash_num(x,y+1,value,1,0,BLACK);
        dash_blit(dash_percent,x,y+1,16,14,BLACK);
    }else box(x+3,y+7,13,2,BLACK);
}

static void dash_forecast(const u8 *w, int i){
    int cx=245+59*i;
    dash_label(cx-18,187,wday_str[(wday+i+1)%7],BLACK);
    if(w[0]>=7 || !dash_temp(w[1]) || !dash_temp(w[2])){
        box(cx+6,194,12,2,BLACK);
        return;
    }
    dash_blit(dash_icons+32*w[0],cx+2,187,16,16,BLACK);
    int hi=(int8_t)w[1],lo=(int8_t)w[2];
    int x=cx-4*(dash_count(hi)+dash_count(lo)+1);
    x=dash_num(x,208,hi,1,0,BLACK);
    dash_blit(dash_small+14*11,x,208,8,14,BLACK);
    dash_num(x+8,208,lo,1,0,BLACK);
}

static void dash_weather(const u8 *data, unsigned elapsed){
    static const char *const names[]={"晴","多云","阴","雨","雪","雾","雷雨"};
    unsigned type=data[1];
    if(elapsed || !(data[0]&2) || type>=7 || !dash_temp(data[2]) ||
       !dash_temp(data[3]) || !dash_temp(data[4]) || !dash_temp(data[5])){
        // There is no network on the display. Show the date instead of a
        // fictitious temperature or a forecast from the previous day.
        dash_label(289,61,"今日",RED);
        dash_num(305-16*dash_count(date+1),98,date+1,1,2,BLACK);
        dash_label(289,162,"周",BLACK);
        dash_label(305,162,wday_str[wday],BLACK);
        dash_label(241,203,elapsed && (data[0]&2)?"请用微信更新天气":"小程序可同步天气",BLACK);
        return;
    }
    dash_label(220,46,"今日天气",RED);
    dash_label(type==1 || type==6?358:374,46,names[type],BLACK);
    int x=dash_num(219,67,(int8_t)data[2],1,2,BLACK);
    dash_blit(dash_degree,x+1,69,12,12,BLACK);
    dash_blit(dash_conditions+200*type,345,68,40,40,BLACK);
    dash_label(220,117,"高",BLACK);
    dash_num(238,118,(int8_t)data[3],1,0,BLACK);
    dash_label(273,117,"低",BLACK);
    dash_num(291,118,(int8_t)data[4],1,0,BLACK);
    dash_label(330,117,"体感",BLACK);
    dash_num(364,118,(int8_t)data[5],1,0,BLACK);
    dash_percent_at(220,139,"湿度",data[6]);
    dash_percent_at(311,139,"降水",data[7]);
    dash_label(220,165,"未来三天",RED);
    box(295,173,95,1,BLACK);
    for(int i=0;i<3;i++)dash_forecast(data+8+3*i,i);
}

static int render_dashboard(const u8 *data, unsigned elapsed){
    res[13]=year*10000+(month+1)*100+date+1;
    res[14]=((l_year+2020)<<16)|((l_month+1)<<8)|(l_date+1);
    res[15]=0;
    memset(fb_bw,255,sizeof fb_bw);
    memset(fb_rr,0,sizeof fb_rr);
    dash_heading();
    box(209,46,1,179,BLACK);
    box(10,234,380,1,BLACK);
    dash_month(data[0]&1,dash_agenda(data));
    dash_weather(data,elapsed);
    return !res[15];
}
