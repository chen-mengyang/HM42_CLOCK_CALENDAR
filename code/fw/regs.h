/* Minimal register definitions for DA14585 bare-metal bring-up.
 * Extracted from DA145xx SDK 6.0.22.1401 (da14585_586.h). */

#define GPIO_BASE        0x50003000

#define SYS_CTRL_REG     0x50000012
#define PAD_LATCH_EN     0x0020   /* SYS_CTRL_REG bit5: pads latched after reset when set */

/* per port: data_reg = GPIO_BASE + (port << 5)
 *   data +0: input/output data (bit per pin)
 *   data +2: set pins
 *   data +4: reset pins
 *   data +6+2*pin: per-pin 16-bit mode reg:
 *     bits[9:8] = PUPD: 0=input, 1=input pullup, 2=input pulldown, 3=output
 *     bits[7:0] = PID function (0 = GPIO)
 * Note: port3 (P3_x) mode regs live at "port 4" offset (P30_MODE_REG=0x50003086). */
