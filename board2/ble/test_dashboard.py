"""Check the actual Cortex-M0 dashboard in Unicorn without connecting a board.

Run after extracting hmtime.inc with ../calendar/build.ps1. Requires Pillow,
pyelftools, unicorn and the same ARM GCC installation as the BLE project.
Pass --all-months to additionally exercise 2025 through 2051 month by month.
"""
from calendar import monthrange
from datetime import date
from pathlib import Path
from struct import unpack
import os
import subprocess
import sys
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
#define HM42_DEVICE_NAME "HM42-123ABC"
#include "../src/dashboard.h"
int Reset_Handler(const u8 *data, unsigned delta, unsigned mv){
    while(delta--){date_inc();ldate_inc();}
    int ly=l_year,lm=l_month,ld=l_date;
    return render_dashboard(data,mv) && l_year==ly && l_month==lm && l_date==ld;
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
    symbols=list(ELFFile(fp).get_section_by_name(".symtab").iter_symbols())
    syms={s.name:s["st_value"] for s in symbols}
    sizes={s.name:s["st_size"] for s in symbols}

base=0x07fc0000
stop=base+0x7ff0
settings_end=base+0x11000
cpu=Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
# End the variable-sized settings blob just before an unmapped page so an
# accidental ninth event or a legacy/extended layout mismatch faults.
cpu.mem_map(base,0x11000)
cpu.mem_write(base,binary.read_bytes())
current=date(2025,1,1)
initial=bytes(cpu.mem_read(base,0x8000))


def render(day, payload, name=None, mv=3024):
    global current
    assert day>=current and len(payload)==(3616 if payload[0]&0x80 else 1056)
    settings=settings_end-len(payload)
    cpu.mem_write(settings, bytes(payload))
    cpu.reg_write(UC_ARM_REG_SP,stop)
    cpu.reg_write(UC_ARM_REG_LR,stop|1)
    cpu.reg_write(UC_ARM_REG_R0,settings)
    cpu.reg_write(UC_ARM_REG_R1,(day-current).days)
    cpu.reg_write(UC_ARM_REG_R2,mv)
    cpu.emu_start(syms["Reset_Handler"]|1, stop, count=10000000)
    assert cpu.reg_read(UC_ARM_REG_PC)==stop
    serial,lunar,errors=unpack("<III",cpu.mem_read(syms["res"]+13*4,12))
    assert serial==int(day.strftime("%Y%m%d")) and errors==0, (day,serial,errors)
    assert cpu.reg_read(UC_ARM_REG_R0)==1
    assert cpu.mem_read(settings,len(payload))==payload
    current=day
    bw=bytes(cpu.mem_read(syms["fb_bw"],15000))
    red=bytes(cpu.mem_read(syms["fb_rr"],15000))
    assert not (int.from_bytes(red,"big") & ~int.from_bytes(bw,"big"))
    mask=Image.frombytes("1",(400,300),red)
    mono=Image.frombytes("1",(400,300),bw)
    result=mono.convert("RGB")
    result.paste("#af1525",(0,0,400,300),mask)
    check_digits(result,4,4,str(day.year))
    check_word(result,44,4,"年",16)
    check_digits(result,60,4,str(day.month))
    check_word(result,70 if day.month<10 else 80,4,"月",16)
    check_word(result,186,4,"第",16)
    check_digits(result,202,4,f"{day.isocalendar().week:02}")
    check_word(result,222,4,"周",16)
    week="日一二三四五六" if payload[0]&1 else "一二三四五六日"
    check_word(result,24,27,week[0],16,white=True)
    check_word(result,360,27,week[-1],16,white=True)
    # Verify every numeral, including knockouts on red and days with marks.
    agenda_row=result.getpixel((5,273))==(0,0,0)
    for d in range(1,monthrange(day.year,day.month)[1]+1):
        cx,cy,height=cell(day,d,agenda_row,bool(payload[0]&1))
        font,w,h=("dash_dense",14,21) if height<44 else ("dash_grid",16,26)
        x,y=cx-(w if d>=10 else w//2),cy-7-h//2
        for digit in str(d):
            raw=bytes(cpu.mem_read(syms[font]+int(digit)*2*h,2*h))
            glyph=Image.frombytes("1",(w,h),raw)
            ink=result.crop((x,y,x+w,y+h)).getchannel("G").point(
                lambda p:int((p==255)==(d==day.day)),mode="1")
            # Ignore the background outside the glyph's vertical extent, where
            # the rounded corners of today's tile are intentionally white.
            _,top,_,bottom=glyph.getbbox()
            region=(0,top,w,bottom)
            assert ink.crop(region).tobytes()==glyph.crop(region).tobytes(),(day,d,x,y)
            x+=w
    if name:
        result.save(out/("dashboard-"+name+".png"))
    return result


def check_digits(screen,x,y,text):
    for ch in text:
        offset="0123456789-V".index(ch)
        raw=bytes(cpu.mem_read(syms["dash_numbers"]+offset*32,32))
        glyph=Image.frombytes("1",(10,16),raw)
        ink=screen.crop((x,y,x+10,y+16)).getchannel("G").point(
            lambda p:int(p!=255),mode="1")
        assert glyph.tobytes()==ink.tobytes(),(current,text,ch,x,y)
        x+=10


def check_word(screen,x,y,text,size,white=False):
    # Compare the exact mask for each expected character, including leap-month 闰.
    font="dash_labels" if size==16 else "dash_detail"
    key=font+"_codes"
    codes=unpack("<"+"H"*(sizes[key]//2),cpu.mem_read(syms[key],sizes[key]))
    stride=size*((size+7)//8)
    for ch in text:
        raw=bytes(cpu.mem_read(syms[font]+stride*codes.index(ord(ch)),stride))
        glyph=Image.frombytes("1",(size,size),raw)
        ink=screen.crop((x,y,x+size,y+size)).getchannel("G").point(
            lambda p:int((p==255)==white),mode="1")
        assert glyph.tobytes()==ink.tobytes(), (current,text,ch)
        x+=size


def agenda(text,width=256):
    mask=Image.new("1",(width,16))
    font=ImageFont.truetype("C:/Windows/Fonts/msyh.ttc",14 if width==224 else 15)
    ImageDraw.Draw(mask).text((0,-3),text,font=font,fill=1)
    return mask.tobytes()


def extended(entries, sunday=False):
    assert len(entries)<=8
    payload=bytearray(3616)
    payload[0]=0x80|int(sunday)
    for i,(day,title) in enumerate(entries):
        payload[1+3*i:4+3*i]=bytes([day.year-2000,day.month,day.day])
        payload[32+448*i:32+448*(i+1)]=agenda(title,224)
    return payload


def cell(day,d,lines=0,sunday=False):
    first,days=monthrange(day.year,day.month)
    first=(first+sunday)%7
    rows=(first+days+6)//7
    row,col=divmod(first+d-1,7)
    height=225 if lines else 252
    return 32+56*col,46+(2*row+1)*height//(2*rows),height//rows


def check_caption(screen,day,d,text,sunday=False):
    cx,cy,h=cell(day,d,sunday=sunday)
    check_word(screen,cx-6*len(text),cy+(5 if h<44 else 7),text,12,white=d==day.day)


def check_agenda(day,entries,name=None,sunday=False):
    board=render(day,extended(entries,sunday),name)
    upcoming=[(when,title) for when,title in entries if when>=day]
    for d in range(1,monthrange(day.year,day.month)[1]+1):
        x,y,h=cell(day,d,bool(upcoming),sunday)
        marked=any(when==day.replace(day=d) for when,_ in upcoming)
        center=board.getpixel((x-22,y-7))
        assert center==((175,21,37) if marked else (255,255,255)),(day,d,center)
    if upcoming:
        when,title=upcoming[0]
        check_word(board,5,278,"近期日程",16)
        check_digits(board,80,278,when.strftime("%m-%d"))
        ink=board.crop((138,278,362,294)).convert("1")
        assert ink.tobytes()==bytes(b^255 for b in agenda(title,224)),(day,title)
    return board


today=date(2027,1,1)
entries=[
    (today,"和家人一起去市博物馆看新年特别展"),
    (date(2027,1,3),"图书馆还书"),
    (date(2027,1,6),"晚饭后和朋友打羽毛球"),
    (date(2027,1,12),"体检"),
    (date(2027,1,15),"周末出行准备"),
    (date(2027,1,21),"修剪花草"),
    (date(2027,1,27),"整理相册"),
    (date(2027,1,31),"家庭聚餐"),
]
empty=bytes(1056)
jan=render(date(2025,1,1),empty)
check_word(jan,104,4,"甲辰年",16)
check_word(jan,158,4,"龙",16)
check_caption(jan,current,2,"初三")
leap=render(date(2025,7,25),empty,"leap-month")
check_caption(leap,current,25,"闰六月")
check_caption(leap,current,24,"三十")
check_caption(leap,current,26,"初二")
check_caption(render(date(2025,8,13),empty),current,13,"二十")
october=render(date(2025,10,11),extended([],True),"october")
check_word(october,104,4,"乙巳年",16)
check_word(october,158,4,"蛇",16)
check_digits(october,346,4,"3")
check_digits(october,360,4,"02")
normal=render(current,extended([],True),mv=3295)
check_digits(normal,360,4,"30")
assert normal.crop((335,4,344,20)).getchannel("G").getextrema()==(255,255)
clipped=render(current,extended([],True),"overrange",mv=3600)
check_digits(clipped,346,4,"3")
check_digits(clipped,360,4,"60")
assert clipped.getpixel((343,9))==(175,21,37)
assert clipped.getpixel((335,17))==(175,21,37)
for d,label in ((1,"国庆节"),(6,"中秋节"),(8,"寒露"),(21,"九月"),(23,"霜降"),(29,"重阳节")):
    check_caption(october,current,d,label,True)
cx,cy,_=cell(current,1,sunday=True)
check_word(october,cx+16,cy-13,"休",12)
assert october.getpixel((32,26))==(175,21,37)
assert october.getpixel((88,26))==(0,0,0)
check_word(render(date(2025,12,29),empty,mv=3025),104,4,"乙巳年",16)
plain=render(today,empty,"empty",mv=0)
for x in (336,346,360,370):
    check_digits(plain,x,4,"-")
check_word(plain,104,4,"丙午年",16)
check_word(plain,158,4,"马",16)
check_caption(plain,today,5,"小寒")
cx,cy,_=cell(today,31)
check_word(plain,cx+16,cy-13,"班",12)
assert render(today,extended([]),mv=0).tobytes()==plain.tobytes()
render(today,b"\x7f"+bytes([255])*1055)
render(today,bytes([255])*3616)
legacy=bytearray(1056)
legacy[20:26]=bytes([27,1,1,27,1,8])
legacy[32:544]=agenda("新年家庭聚餐")
legacy[544:]=agenda("图书馆还书")
sample=render(today,legacy,"calendar")
assert len(entries[0][1])==16
check_agenda(today,entries,"agenda")
check_agenda(today,entries,"agenda-sunday",True)
check_agenda(today,[(today,"上午"),(today,"下午"),(today,"晚上"),*entries[3:]])
rollover=render(date(2027,1,2),legacy,"tomorrow")
for image,title in ((sample,"新年家庭聚餐"),(rollover,"图书馆还书")):
    assert image.crop((138,278,394,294)).convert("1").tobytes()==bytes(b^255 for b in agenda(title))
for d in (2,16,22,31):
    check_agenda(date(2027,1,d),entries,"agenda-"+str(d))
assert check_agenda(date(2027,2,1),entries).tobytes()==render(current,empty).tobytes()
spring=render(date(2027,2,6),empty,"spring")
check_word(spring,104,4,"丁未年",16)
check_word(spring,158,4,"羊",16)
check_caption(spring,current,5,"除夕")
check_caption(spring,current,20,"元宵节")
four=render(date(2027,2,28),empty,"four-rows")
check_caption(four,current,6,"春节")
six=date(2027,5,31)
render(six,empty,"six-rows")
check_agenda(six,[(six,t) for _,t in entries],"six-agenda")
render(date(2028,2,29),empty)
winter=render(date(2033,12,23),empty,"leap-winter")
check_caption(winter,current,22,"闰冬月")
check_caption(render(date(2034,1,19),empty),current,19,"廿九")
check_caption(render(date(2051,12,31),empty),current,31,"廿九")
if "--all-months" in sys.argv:
    cpu.mem_write(base,initial)
    current=date(2025,1,1)
    for yr in range(2025,2052):
        for mo in range(1,13):
            day=date(yr,mo,monthrange(yr,mo)[1])
            render(day,extended([],mo%2))
    print("PASS 324 month-end renders")
print("PASS dashboard, image size",binary.stat().st_size,"bytes")
