#pragma once
#include <stdint.h>
#include <stdbool.h>

// FF04 streams directly into the two screen planes. Until FF01 commits the
// transfer, the physical panel keeps its last completed image.
enum {
    CARD = 1, PHOTO = 2, AGENDA = 4,
    CARD_SIZE = 1056, AGENDA_SIZE = 32 + 8 * 224 * 16 / 8, PLANE_SIZE = 15000,
    EXTENDED_AGENDA = 0x80
};
_Static_assert(AGENDA_SIZE <= PLANE_SIZE, "Calendar must fit in the staging plane");
static struct {
    unsigned mode, offset, size;
    uint32_t expected, crc;
} rx;

static bool begin_frame(const uint8_t *p, unsigned n){
    rx.mode=0;
    if(n!=12 || p[0]!=255 || p[1]!=255 || p[2]!='H' || p[3]!='4' || p[4]!=1)return false;
    unsigned size=p[6]+256u*p[7];
    if(!((p[5]==CARD && size==CARD_SIZE) ||
         (p[5]==PHOTO && size==PLANE_SIZE*2) ||
         (p[5]==AGENDA && size==AGENDA_SIZE)))return false;
    rx.mode=p[5];rx.size=size;rx.offset=0;rx.crc=0xffffffffu;
    rx.expected=p[8]+((uint32_t)p[9]<<8)+((uint32_t)p[10]<<16)+((uint32_t)p[11]<<24);
    return true;
}

static bool append_frame(const uint8_t *p,unsigned n,uint8_t *bw,uint8_t *red){
    if(!rx.mode || n<3 || n>180 || p[0]+256u*p[1]!=rx.offset || n-2>rx.size-rx.offset){
        rx.mode=0;
        return false;
    }
    for(unsigned i=2;i<n;i++){
        unsigned pos=rx.offset++;
        if(pos<PLANE_SIZE)bw[pos]=p[i];else red[pos-PLANE_SIZE]=p[i];
        rx.crc^=p[i];
        for(unsigned bit=0;bit<8;bit++)
            rx.crc=(rx.crc>>1)^((rx.crc&1)?0xedb88320u:0);
    }
    return true;
}
static bool frame_ready(const uint8_t *stamp){
    // A time-only write returns to the calendar without replacing its contents.
    if(!rx.mode)return !(stamp[9]|stamp[10]|stamp[11]);
    return rx.offset==rx.size && ~rx.crc==rx.expected && stamp[9]==0xc0+rx.mode &&
           stamp[10]+256u*stamp[11]==(rx.expected&0xffff);
}
