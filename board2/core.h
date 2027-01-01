#include "epd.h"
#define H(a) (*(volatile u16 *)(a))
#define W(a) (*(volatile u32 *)(a))
#ifdef HM_SLOT
#define res ((volatile u32 *)0x07fcf000u)
#elif defined(HM_CALENDAR)
#define res ((volatile u32 *)0x07fc8000u)
#else
#define res ((volatile u32 *)0x07fc4000u)
#define buf ((u8 *)0x07fc5000u)
#endif
void *memset(void *dst,int c,unsigned n){u8 *p=dst;while(n--)*p++=c;return dst;}
void *memcpy(void *dst,const void *src,unsigned n){u8 *p=dst;const u8 *q=src;while(n--)*p++=*q++;return dst;}
void dbg_print(const char *fmt,...){(void)fmt;}
void select_layout(int x,int y){(void)x;(void)y;}
static void init(void){
    __asm volatile("cpsid i":::"memory");
    H(0x50003300)=8;
    H(0x50000010)=(H(0x50000010)|4)&~2;
    H(0x50000008)=(H(0x50000008)|64)&~128;
    while(!(H(0x50000014)&8)){}
    gpio_config(3,0x300,1);
    H(0x50000012)|=0xa0;
    for(int i=0;i<64;i++)res[i]=0;
    W(0xe000e014)=0xffffff;
    W(0xe000e018)=0;
    W(0xe000e010)=5;
}
static inline void ms(unsigned n){
    while(n--){
        u32 t=W(0xe000e018);
        while(((t-W(0xe000e018))&0xffffff)<16000){}
    }
}
extern int fspi_trans(int byte);
static inline u32 flash(void){
    fspi_config(0x00030605);
    fspi_init();ms(2);
    gpio_set(3,0);fspi_trans(0x9f);
    u32 id=0;for(int i=0;i<3;i++)id=(id<<8)|fspi_trans(0);
    gpio_set(3,1);return id;
}
