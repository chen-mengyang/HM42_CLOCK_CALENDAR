
#include <stdarg.h>
#include "epd.h"
#include "regs.h"


/******************************************************************************/

/* Fixed-address debug log in SRAM tail (0x20022400..0x200227FF).
 * Layout: u32 head at +0, then rolling text from +4.
 * Dump with debugger: savebin log.bin 0x20022400 0x400 */

#define DBG_BASE  0x20022400
#define DBG_SIZE  1020

static volatile u8 *dbgbuf = (volatile u8 *)DBG_BASE;

static void dbg_putc(char c)
{
	unsigned head = *(volatile unsigned *)dbgbuf;
	unsigned idx = head % DBG_SIZE;

	dbgbuf[4 + idx] = (u8)c;
	*(volatile unsigned *)dbgbuf = head + 1;
}


void dbg_print(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);

	while (*fmt){
		if (*fmt != '%'){
			dbg_putc(*fmt++);
			continue;
		}
		fmt++;

		int width = 0;
		while (*fmt >= '0' && *fmt <= '9'){
			width = width * 10 + (*fmt - '0');
			fmt++;
		}

		char c = *fmt++;
		if (c == 's'){
			char *s = va_arg(ap, char *);
			while (*s)
				dbg_putc(*s++);
		}else if (c == 'c'){
			dbg_putc((char)va_arg(ap, int));
		}else if (c == 'd'){
			unsigned v = va_arg(ap, unsigned);
			char t[12];
			int n = 0;
			if ((int)v < 0){
				dbg_putc('-');
				v = (unsigned)(-(int)v);
			}
			do { t[n++] = '0' + v % 10; v /= 10; } while (v);
			while (n < width) t[n++] = '0';
			while (n) dbg_putc(t[--n]);
		}else if (c == 'x'){
			unsigned v = va_arg(ap, unsigned);
			char t[10];
			const char *hex = "0123456789abcdef";
			int n = 0;
			do { t[n++] = hex[v & 15]; v >>= 4; } while (v);
			while (n < width) t[n++] = '0';
			while (n) dbg_putc(t[--n]);
		}else if (c == '%'){
			dbg_putc('%');
		}else{
			dbg_putc('%');
			dbg_putc(c);
		}
	}

	va_end(ap);
}


/******************************************************************************/

/* freestanding runtime helpers */

void *memset(void *d, int c, unsigned n)
{
	u8 *p = (u8 *)d;
	while (n--)
		*p++ = (u8)c;
	return d;
}

void *memcpy(void *d, const void *s, unsigned n)
{
	u8 *a = (u8 *)d;
	const u8 *b = (const u8 *)s;
	while (n--)
		*a++ = *b++;
	return d;
}


/******************************************************************************/

/* GUI framebuffer coords (mirror of epd_gui select_layout) */
int fb_w;
int fb_h;

void select_layout(int xres, int yres)
{
	fb_w = xres;
	fb_h = yres;
}


/******************************************************************************/

int main(void)
{
	/* unlatch pads after (debugger) reset */
	*(volatile unsigned short *)SYS_CTRL_REG &= ~PAD_LATCH_EN;

	dbg_print("HM42 bringup 20270101\n");

	/* Hema tag SPI flash pins: CLK=P0_0 CS=P0_3 DI(MOSI)=P0_6 DO(MISO)=P0_5 */
	fspi_config(0x00030605);
	fspi_init();
	int id = sf_readid();
	dbg_print("flash id %04x\n", id);

	u8 b[16];
	sf_read(0x39000, 16, b);
	dbg_print("39000:");
	for (int i = 0; i < 16; i++)
		dbg_print(" %02x", b[i]);
	dbg_print("\n type=%x flag=%x\n", b[0], b[1]);

	u32 c0 = 0x23200700, c1 = 0x05210006;   /* default: 2.9" BWR wiring */
	if (b[1] == 0x01){
		/* flash bytes: [8]=CS [9]=?? [10]=RST [11]=CLK [12]=SDI [13]=DC [14]=BUSY [15]=PWR */
		c0 = ((u32)b[15] << 24) | ((u32)b[14] << 16) | ((u32)b[10] << 8) | b[9];
		c1 = ((u32)b[13] << 24) | ((u32)b[8]  << 16) | ((u32)b[11] << 8) | b[12];
		dbg_print("pin cfg from flash\n");
	}else{
		dbg_print("no flash pin cfg, default\n");
	}
	dbg_print("cfg0=%x cfg1=%x\n", c0, c1);

	int w = 400, h = 300, mode = EPD_BWR;
	u8 r[16];
	sf_read(0x3a000, 16, r);
	dbg_print("3a000:");
	for (int i = 0; i < 16; i++)
		dbg_print(" %02x", r[i]);
	dbg_print("\n");

	int xres = *(unsigned short *)(r + 10);
	int yres = *(unsigned short *)(r + 12);
	if (xres >= 100 && xres < 1024 && yres >= 100 && yres < 1024){
		w = xres;
		h = yres;
		mode = r[9] ? EPD_BWR : EPD_BW;
	}
	dbg_print("res %dx%d bwr=%x\n", w, h, mode);

	fspi_exit();

	epd_hw_init(c0, c1, w, h, mode | ROTATE_3);
	int det = epd_detect();
	dbg_print("detect=%d lut=%d\n", det, lut_size);

	if (!det){
		dbg_print("EPD NOT FOUND\n");
		while (1)
			delay_ms(1000);
	}

	epd_hw_open();
	epd_init();
	epd_update_mode(UPDATE_FULL);
	epd_screen_clean(2);
	epd_update();
	epd_wait();
	dbg_print("refresh done\n");

	while (1)
		delay_ms(1000);
}
