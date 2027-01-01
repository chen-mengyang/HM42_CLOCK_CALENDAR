#ifndef EPD_H
#define EPD_H

typedef unsigned char  u8;
typedef unsigned short u16;
typedef unsigned int   u32;

void *memset(void *d, int c, unsigned n);
void *memcpy(void *d, const void *s, unsigned n);

void dbg_print(const char *fmt, ...);

void delay_ms(int ms);

void gpio_config(int index, int mode, int value);
void gpio_set(int index, int value);
int  gpio_get(int index);

// spi flash (bit-bang, pins via fspi_config)
int fspi_config(u32 gpio_word);
int fspi_init(void);
int fspi_exit(void);
int sf_readid(void);
int sf_read(int addr, int len, u8 *buf);

// epd_hw
void epd_hw_init(u32 config0, u32 config1, int w, int h, int mode);
void epd_hw_open(void);
void epd_hw_close(void);
void epd_reset(int val);
void epd_wait(void);
int  epd_busy(void);
void epd_power(int on);

void epd_cmd(int cmd);
void epd_cmd1(int cmd, int d0);
void epd_cmd2(int cmd, int d0, int d1);
void epd_cmd3(int cmd, int d0, int d1, int d2);
void epd_cmd4(int cmd, int d0, int d1, int d2, int d3);
void epd_data(int data);
void epd_data_array(u8 *data, int len);
void epd_read(u8 *data, int len);
void epd_cmd_read(int cmd, u8 *data, int len);

// epd core
void epd_init(void);
void epd_update_mode(int mode);
void epd_update(void);
void epd_sleep(void);
void epd_window(int x1, int y1, int x2, int y2);
void epd_screen_update(void);
void epd_screen_clean(int mode);
int  epd_detect(void);
int  epd_temp(void);
int  epd_lut_size(void);

void select_layout(int xres, int yres);

#define EPD_BW    0x00
#define EPD_BWR   0x20

#define MIRROR_H  0x40
#define MIRROR_V  0x80
#define ROTATE_0  0x00
#define ROTATE_1  0x01
#define ROTATE_2  0x02
#define ROTATE_3  0x03

#define BLACK     0
#define WHITE     1
#define RED       2

#define UPDATE_FULL  0
#define UPDATE_FAST  1
#define UPDATE_FLY   2

extern int scr_w;
extern int scr_h;
extern int scr_mode;
extern int line_bytes;
extern int scr_padding;
extern int update_mode;
extern int lut_size;

extern int detect_w;
extern int detect_h;
extern int detect_mode;

extern int win_w;
extern int win_h;

extern int fb_w;
extern int fb_h;

extern u8 fb_bw[];
extern u8 fb_rr[];

#endif
