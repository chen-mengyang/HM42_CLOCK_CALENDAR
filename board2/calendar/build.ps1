param([switch]$Live)
$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
try {
    # Extract only calendar arithmetic and labels. No app startup, OTA or Flash writers.
    $source=Get-Content ../../refs/HMCLOCK/src/user_custs1_impl.c -Encoding UTF8
    $parts=$source[132..167]+$source[188..190]+$source[273..389]+$source[483..492]+$source[496..562]+$source[585..647]
    $header=($parts -join "`n").Replace('1<<l_year','1u<<l_year').Replace('return d2m[month];','return d2m[mon];')
    if(!$header.Contains('void get_holiday(void)') -or !$header.Contains('void date_inc(void)')){throw 'Unexpected HMCLOCK revision'}
    $header | Set-Content hmtime.inc -Encoding utf8NoBOM
    $gcc="C:/Program Files (x86)/GNU Arm Embedded Toolchain/10 2021.10/bin/arm-none-eabi"
    $name='calendar'
    $entry='../panel.c'
    if($Live){$name='live'; $entry='live.c'}
    & "$gcc-gcc.exe" -mcpu=cortex-m0 -mthumb -Os -ffreestanding -fno-builtin -ffunction-sections -fdata-sections -Wall -Wextra -nostdlib -DHM_CALENDAR -I../../fw -I../../refs/HMCLOCK/src/epd -T calendar.ld ../../fw/startup.s $entry ../../fw/epd_hw.c ../../fw/spi_flash.c ../../fw/epd.c "-Wl,--gc-sections,-Map=$name.map" -o "$name.elf" -lgcc
    if($LASTEXITCODE){throw 'Compile failed'}
    & "$gcc-objcopy.exe" -O binary "$name.elf" "$name.bin"
    if($LASTEXITCODE){throw 'Binary extraction failed'}
    & "$gcc-size.exe" "$name.elf"
} finally {Pop-Location}
