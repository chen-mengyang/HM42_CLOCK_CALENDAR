import os, subprocess, sys, re
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from xml.etree import ElementTree as ET
os.chdir(Path(__file__).resolve().parent)
sdk=Path('../../../DA145xx_SDK/6.0.22.1401/sdk').resolve()
example=sdk.parent/'projects/target_apps/ble_examples/ble_app_peripheral'
uv=example/'Keil_5'
target=ET.parse(uv/'ble_app_peripheral.uvprojx').find('.//Target')
assert target.findtext('TargetName')=='DA14585'
tools=Path('C:/Program Files (x86)/GNU Arm Embedded Toolchain/10 2021.10/bin')
out=Path('out')
out.mkdir(exist_ok=True)
device_id=os.environ.get('HM42_DEVICE_ID','CLOCK').upper()
if not re.fullmatch('CLOCK|[0-9A-F]{6}',device_id):
    raise ValueError('HM42_DEVICE_ID must be six hexadecimal digits')
device_name='HM42-'+device_id
(out/'device.h').write_text(f'#define HM42_DEVICE_NAME "{device_name}"\n',encoding='ascii')
def run(tool,*args):
    args=[str(a).replace('\\','/') for a in args]
    p=subprocess.run([tools/('arm-none-eabi-'+tool+'.exe'),*args],capture_output=True)
    msg=(p.stdout+p.stderr).decode('utf-8','replace')
    if p.returncode:raise RuntimeError(msg)
    return msg
includes=[Path('src'),out/'config',Path('../../fw'),Path('../../refs/HMCLOCK/src/epd')]
for f in target.findtext('TargetOption/TargetArmAds/Cads/VariousControls/IncludePath').split(';'):
    d=(uv/f).resolve()
    if d.is_dir(): includes.append(Path(os.path.relpath(d)))
config=out/'config'
config.mkdir(exist_ok=True)
for f in (example/'src/config').glob('*.h'):
    t=f.read_text(encoding='utf-8-sig')
    if f.name=='user_config.h':
        t=t.replace('DLG-PRPH',device_name).replace('.max_mtu = 23,','.max_mtu = 183,')
        t=t.replace('ARCH_SLEEP_OFF','ARCH_EXT_SLEEP_ON')
        a=t.index('#define USER_ADVERTISE_DATA ')
        b=t.index('#define USER_ADVERTISE_DATA_LEN',a)
        t=t[:a]+'#define USER_ADVERTISE_DATA ("\\x03\\x03\\x00\\xff")\n'+t[b:]

    if f.name=='da14585_config_advanced.h':
        t=t.replace('CFG_RET_DATA_SIZE    (2048)','CFG_RET_DATA_SIZE    (3072)')
    if f.name=='user_modules_config.h':t=re.sub(r'(EXCLUDE_DLG_DISS +)\(0\)',r'\1(1)',t)
    if f.name=='user_profiles_config.h':t=t.replace('#define CFG_PRF_DISS','#undef CFG_PRF_DISS')
    (config/f.name).write_text(t,encoding='utf8')
sources=[]
for group in target.findall('Groups/Group'):
    for f in group.findall('Files/File'):
        if f.findtext('FileOption/CommonProperty/IncludeInBuild')=='0':continue
        file=(uv/f.findtext('FilePath')).resolve()
        if file.suffix!='.c' or re.search('531|535|fpga',file.name):continue
        if file.name in ('user_peripheral.c','user_custs1_impl.c','user_custs1_def.c','user_periph_setup.c'):continue
        if file.name=='user_custs_config.c':
            (out/file.name).write_bytes(file.read_bytes())
            sources.append(out/file.name)
        else:sources.append(Path(os.path.relpath(file)))
sources.extend(Path('../../fw')/name for name in ('epd.c','epd_hw.c'))
sources.extend(Path('src').glob('*.c'))
for name in ('startup_DA14585_586.S','ivtable_DA14585_586.S'):
    t=(sdk/'platform/arch/boot/GCC'/name).read_text()
    t=t.replace('.section .vectors','.section .vectors,"a"').replace('.section .isr_impl','.section .isr_impl,"ax"')
    # SDK's linker copy table counts bytes, GCC startup expects word counts.
    t=t.replace('lsls     r3, r3, #2','nop')
    (out/name).write_text(t)
    sources.append(out/name)
cpu=['-mcpu=cortex-m0','-mthumb','-Os','-g1','-ffunction-sections','-fdata-sections','-fno-unwind-tables','-fno-strict-aliasing','-fshort-enums','-fshort-wchar','-fno-common','-D__DA14585__','-D__STACK_SIZE=2048']
args=cpu+['-I'+str(d) for d in includes]
(out/'flags.rsp').write_text('\n'.join(str(a).replace('\\','/') for a in args))
def compile_file(f):
    obj=out/(f.stem+'.o')
    extra=[] if f.suffix=='.S' or f.name in ('epd_hw.c','epd.c') else ['-std=gnu11','-include','da1458x_config_basic.h','-include','da1458x_config_advanced.h','-include','user_config.h']
    try:msg=run('gcc','@out/flags.rsp',*extra,'-c',f,'-o',obj)
    except RuntimeError as e:
        (out/(f.stem+'.err')).write_text(str(e))
        return (None,str(e))
    (out/(f.stem+'.err')).write_text(msg)
    return obj,msg
def main():
    subprocess.run([sys.executable,'prompt.py',device_name],check=True)
    if not Path('../calendar/hmtime.inc').exists(): subprocess.run(['pwsh','-File','../calendar/build.ps1'],check=True)
    with ThreadPoolExecutor(6) as pool:results=list(pool.map(compile_file,sources))
    errors=[msg for obj,msg in results if not obj]
    if errors:
        print(len(errors),'failures',errors[0][:1600]);sys.exit(1)
    ld=sdk/'common_project_files/ldscripts/ldscript_DA14585_586.lds.S'
    run('gcc','@out/flags.rsp','-E','-P',ld,'-o','out/mem.ld')
    script=out/'mem.ld'
    text=script.read_text().replace('__StackTop = ORIGIN(LR_IROM3) + LENGTH(LR_IROM3);','__StackTop = (ORIGIN(LR_IROM3) + LENGTH(LR_IROM3)) & ~7;')
    text=text.replace('*(.bss*)','*(.bss*) *(.planes.*)')
    script.write_text(text.replace('.bss :','.bss (NOLOAD) :'))
    objs=[obj for obj,msg in results]
    print(run('gcc',*cpu,'-nostartfiles','--specs=nano.specs','--specs=nosys.specs','-Wl,--no-wchar-size-warning,--gc-sections,-Map=out/hm42.map,--defsym=_start=main','-L'+str(sdk/'common_project_files/misc'),'-T','out/mem.ld',*objs,sdk/'platform/system_library/output/Keil_5/da14585_586.lib','-o','out/hm42.elf')[:1200])
    run('objcopy','-O','binary','out/hm42.elf','out/hm42.bin')
    import struct
    image=Path('out/hm42.bin').read_bytes()
    sp,pc=struct.unpack_from('<II',image)
    assert 0x07fc9000<=sp<0x07fd7000 and 0x07fc0110<pc<0x07fc0000+len(image) and pc&1,(hex(sp),hex(pc))
    print(run('size','out/hm42.elf'),hex(sp),hex(pc),len(image))
    if len(image)>49088: raise ValueError('Image does not fit the secondary slot')
if __name__=='__main__':main()
