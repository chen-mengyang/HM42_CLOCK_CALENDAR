
#include "epd.h"


/******************************************************************************/

// 硬件参数
int scr_w;
int scr_h;
int scr_mode;
int line_bytes;
int scr_padding;
int update_mode;
int lut_size;

int detect_w = 104;
int detect_h = 212;
int detect_mode = EPD_BW;


// 窗口参数
int win_w;
int win_h;


/******************************************************************************/


u8 lut_fast_70[80] = {
//  RP0   RP1   RP2   RP3   RP4   RP5   RP6
    0x80, 0x60, 0x40, 0x00, 0x00, 0x00, 0x00,  // LUT0
    0x10, 0x60, 0x20, 0x00, 0x00, 0x00, 0x00,  // LUT1
    0x80, 0x60, 0x40, 0x00, 0x00, 0x00, 0x00,  // LUT0
    0x10, 0x60, 0x20, 0x00, 0x00, 0x00, 0x00,  // LUT1

    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  // LUT4

    0x03, 0x03, 0x00, 0x00, 0x02,  // Group0
    0x09, 0x09, 0x00, 0x00, 0x02,  // Group1
    0x03, 0x03, 0x00, 0x00, 0x02,  // Group2
    0x00, 0x00, 0x00, 0x00, 0x00,  // Group3
    0x00, 0x00, 0x00, 0x00, 0x00,  // Group4
    0x00, 0x00, 0x00, 0x00, 0x00,  // Group5
    0x00, 0x00, 0x00, 0x00, 0x00,  // Group6

//	VGH   VSH1  VSH2  VSL   FR1   FR2
    0x15, 0x41, 0xa8, 0x32, 0x30, 0x0a,
};


u8 lut_fast_100[112] = {
//  RP0   RP1   RP2   RP3   RP4   RP5   RP6   RP7   RP8   RP9
    0x80, 0x60, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  // LUT0
    0x10, 0x60, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  // LUT1
    0x80, 0x60, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  // LUT0
    0x10, 0x60, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  // LUT1

    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  // LUT4

    0x03, 0x03, 0x00, 0x00, 0x02,  // Group0
    0x06, 0x06, 0x00, 0x00, 0x02,  // Group1
    0x03, 0x03, 0x00, 0x00, 0x02,  // Group2
    0x00, 0x00, 0x00, 0x00, 0x00,  // Group3
    0x00, 0x00, 0x00, 0x00, 0x00,  // Group4
    0x00, 0x00, 0x00, 0x00, 0x00,  // Group5
    0x00, 0x00, 0x00, 0x00, 0x00,  // Group6
    0x00, 0x00, 0x00, 0x00, 0x00,  // Group7
    0x00, 0x00, 0x00, 0x00, 0x00,  // Group8
    0x00, 0x00, 0x00, 0x00, 0x00,  // Group9

//	VGH   VSH1  VSH2  VSL   VCOM  FR1   FR2
    0x15, 0x41, 0xa8, 0x32, 0x50, 0x0f, 0x0c,
};


u8 *lut_fast = lut_fast_70;


/******************************************************************************/


// x必须是8的倍数，且x2>x1, Y2>y1
void epd_window(int x1, int y1, int x2, int y2)
{
	int tmp;

	fb_w = (x2 - x1) + 1;
	fb_h = (y2 - y1) + 1;
	x1 = x1 / 8;
	x2 = x2 / 8;
	win_w = (x2 - x1 + 1) * 8;
	win_h = y2 - y1 + 1;

	int rmode = scr_mode & 3;
	if(rmode == 1 || rmode == 3){
		tmp = fb_w;
		fb_w = fb_h;
		fb_h = tmp;
	}

	if(scr_mode & MIRROR_H){
		tmp = x1;
		x1 = x2;
		x2 = tmp;
	}
	if(scr_mode & MIRROR_V){
		tmp = y1;
		y1 = y2;
		y2 = tmp;
	}


	int xinc = (x2 > x1) ? 1 : 0;
	int yinc = (y2 > y1) ? 1 : 0;

	epd_cmd2(0x0f, y1, y1 >> 8);
	epd_cmd3(0x01, y2, y2 >> 8, 0x00);  // Gate Driver output control

	epd_cmd(0x11);  // data entry mode
	epd_data((yinc << 1) | xinc);

	epd_cmd(0x44);  // set Ram-X address start/end position
	epd_data(x1);
	epd_data(x2);

	epd_cmd(0x45);  // set Ram-Y address start/end position
	epd_data(y1 & 0xff);
	epd_data(y1 >> 8);
	epd_data(y2 & 0xff);
	epd_data(y2 >> 8);

	epd_cmd(0x4e);  // set RAM-x address
	epd_data(x1);
	epd_cmd(0x4f);  // set RAM-y address
	epd_data(y1 & 0xff);
	epd_data(y1 >> 8);

}


void epd_pos(int x, int y)
{
	epd_cmd(0x4e);
	epd_data(x);
	epd_cmd(0x4f);
	epd_data(y & 0xff);
	epd_data(y >> 8);
}


int epd_temp(void)
{
	int temp;
	u8 buf[2];

	epd_cmd_read(0x1b, buf, 2);
	temp = (buf[0] << 8) | buf[1];
	temp += 0x0080;
	temp >>= 8;
	return temp;
}


void epd_load_lut(u8 *lut)
{
	epd_cmd(0x32);
	epd_data_array(lut, lut_size);

	epd_cmd1(0x03, lut[lut_size + 0]);
	epd_cmd3(0x04, lut[lut_size + 1], lut[lut_size + 2], lut[lut_size + 3]);

	if(lut_size == 70){
		epd_cmd1(0x3a, lut[lut_size + 4]); // FR1
		epd_cmd1(0x3b, lut[lut_size + 5]); // FR2
	}else{
		epd_cmd1(0x2c, lut[lut_size + 4]); // VCOM
		epd_cmd1(0x3a, lut[lut_size + 5]); // FR1
		epd_cmd1(0x3b, lut[lut_size + 6]); // FR2
	}
}


int epd_lut_size(void)
{
	u8 lut[256];
	int i;

	memset(lut, 0xa5, 256);
	epd_cmd(0x32);
	epd_data_array(lut, 256);

	memset(lut, 0x00, 256);
	epd_cmd_read(0x33, lut, 256);

	for(i = 0; i < 256; i++){
		if(lut[i] != 0xa5)
			break;
	}
	lut_size = i;
	dbg_print("LUT size: %d\n", lut_size);

	if(lut_size == 100){
		lut_fast = lut_fast_100;
	}

	return lut_size;
}


void epd_init(void)
{
	epd_power(1);
	epd_reset(1);

	epd_cmd1(0x74, 0x54);
	epd_cmd1(0x7e, 0x3b);

	epd_cmd2(0x2b, 0x04, 0x63);
	epd_cmd4(0x0c, 0x8b, 0x9c, 0x96, 0x0f);

	epd_cmd3(0x01, scr_h - 1, (scr_h - 1) >> 8, 0x00);  // Gate Driver output control
	epd_cmd1(0x11, 0x03);  // data entry mode
	epd_cmd1(0x3c, 0x05);  // border wavefrom

	epd_window(0, 0, scr_w - 1, scr_h - 1);

	epd_cmd1(0x18, 0x80);  // Read Built-in temperature sensor
}


void epd_update_mode(int mode)
{
	update_mode = mode;
}


void epd_update(void)
{
	int seq;

	if(update_mode == UPDATE_FULL){
		seq = 0xf7;
	}else{
		epd_load_lut(lut_fast);
		seq = 0xe7;
	}

	epd_cmd1(0x22, seq);
	epd_cmd(0x20);
}


void epd_sleep(void)
{
	epd_cmd1(0x10, 01);
}


/******************************************************************************/

void epd_screen_update(void)
{
	int i;

	epd_cmd(0x24);  // write RAM for black(0)/white(1)
	for(i = 0; i < win_h * line_bytes; i++){
		epd_data(fb_bw[i]);
	}

	if(scr_mode & EPD_BWR){
		epd_cmd(0x26);
		for(i = 0; i < win_h * line_bytes; i++){
			epd_data(fb_rr[i]);
		}
	}
}


void epd_screen_clean(int mode)
{
	int x, y;

	epd_cmd(0x24);  // write RAM for black(0)/white(1)
	for(y = 0; y < win_h; y++){
		for(x = 0; x < win_w; x += 8){
			int d;
			if(mode == 2){
				if(y < (win_h / 2)){
					d = (x < win_w / 2) ? 0x77 : 0x00;
				}else{
					d = (x < win_w / 2) ? 0x00 : 0xff;
				}
			}else if(mode == 1){
				d = 0xff;
			}else{
				d = 0x00;
			}
			epd_data(d);
		}
	}

	if(scr_mode & EPD_BWR){
		epd_cmd(0x26);  // write RAM for red(1)/other(0)
		for(y = 0; y < win_h; y++){
			for(x = 0; x < win_w; x += 8){
				int d = 0x00;
				if(mode == 2){
					if(y < (win_h / 2)){
						d = 0x00;
					}else{
						d = (x < win_w / 2) ? 0xff : 0x00;
					}
				}
				epd_data(d);
			}
		}
	}
}


/******************************************************************************/


int epd_detect(void)
{
	int retv = 0;

	epd_hw_open();
	epd_reset(1);
	epd_cmd(0x12); // SWRESET
	if(epd_busy()){
		epd_wait();
		epd_lut_size();
		retv = 1;
	}
	epd_hw_close();
	return retv;
}


/******************************************************************************/
