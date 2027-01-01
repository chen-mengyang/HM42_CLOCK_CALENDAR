#!/bin/sh
# Load firmware to DA14585 SRAM via OpenOCD, run it, wait, dump the debug log.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OCD="$ROOT/../tools/xpack-openocd-0.12.0-7/bin/openocd.exe"
ENTRY=0x2000009d
STACK=0x20022000

cd "$ROOT"
"$OCD" -s ../tools/xpack-openocd-0.12.0-7/openocd/scripts -f fw/da14585.cfg \
  -c "init; reset halt; load_image fw/fw.elf; reg msp $STACK; reg pc $ENTRY; resume; sleep ${WAIT_MS:-8000}; halt; dump_image log.bin 0x20022400 0x400; resume; shutdown"
echo "--- LOG ---"
tail -c +5 log.bin | head -c 1000 | tr -d '\0'
echo
