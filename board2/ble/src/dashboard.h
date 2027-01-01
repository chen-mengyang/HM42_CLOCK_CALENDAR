#pragma once
// Included after calendar/layout.h. Coordinates and 1-bit label masks are for
// the native 400x300 panel.
#include "dashboard_art.h"
#include "calendar_days.h"

static void dash_blit(const u8 *bits, int x, int y, int w, int h, int ink){
    for(int j=0;j<h;j++,bits+=(w+7)/8)
        for(int i=0;i<w;i++)
            if(bits[i/8] & (128>>(i&7)))
                pixel(x+i,y+j,ink);
}

static int dash_word(int x,int y,const char *text,int ink,int size){
    const u16 *codes=size==12?dash_detail_codes:dash_labels_codes;
    const u8 *font=size==12?dash_detail:dash_labels;
    unsigned n=(size==12?sizeof dash_detail_codes:sizeof dash_labels_codes)/sizeof *codes;
    const u8 *s=(const u8 *)text;
    while(*s){
        int code=next_code(&s);
        unsigned i=0;
        while(i<n && codes[i]!=code)i++;
        if(i==n){res[15]++;break;}
        dash_blit(font+2*size*i,x,y,size,size,ink);
        x+=size;
    }
    return x;
}

static void dash_label(int x,int y,const char *s,int ink){
    dash_word(x,y,s,ink,16);
}

static void dash_num(int x,int y,int n,int digits,int ink){
    char t[8];
    char *p=t;
    if(n<0){*p++='-';n=-n;}
    num(p,n,digits);
    for(p=t;*p;p++,x+=10)
        dash_blit(dash_numbers+32*(*p=='-'?10:*p-'0'),x,y,10,16,ink);
}

// Lunar month and day are zero-based. The high bit marks a leap month.
static char *dash_lunar_month(char *p){
    int m=l_month&127;
    if(l_month&128)p=cat(p,"闰");
    return cat(cat(p,lday_str_lo[m?m:12]),"月");
}
static void dash_lunar_day(char *p){
    int h=l_date/10,l=l_date%10;
    if(l==9 && h)h+=2;
    cat(cat(p,lday_str_hi[h]),lday_str_lo[l]);
}

static const char *dash_festival(int d){
    if(l_month==11 && l_date+1==get_lunar_mdays(11,NULL))return "除夕";
    if(l_month==0 && l_date==0)return "春节";
    if(l_month==0 && l_date==14)return "元宵节";
    if(l_month==4 && l_date==4)return "端午节";
    if(l_month==6 && l_date==6)return "七夕";
    if(l_month==7 && l_date==14)return "中秋节";
    if(l_month==8 && l_date==8)return "重阳节";
    if(month==0 && d==1)return "元旦";
    if(month==4 && d==1)return "劳动节";
    if(month==9 && d==1)return "国庆节";
    return solar_term(year,month+1,d);
}

// The Thursday of an ISO week belongs to its week-numbering year.
static int dash_week(void){
    int thursday=date+3-(wday+6)%7;
    for(int i=0;i<month;i++)thursday+=get_month_day(i);
    if(thursday<0)thursday+=365+((year-1)%4==0);
    else if(thursday>=365+(year%4==0))return 1;
    return thursday/7+1;
}

static void dash_brackets(int x,int y,int w){
    box(x,y,1,16,RED);box(x+w-1,y,1,16,RED);
    for(int j=0;j<=15;j+=15){
        box(x,y+j,4,1,RED);box(x+w-4,y+j,4,1,RED);
    }
}

static void dash_battery(unsigned mv){
    unsigned cv=mv && mv<=3600?(mv+5)/10:0;
    // Put the voltage inside the battery outline. It does not indicate charge.
    box(331,2,62,21,BLACK);box(332,3,60,19,WHITE);
    box(393,9,3,7,BLACK);
    if(mv==3600){
        for(int i=0;i<9;i++){
            box(335+i,5+i/2,1,2,RED);
            box(335+i,13-i/2,1,2,RED);
        }
        box(335,17,9,2,RED);
    }
    if(cv){
        dash_num(346,4,cv/100,1,BLACK);
        dash_num(360,4,cv%100,2,BLACK);
    }else{
        dash_blit(dash_numbers+320,336,4,10,16,BLACK);
        dash_blit(dash_numbers+320,346,4,10,16,BLACK);
        dash_blit(dash_numbers+320,360,4,10,16,BLACK);
        dash_blit(dash_numbers+320,370,4,10,16,BLACK);
    }
    box(357,16,2,2,BLACK);
    dash_blit(dash_numbers+352,380,4,10,16,BLACK);
}

static void dash_heading(unsigned mv){
    static const char stems[10][4]={"庚","辛","壬","癸","甲","乙","丙","丁","戊","己"};
    static const char branches[12][4]={"子","丑","寅","卯","辰","巳","午","未","申","酉","戌","亥"};
    static const char animals[12][4]={"鼠","牛","虎","兔","龙","蛇","马","羊","猴","鸡","狗","猪"};
    dash_num(4,4,year,4,RED);
    dash_label(44,4,"年",BLACK);
    dash_num(60,4,month+1,1,RED);
    dash_label(month<9?70:80,4,"月",BLACK);
    dash_label(104,4,stems[l_year%10],BLACK);
    dash_label(120,4,branches[l_year%12],BLACK);
    dash_label(136,4,"年",BLACK);
    dash_brackets(154,4,24);
    dash_label(158,4,animals[l_year%12],RED);
    dash_label(186,4,"第",BLACK);
    dash_num(202,4,dash_week(),2,RED);
    dash_label(222,4,"周",BLACK);
    int x=324-7*(sizeof(HM42_DEVICE_NAME)-1);
    for(const char *s=HM42_DEVICE_NAME;*s;s++,x+=7){
        unsigned i=0;
        while(dash_device_chars[i] && dash_device_chars[i]!=*s)i++;
        if(!dash_device_chars[i]){res[15]++;break;}
        dash_blit(dash_device+12*i,x,6,7,12,BLACK);
    }
    dash_battery(mv);
}

// Both wire formats are date-sorted. Keep marking the entire month after
// finding the first unexpired entry for the single-line footer.
static int dash_agenda(const u8 *data,unsigned *marks){
    int extended=data[0]&0x80, width=extended?224:256;
    const u8 *dates=data+(extended?1:20);
    int next=-1;
    for(int i=0;i<(extended?8:2);i++){
        const u8 *e=dates+i*3;
        int yr=2000+e[0],mo=e[1],day=e[2];
        if(yr>2051 || mo<1 || mo>12 || day<1)continue;
        int limit=mo==2?28+(yr%4==0):get_month_day(mo-1);
        if(day>limit)continue;
        int rel=(yr-year)*12+mo-month-1;
        if(rel<0 || (rel==0 && day<=date))continue;
        if(!rel)*marks|=1u<<(day-1);
        if(next<0)next=i;
    }
    if(next<0)return 298;
    const u8 *e=dates+next*3;
    int ink=2000+e[0]==year && e[1]==month+1 && e[2]==date+1?RED:BLACK;
    box(5,273,390,1,BLACK);
    dash_label(5,278,"近期日程",RED);
    box(73,278,1,16,BLACK);
    dash_num(80,278,e[1],2,ink);
    dash_num(100,278,-e[2],2,ink);
    dash_blit(data+32+next*width*2,138,278,width,16,BLACK);
    return 271;
}

static void dash_circle(int cx,int cy,int r,int ink){
    for(int y=-r;y<=r;y++)
        for(int x=-r;x<=r;x++)
            if(x*x+y*y<=r*r)pixel(cx+x,cy+y,ink);
}

static void dash_cell(int d,int wd,int cx,int cy,int height,int marked){
    int colour=wd==0 || wd==6?RED:BLACK;
    char lunar[10];
    const char *label=dash_festival(d);
    int caption=label?RED:colour;
    if(!label){
        if(!l_date)dash_lunar_month(lunar);
        else dash_lunar_day(lunar);
        label=lunar;
    }
    int wide=label[6]!=0;
    int today=d==date+1;
    // Even six weeks plus the agenda leave 37 pixels per row.
    int dense=height<44, w=dense?14:16, h=dense?21:26;
    int numeral_y=cy-7, label_y=cy+(dense?5:7);
    if(today){
        // Keep the wide corners of two digits and three-character holidays
        // on a solid red background, even in a six-week month.
        int r=wide?6:dense?7:10, half=dense?17:20;
        for(int dx=-1;dx<=1;dx+=2)
            for(int dy=-1;dy<=1;dy+=2)
                dash_circle(cx+dx*(21-r),cy+dy*(half-r),r,RED);
        box(cx-21,cy-half+r,43,2*(half-r)+1,RED);
        box(cx-21+r,cy-half,43-2*r,2*half+1,RED);
        caption=colour=WHITE;
    }
    const u8 *font=dense?dash_dense:dash_grid;
    int stride=2*h;
    if(d>=10)dash_blit(font+stride*(d/10),cx-w,numeral_y-h/2,w,h,colour);
    dash_blit(font+stride*(d%10),cx-(d<10?w/2:0),numeral_y-h/2,w,h,colour);
    dash_word(cx-(wide?18:12),label_y,label,caption,12);
    int shift=day_off(year,month+1,d);
    if(shift){
        if(today)dash_circle(cx+23,numeral_y,7,WHITE);
        dash_word(cx+16,numeral_y-6,shift>0?"休":"班",shift>0?RED:BLACK,12);
    }
    if(marked){
        if(today)dash_circle(cx-22,numeral_y,4,WHITE);
        dash_circle(cx-22,numeral_y,2,RED);
    }
}

static void dash_month(int sunday,int bottom,unsigned marks){
    for(int k=0;k<7;k++){
        int wd=(k+1-sunday)%7;
        box(4+56*k,25,56,19,wd==0 || wd==6?RED:BLACK);
        dash_label(24+56*k,27,wday_str[wd],WHITE);
    }
    int first=(wday+13+sunday-date%7)%7;
    int days=get_month_day(month),rows=(first+days+6)/7;
    // Walk a temporary copy of the lunar date, starting at Gregorian day 1.
    // A month can straddle the end of a lunar year or a leap month.
    int ly=l_year,lm=l_month,ld=l_date;
    l_date-=date;
    while(l_date<0){
        if(l_month&128)l_month&=127;
        else{
            if(!l_month){l_year--;l_month=12;}
            int leap=(lunar_year_info[l_year]&15)==l_month;
            l_month=l_month-1+(leap?128:0);
        }
        l_date+=get_lunar_mdays(l_month,NULL);
    }
    for(int i=0;i<days;i++){
        int at=first+i,col=at%7;
        int cy=46+(2*(at/7)+1)*(bottom-46)/(2*rows);
        dash_cell(i+1,(col+1-sunday)%7,32+56*col,cy,(bottom-46)/rows,marks&(1u<<i));
        if(i+1<days)ldate_inc();
    }
    l_year=ly;l_month=lm;l_date=ld;
}

static int render_dashboard(const u8 *data,unsigned millivolts){
    res[13]=year*10000+(month+1)*100+date+1;
    res[14]=((l_year+2020)<<16)|((l_month+1)<<8)|(l_date+1);
    res[15]=0;
    memset(fb_bw,255,sizeof fb_bw);
    memset(fb_rr,0,sizeof fb_rr);
    dash_heading(millivolts);
    unsigned marks=0;
    int bottom=dash_agenda(data,&marks);
    dash_month(data[0]&1,bottom,marks);
    return !res[15];
}
