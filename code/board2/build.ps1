param([string]$Target='read')
$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot; try {
$gcc="C:/Program Files (x86)/GNU Arm Embedded Toolchain/10 2021.10/bin/arm-none-eabi"
& "$gcc-gcc.exe" -mcpu=cortex-m0 -mthumb -Os -ffreestanding -fno-builtin -ffunction-sections -fdata-sections -Wall -Wextra -nostdlib -I../fw -T ram.ld ../fw/startup.s "$Target.c" ../fw/epd_hw.c ../fw/spi_flash.c ../fw/epd.c '-Wl,--gc-sections' -o "$Target.elf" -lgcc
if ($LASTEXITCODE) {throw 'compile failed'}
& "$gcc-objcopy.exe" -O binary "$Target.elf" "$Target.bin"
if ($LASTEXITCODE) {throw 'objcopy failed'}
& "$gcc-size.exe" "$Target.elf"
} finally {Pop-Location}
