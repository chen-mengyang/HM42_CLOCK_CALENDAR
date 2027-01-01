#pragma once
// Apply an inverse image followed by its target in ONE controller update.
// LUT0 white -> black, LUT1 black -> white. Equal durations avoid a net
// bias from repeatedly driving the digit background. LUT2/3 are undriven.
// Keep the original 4.2-inch OTP supply, VCOM and frame rate.
static u8 erase_write[70]={
    [0]=0x80,[1]=0x40,[7]=0x40,[8]=0x80,
    [35]=15,[39]=1,[40]=15,[44]=1
};
static void off(void){
    epd_hw_close();
    gpio_config(0x11,0x300,0);
}
// Byte-aligned bounding box in RAM. Keep gate scan and OTP timing intact.
struct window { int left, right, top, bottom; };
static const struct window screen={0,49,0,299};
static const struct window clock_area={0,29,0,79};

static void set_window(struct window w){
    epd_cmd2(0x44,w.left,w.right);
    epd_cmd4(0x45,w.top,w.top>>8,w.bottom,w.bottom>>8);
}
static void cursor(int x,int y){
    epd_cmd1(0x4e,x);epd_cmd2(0x4f,y,y>>8);
}
// Fast GPIO transfer, pinout A only. CS and DC held over the burst.
static void burst(int cmd,const u8 *plane,int stride,struct window w){
    cursor(w.left,w.top);epd_cmd(cmd);
    gpio_set(5,1);gpio_set(0x21,0);
    for(int y=w.top;y<=w.bottom;y++){
        const u8 *row=plane+y*stride;
        for(int x=w.left;x<=w.right;x++){
            unsigned v=row[x];
            for(int i=0;i<8;i++){
                H(0x50003004)=1;
                if(v&128)H(0x50003002)=64;else H(0x50003004)=64;
                H(0x50003002)=1;
                v<<=1;
            }
        }
    }
    gpio_set(0x21,1);
}
