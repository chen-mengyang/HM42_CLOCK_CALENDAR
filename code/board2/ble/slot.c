#define HM_SLOT
#include "../core.h"


#define BASE 0x1f000u
#define LEN 0xc000u
#include "slot.h"
extern const u8 slot[];
static u8 page[256];
static u32 update(u32 crc,const u8 *src,unsigned len){
    while(len--){
        crc^=*src++;
        for(int n=0;n<8;n++)crc=(crc>>1)^(0xedb88320u&-(crc&1));
    }
    return crc;
}
static u32 checksum(u32 addr,unsigned len){
    u32 crc=~0u;
    while(len){
        unsigned n=len>256?256:len;
        sf_read(addr,n,page);
        crc=update(crc,page,n);
        addr+=n;len-=n;
    }
    return ~crc;
}
static int status(void){
    gpio_set(3,0);fspi_trans(5);int n=fspi_trans(0);gpio_set(3,1);return n;
}
static void finish(u32 code) __attribute__((noreturn));
static void finish(u32 code){
    gpio_set(3,1);res[0]=code;
    for(;;){}
}
static void op(int cmd,u32 off,const u8 *data,unsigned count){
    if(off>=LEN||count>256||(off&255)+count>256)finish(0xbad00001);
    if(cmd==0x20&&(off&4095))finish(0xbad00002);
    if(status()&1)finish(0xbad00003);
    gpio_set(3,0);fspi_trans(6);gpio_set(3,1);
    if((status()&3)!=2)finish(0xbad00004);
    u32 addr=BASE+off;
    gpio_set(3,0);fspi_trans(cmd);
    fspi_trans(addr>>16);fspi_trans(addr>>8);fspi_trans(addr);
    for(unsigned j=0;j<count;j++)fspi_trans(data[j]);
    gpio_set(3,1);
    for(int n=0;n<1600;n++){
        if(!(status()&1))return;
        ms(1);
    }
    finish(0xbad00005);
}
static int verify(u32 from){
    for(u32 pos=0;pos<LEN;pos+=256){
        sf_read(BASE+pos,256,page);
        for(u32 j=0;j<256;j++)if(pos+j>=from&&page[j]!=slot[pos+j]){res[14]=pos+j;return 0;}
    }
    return 1;
}
int main(void){
    init();gpio_config(0x23,0x300,0);
    for(int n=0;n<32;n++)res[n]=0;
    res[0]=0x4348454b;
    res[1]=flash();res[2]=status();
    if(res[1]!=0xa14013||(res[2]&0x3f))finish(0xbad00010);
    res[3]=~update(~0u,slot,LEN);
    if(res[3]!=SLOT_CRC)finish(0xbad00011);
    res[4]=checksum(0,8192);
    res[5]=checksum(0x38000,16);
    res[6]=checksum(0x4000,64);
    res[7]=checksum(0x4040,45348);
    res[8]=checksum(BASE,LEN);
    if(res[4]!=0x19ec87f8||res[5]!=0xf20f02e7||res[6]!=0x07661a74||res[7]!=0x4ab90bac)finish(0xbad00012);
    if(res[8]==SLOT_CRC&&verify(0))finish(0x53414d45);
    if(res[8]!=OLD_CRC)finish(0xbad00013);
    res[0]=0x52454144;
    // Never authorize an erase just by loading or restarting this program.
    while(res[15]!=0x534c4f54||res[16]!=SLOT_CRC){}
    res[15]=0;res[16]=0;
    if(~update(~0u,slot,LEN)!=SLOT_CRC||checksum(BASE,LEN)!=OLD_CRC)finish(0xbad00014);
    res[0]=0x45524153;
    for(u32 i=0;i<LEN;i+=4096){res[9]=i;op(0x20,i,0,0);}
    res[0]=0x57524954;
    // Leave the entire header erased until all firmware bytes verify.
    for(u32 i=0;i<LEN;i+=256){
        unsigned start=i?0:64;
        int skip=1;
        for(unsigned j=start;j<256;j++)if(slot[i+j]!=255)skip=0;
        if(!skip)op(2,i+start,slot+i+start,256-start);
        res[10]=i+256;
    }
    if(!verify(64))finish(0xbad00015);
    op(2,0,slot,2);
    op(2,3,slot+3,61);
    sf_read(BASE,64,page);
    for(int i=0;i<64;i++)if(page[i]!=(i==2?255:slot[i]))finish(0xbad00016);
    op(2,2,slot+2,1); // last commit byte
    res[11]=checksum(BASE,LEN);
    res[12]=checksum(0x4040,45348);
    if(res[11]!=SLOT_CRC||res[12]!=0x4ab90bac||!verify(0))finish(0xbad00017);
    finish(0x444f4e45);
}
