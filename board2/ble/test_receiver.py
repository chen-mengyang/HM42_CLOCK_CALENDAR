"""Exercise the receiver and midnight rollover in the linked ARM firmware."""
from datetime import date, timedelta
from pathlib import Path
from struct import pack
from zlib import crc32
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_MCLASS, UC_MODE_THUMB, UC_HOOK_CODE, UC_HOOK_MEM_READ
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


def check_supply():
    # Exercise the linked SDK driver. Emulate the ADC completing a conversion
    # when the code polls START. The first two muted readings calibrate offset.
    cpu.mem_map(0x50000000,0x2000)
    cpu.mem_map(0xe000e000,0x1000)
    ctrl=0x50001500
    sys_stat=0x50000014
    ana_stat=0x5000002a
    samples=[]
    channels=[]
    def conversion(cpu,access,address,size,value,user):
        state=int.from_bytes(cpu.mem_read(ctrl,2),'little')
        if not state&2:
            return
        muted=state&0x1000
        if not muted:
            assert cpu.mem_read(ctrl+2,1)[0]&2 # 3x attenuation
            channels.append((state>>6)&15)
        cpu.mem_write(ctrl+10,pack('<H',512 if muted else samples.pop(0)))
        cpu.mem_write(ctrl,pack('<H',state & ~2))

    hook=cpu.hook_add(UC_HOOK_MEM_READ,conversion,begin=ctrl,end=ctrl)
    assert call('measure_battery_mv')==0  # peripheral domain down
    cpu.mem_write(sys_stat,pack('<H',8))
    cpu.mem_write(ctrl,pack('<H',1))
    assert call('measure_battery_mv')==0 and cpu.mem_read(ctrl,1)[0]==1
    cpu.mem_write(ctrl,pack('<H',0))
    for boost,values,mv in ((False,[938,939,940,939,938,938],3300),
                            (True,[426,427]*3,1499),
                            (False,[853,854]*3,3001),
                            (False,[1022,1023]*3,3595),
                            (False,[1023,1023]*3,3600),(False,[0,0],0)):
        samples[:]=values
        channels.clear()
        cpu.mem_write(ana_stat,pack('<H',512 if boost else 0))
        assert call('measure_battery_mv')==mv
        assert not samples and channels==[9 if boost else 7]*len(values)
        assert cpu.mem_read(ctrl,2)==bytes(2)
    cpu.hook_del(hook)


check_supply()
print('PASS battery ADC channel, calibration, averaging, saturation and shutdown')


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
    assert call('screen_queued')
    assert not write(header,True)       # still waiting for the panel


def displayed():
    cpu.mem_write(syms['pending'],bytes(1))


# Refuse obsolete combined frames, including on an otherwise valid link.
for kind,size in ((3,8800),(5,11360)):
    assert not write(pack('<4sBBHI',b'\xff\xffH4',1,kind,size,0),True)
assert not call('screen_queued')
card=bytes([1])+bytes(1055)
transfer(card,1,178)
assert read('pending')==4 and not read('album')
assert cpu.mem_read(syms['card'],1056)==card
displayed()
call('screen_minute')
assert read('pending')==4
displayed()

# A cancelled full-screen upload must not destroy the stored calendar.
assert commit(0)
displayed()
assert write(pack('<4sBBHI',b'\xff\xffH4',1,2,30000,0),True)
for i in range(0,4000,100):
    assert write(pack('<H',i)+bytes(100))
call('screen_minute')
call('screen_abort')
assert read('pending')==4
assert cpu.mem_read(syms['card'],1056)==card
displayed()

for step in (37,41):
    photo=bytes((i*step)&255 for i in range(30000))
    transfer(photo,2,178)
    assert read('album') and read('pending')==6
    assert cpu.mem_read(syms['fb_bw'],15000)==photo[:15000]
    assert cpu.mem_read(syms['fb_rr'],15000)==photo[15000:]
    assert cpu.mem_read(syms['card'],1056)==card
    displayed()
call('screen_minute')
assert not read('pending') and read('minute',4)==59
assert commit(0)
assert not read('album') and read('pending')==4
assert cpu.mem_read(syms['card'],1056)==card
displayed()

transfer(card,1,18)
assert not read('album') and read('pending')==4
assert cpu.mem_read(syms['card'],1056)==card
cpu.mem_write(syms['pending'],bytes(1))
call('screen_minute')
assert (read('year',4),read('month',4),read('date',4))==(2028,1,28)
assert read('pending')==4
cpu.mem_write(syms['pending'],bytes(1))
call('screen_minute')
assert not read('pending') and read('minute',4)==1
assert commit(0) and cpu.mem_read(syms['card'],1056)==card
displayed()
extended=bytearray((i*13)&255 for i in range(3616))
extended[0]=1
transfer(bytes(extended),4,178)
assert read('pending')==4 and not read('album')
expected_card=bytes([0x81])+extended[1:]
assert cpu.mem_read(syms['card'],3616)==expected_card
displayed()
assert commit(0)
assert cpu.mem_read(syms['card'],3616)==expected_card
displayed()
# Replay fifteen days of the application's minute callbacks with no BLE writes.
# The leap day and the month boundary must each trigger just one full refresh.
for day in range(1,16):
    call('screen_minute')
    expected=date(2028,2,28)+timedelta(days=day)
    assert (read('year',4),read('month',4)+1,read('date',4)+1)==(expected.year,expected.month,expected.day)
    assert read('pending')==4
    assert cpu.mem_read(syms['card'],3616)==expected_card
    displayed()
    for _ in range(1439):
        call('screen_minute')
        assert not read('pending')
transfer(bytes([0x84])+bytes(1055),1,18)
assert read('card')==0   # reserved flags cannot force an alternate layout
print('PASS HM42 receiver, consecutive photos, calendar, abort, 15 offline days')
