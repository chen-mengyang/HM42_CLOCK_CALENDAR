"""Exercise the RAM image on an emulated Cortex M0, replacing only panel I/O.
Requires Python with pyelftools and unicorn. Run build.ps1 -Live first.
"""
from datetime import datetime, timedelta
from pathlib import Path
from struct import pack, unpack
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_MCLASS, UC_MODE_THUMB
from unicorn.arm_const import UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3

root = Path(__file__).parent
with (root/'live.elf').open('rb') as f:
    syms = {s.name:s['st_value'] for s in ELFFile(f).get_section_by_name('.symtab').iter_symbols()}

base = 0x07fc0000
done = base + 0x7000
cpu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
cpu.mem_map(base, 65536)
cpu.mem_write(base, (root/'live.bin').read_bytes())
cpu.reg_write(UC_ARM_REG_SP, base+0x7ff0)

def word(addr):
    return unpack('<I', cpu.mem_read(addr,4))[0]

def run(name, stop=done):
    cpu.reg_write(UC_ARM_REG_LR, done|1)
    cpu.emu_start(syms[name]|1, stop, count=4000000)
    assert cpu.reg_read(UC_ARM_REG_PC)==stop, name
    return cpu.reg_read(UC_ARM_REG_R0)

def frame():
    return cpu.mem_read(syms['fb_bw'],30000)

def verify_day(now):
    assert word(base+0x8034)==int(now.strftime('%Y%m%d'))
    assert word(base+0x803c)==0
    for field, val in [('hour',now.hour), ('minute',now.minute), ('wday',(now.weekday()+1)%7)]:
        assert word(syms[field])==val, (field, now)

# Test midnight across New Year's Eve, plus a complete day's worth of transitions.
now = datetime(2026,12,31,23,59)
for _ in range((now.date()-datetime(2025,1,1).date()).days):
    run('date_inc')
    run('ldate_inc')
for field, val in [('hour',23), ('minute',59)]:
    cpu.mem_write(syms[field],pack('<I',val))
assert run('render_day')
verify_day(now)
modes=[0]*4
for i in range(1441):
    old=frame()
    now+=timedelta(minutes=1)
    cpu.reg_write(UC_ARM_REG_SP,base+0x7ff0)
    mode=run('next_minute',syms['paint']&~1)
    mode_expected=0 if now.hour==now.minute==0 else 3 if now.minute%10==0 else 2
    assert mode==mode_expected, (now,mode)
    modes[mode]+=1
    verify_day(now)
    new=frame()
    if mode:
        assert old[4000:]==new[4000:]
        left,right,top=[cpu.reg_read(reg) for reg in (UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)]
        bottom=word(cpu.reg_read(UC_ARM_REG_SP))
        assert 0<=left<=right<30 and 0<=top<=bottom<80
        assert (left,right,top,bottom)==(23 if mode==2 else 16 if now.minute else 0,29,0,79)
        for y in range(80):
            for x in range(50):
                n=y*50+x
                diff=old[n]^new[n]
                if left<=x<=right and top<=y<=bottom:
                    assert new[15000+n]==0
                else:
                    assert not diff,(now,x,y)
    assert run('render_day')
    assert new==frame(),now
print('PASS',now,'full/first/digit/clean',modes)
