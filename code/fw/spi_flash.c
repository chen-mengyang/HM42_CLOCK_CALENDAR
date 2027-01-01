
#include "epd.h"


/******************************************************************************/

static int spio_clk;
static int spio_cs;
static int spio_di;
static int spio_do;

/******************************************************************************/


#define FSPI_CS(n)  gpio_set(spio_cs,  (n));
#define FSPI_CK(n)  gpio_set(spio_clk, (n));
#define FSPI_SI(n)  gpio_set(spio_di,  (n));
#define FSPI_SO()   gpio_get(spio_do);

#define FSPI_DELAY     10

void fspi_delay(void)
{
	int i;

	for(i = 0; i < FSPI_DELAY; i++){
		__asm("nop");
	}
}


int fspi_trans(int byte)
{
	int i, data;

	data = 0;
	for(i = 0; i < 8; i++){
		FSPI_SI(byte & 0x80);
		FSPI_CK(0);
		fspi_delay();

		data <<= 1;
		data |= FSPI_SO();

		FSPI_CK(1);
		fspi_delay();
		byte <<= 1;
	}

	return data;
}


int fspi_config(u32 gpio_word)
{
	spio_clk = (gpio_word >> 24) & 0xff;
	spio_cs  = (gpio_word >> 16) & 0xff;
	spio_di  = (gpio_word >>  8) & 0xff;
	spio_do  = (gpio_word >>  0) & 0xff;

	return 0;
}


int fspi_init(void)
{
	gpio_config(spio_clk, 0x0300, 0);
	gpio_config(spio_cs,  0x0300, 1);
	gpio_config(spio_di,  0x0300, 1);
	gpio_config(spio_do,  0x0100, 1);

	FSPI_CS(0);
	fspi_delay();
	fspi_trans(0xab);          /* release deep power-down */
	FSPI_CS(1);

	return 0;
}


int fspi_exit(void)
{
	gpio_config(spio_cs,  0x0300, 1);
	gpio_config(spio_clk, 0x0300, 0);
	gpio_config(spio_do,  0x0300, 0);
	gpio_config(spio_di,  0x0100, 0);
	return 0;
}


/******************************************************************************/


int sf_readid(void)
{
	FSPI_CS(0);
	fspi_delay();

	fspi_trans(0x90);
	fspi_trans(0x00);
	fspi_trans(0x00);
	fspi_trans(0x00);

	int mid = fspi_trans(0);
	int pid = fspi_trans(0);
	FSPI_CS(1);
	fspi_delay();

	return (mid << 8) | pid;
}


int sf_read(int addr, int len, u8 *buf)
{
	int i;

	FSPI_CS(0);
	fspi_delay();

	fspi_trans(0x0b);          /* fast read */
	fspi_trans((addr >> 16) & 0xff);
	fspi_trans((addr >>  8) & 0xff);
	fspi_trans((addr >>  0) & 0xff);

	fspi_trans(0);
	for(i = 0; i < len; i++){
		buf[i] = fspi_trans(0);
	}

	FSPI_CS(1);
	fspi_delay();

	return len;
}


/******************************************************************************/
