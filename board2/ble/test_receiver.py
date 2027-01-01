"""Exercise the receiver and midnight rollover in the linked ARM firmware."""
from datetime import date
from pathlib import Path
from struct import pack
from zlib import crc32
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_MCLASS, UC_MODE_THUMB, UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_PC,
                               UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2)

out = Path(__file__).resolve().parent/'out'
with (out/'hm42.elf').open('rb') as stream:
    syms = {s.name:s['st_value'] for s in ELFFile(stream).get_section_by_name('.symtab').iter_symbols()}
base = 0x07fc0000
stop = base+0x16ff0
scratch = base+0x16000
cpu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
cpu.mem_map(base, 0x18000)
cpu.mem_write(base, (out/'hm42.bin').read_bytes())
cpu.mem_write(syms['ready'],b'\x01')
# A nonzero timer handle lets us observe the pending job without starting
# the SDK event loop or performing any SPI operations.
cpu.mem_write(syms['work'],b'\x01')

# The SDK links division to a chip ROM entry point outside the image.
# Gregorian leap-year checks divide a positive year by 100 or 400.
def divide(cpu, address, size, context):
    q,r=divmod(cpu.reg_read(UC_ARM_REG_R0),cpu.reg_read(UC_ARM_REG_R1))
    cpu.reg_write(UC_ARM_REG_R0,q)
    cpu.reg_write(UC_ARM_REG_R1,r)


div=syms['__aeabi_idivmod'] & ~1
cpu.mem_map(div & ~4095,4096)
cpu.mem_write(div,b'\x70\x47')  # bx lr
cpu.hook_add(UC_HOOK_CODE,divide,begin=div,end=div)


def call(name, *args):
    cpu.reg_write(UC_ARM_REG_SP,syms['__StackTop'])
    cpu.reg_write(UC_ARM_REG_LR,stop|1)
    for reg,arg in zip([UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2],args):
        cpu.reg_write(reg,arg)
    cpu.emu_start(syms[name]|1,stop,count=5000000)
    assert cpu.reg_read(UC_ARM_REG_PC)==stop
    return cpu.reg_read(UC_ARM_REG_R0)


def read(key, size=1):
    return int.from_bytes(cpu.mem_read(syms[key],size),'little')


def write(data,start=False):
    cpu.mem_write(scratch,data)
    return call('screen_receive',scratch,len(data),int(start))


def commit(mode,crc=0):
    cpu.mem_write(scratch,pack('<BH7BH',145,2028,1,28,23,59,59,1,0xc0+mode if mode else 0,crc&65535))
    return call('screen_set',(date(2028,2,28)-date(2025,1,1)).days,scratch)


def transfer(data,mode,chunk):
    crc=crc32(data)
    header=pack('<4sBBHI',b'\xff\xffH4',1,mode,len(data),crc)
    assert not write(header[:-1],True)
    assert write(header,True)
    assert not write(b'\x01\x00\xff')  # out of order
    assert not commit(mode,crc)
    assert write(header,True)
    assert write(b'\x00\x00\xff')
    assert not commit(mode,crc)         # truncated
    call('screen_abort')
    assert not commit(mode,crc)
    assert write(header,True)
    for pos in range(0,len(data),chunk):
        assert write(pack('<H',pos)+data[pos:pos+chunk])
    assert not commit(mode,crc^1)
    assert commit(mode,crc)
    assert not write(header,True)       # still waiting for the panel


photo=bytes((i*37)&255 for i in range(30000))
transfer(photo,2,178)
assert read('album') and read('pending')==6
assert cpu.mem_read(syms['fb_bw'],15000)==photo[:15000]
assert cpu.mem_read(syms['fb_rr'],15000)==photo[15000:]
cpu.mem_write(syms['pending'],bytes(1))
call('screen_minute')
assert not read('pending') and read('minute',4)==59

card=bytes([3,1,4,8,254,4,46,50])+bytes(1048)
transfer(card,1,18)
assert not read('album') and read('pending')==4
assert cpu.mem_read(syms['card'],1056)==card
cpu.mem_write(syms['pending'],bytes(1))
call('screen_minute')
assert (read('year',4),read('month',4),read('date',4))==(2028,1,28)
assert read('pending')==4 and read('elapsed',4)==1
cpu.mem_write(syms['pending'],bytes(1))
call('screen_minute')
assert not read('pending') and read('minute',4)==1
assert commit(0) and cpu.mem_read(syms['card'],1056)==bytes(1056)
print('PASS HM42 receiver, frame boundaries, abort, midnight and legacy time sync')
