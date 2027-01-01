#!/bin/sh
# Build HM42 bare-metal firmware for DA14585 (SRAM execution)
set -e
GCC="/c/Program Files (x86)/GNU Arm Embedded Toolchain/10 2021.10/bin"
cd "$(dirname "$0")"

"$GCC/arm-none-eabi-gcc.exe" -mcpu=cortex-m0 -mthumb -O2 -g \
  -ffreestanding -fno-builtin -ffunction-sections -fdata-sections \
  -Wall -Wextra -nostdlib \
  -T link.ld startup.s main.c epd.c epd_hw.c spi_flash.c \
  -Wl,--gc-sections -Wl,-Map=fw.map -o fw.elf -lgcc

"$GCC/arm-none-eabi-objcopy.exe" -O binary fw.elf fw.bin
"$GCC/arm-none-eabi-size.exe" fw.elf
echo BUILD_OK
