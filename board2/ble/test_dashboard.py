"""Check the actual Cortex-M0 dashboard in Unicorn without connecting a board.

Run after extracting hmtime.inc with ../calendar/build.ps1. Requires Pillow,
pyelftools, unicorn and the same ARM GCC installation as the BLE project.
"""
from datetime import date
from pathlib import Path
from struct import unpack
import os
import subprocess
from elftools.elf.elffile import ELFFile
from PIL import Image, ImageDraw, ImageFont
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_MCLASS, UC_MODE_THUMB
from unicorn.arm_const import (
    UC_ARM_REG_SP, UC_ARM_REG_PC, UC_ARM_REG_LR, UC_ARM_REG_R0,
    UC_ARM_REG_R1, UC_ARM_REG_R2,
)

os.chdir(Path(__file__).resolve().parent)
gcc = "C:/Program Files (x86)/GNU Arm Embedded Toolchain/10 2021.10/bin/arm-none-eabi-"
out = Path("out")
out.mkdir(exist_ok=True)
elf = out / "dashboard.elf"
binary = out / "dashboard.bin"
source = out / "dashboard.c"
source.write_text("""
#include <string.h>
#include "epd.h"
volatile u32 res[16];
#include "../../calendar/layout.h"
#include "../src/dashboard.h"
int Reset_Handler(const u8 *data, unsigned elapsed, unsigned delta){
    while(delta--){date_inc();ldate_inc();}
    return render_dashboard(data,elapsed);
}
""", encoding="ascii")
subprocess.run([
    gcc+"gcc", "-mcpu=cortex-m0", "-mthumb", "-Os", "-ffunction-sections",
    "-fdata-sections", "-fno-common", "-fshort-enums",
    "-nostdlib", "-I../../fw", "-I../../refs/HMCLOCK/src/epd", "-T",
    "../calendar/calendar.ld", "-Wl,--gc-sections", source, "-lc", "-lgcc",
    "-o", elf,
], check=True)
subprocess.run([gcc+"objcopy", "-O", "binary", elf, binary], check=True)
with elf.open("rb") as fp:
    syms={s.name:s["st_value"] for s in ELFFile(fp).get_section_by_name(".symtab").iter_symbols()}

base=0x07fc0000
stop=base+0x7ff0
settings=base+0xfa00
cpu=Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
cpu.mem_map(base,65536)
cpu.mem_write(base,binary.read_bytes())
current=date(2025,1,1)


def render(day, payload, elapsed=0, name=None):
    global current
    assert day>=current and len(payload)==1056
    cpu.mem_write(settings, bytes(payload))
    cpu.reg_write(UC_ARM_REG_SP,stop)
    cpu.reg_write(UC_ARM_REG_LR,stop|1)
    cpu.reg_write(UC_ARM_REG_R0,settings)
    cpu.reg_write(UC_ARM_REG_R1,elapsed)
    cpu.reg_write(UC_ARM_REG_R2,(day-current).days)
    cpu.emu_start(syms["Reset_Handler"]|1, stop, count=10000000)
    assert cpu.reg_read(UC_ARM_REG_PC)==stop
    serial, lunar, errors=unpack("<III",cpu.mem_read(syms["res"]+13*4,12))
    assert serial==int(day.strftime("%Y%m%d")) and errors==0, (day,serial,errors)
    assert cpu.reg_read(UC_ARM_REG_R0)==1
    current=day
    bw=bytes(cpu.mem_read(syms["fb_bw"],15000))
    red=bytes(cpu.mem_read(syms["fb_rr"],15000))
    assert not (int.from_bytes(red,"big") & ~int.from_bytes(bw,"big"))
    mask=Image.frombytes("1",(400,300),red)
    result=Image.frombytes("1",(400,300),bw).convert("RGB")
    result.paste("#af1525",(0,0,400,300),mask)
    if name:
        result.save(out/("dashboard-"+name+".png"))
    return result


def agenda(text):
    mask=Image.new("1",(256,16))
    font=ImageFont.truetype("C:/Windows/Fonts/msyh.ttc",15)
    ImageDraw.Draw(mask).text((0,-3),text,font=font,fill=1)
    return mask.tobytes()


empty=bytes(1056)
render(date(2025,7,25),empty,name="leap-month")
example=bytearray(1056)
example[:17]=bytes([2,1,1,4,254,252,46,47,2,6,255,3,8,0,0,10,1])
example[20:26]=bytes([27,1,1,27,1,8])
example[32:544]=agenda("新年家庭聚餐")
example[544:]=agenda("图书馆还书")
today=date(2027,1,1)
render(today,empty,name="empty")
sample=render(today,example,name="family")
assert sample.getpixel((131,102))==(175,21,37)
assert sample.crop((70,244,120,260)).getchannel("R").getextrema()[0]==175
sunday=bytearray(example)
sunday[0]|=1
other=render(today,sunday,name="sunday")
assert sample.crop((0,72,209,229)).tobytes()!=other.crop((0,72,209,229)).tobytes()
for i in range(7):
    edge=bytearray(example)
    edge[1]=i
    edge[2:8]=bytes([157,99,157,157,100,100])
    edge[8:17]=bytes([i,157,157,255,0,0,6,157,157])
    render(today,edge,name="extreme" if i==6 else None)
render(today,bytes([255])*1056)
rollover=render(date(2027,1,2),example,1,"tomorrow")
assert rollover.crop((134,244,390,260)).tobytes()==sample.crop((134,270,390,286)).tobytes()
render(date(2027,2,28),example,58,"four-rows")
render(date(2027,5,31),empty,name="six-rows")
render(date(2028,2,29),empty)
render(date(2051,12,31),empty)
print("PASS dashboard, image size",binary.stat().st_size,"bytes")
