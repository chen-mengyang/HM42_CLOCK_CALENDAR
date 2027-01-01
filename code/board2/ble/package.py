from pathlib import Path
import os,struct,hashlib,zlib,argparse,subprocess
os.chdir(Path(__file__).parent)
parser=argparse.ArgumentParser()
mode=parser.add_mutually_exclusive_group()
mode.add_argument('--from-v2', action='store_true', help='upgrade the verified BLE-only slot')
mode.add_argument('--rollback-v2', action='store_true', help='restore the previous BLE slot from this exact build')
mode.add_argument('--from-v3', action='store_true', help='upgrade the verified HTTPS QR slot')
mode.add_argument('--rollback-v3', action='store_true', help='return to HTTPS QR from this exact build')
mode.add_argument('--from-v4', action='store_true', help='upgrade the verified local WeChat v4 slot')
mode.add_argument('--rollback-v4', action='store_true', help='restore the archived local WeChat v4 slot')
mode.add_argument('--from-v5', action='store_true', help='upgrade the verified photo calendar v5 slot')
mode.add_argument('--rollback-v5', action='store_true', help='restore the archived photo calendar v5 slot')
mode.add_argument('--from-v6', action='store_true', help='upgrade the verified V6 calendar slot')
mode.add_argument('--rollback-v6', action='store_true', help='restore the archived V6 calendar slot')
mode.add_argument('--from-v7', action='store_true', help='upgrade the verified V7 persistent BLE slot')
mode.add_argument('--rollback-v7', action='store_true', help='restore the archived V7 persistent BLE slot')
mode.add_argument('--from-v8', action='store_true', help='upgrade the verified V8 full calendar slot')
mode.add_argument('--rollback-v8', action='store_true', help='restore the archived V8 full calendar slot')
mode.add_argument('--restore', action='store_true', help='restore the stock slot from this exact build')
args=parser.parse_args()
p=Path('out')
stock=Path('../stock_board2/flash.bin').read_bytes()
assert hashlib.sha256(stock).hexdigest()=='8445cf45ce9dd3283694e54360835aa7a1b1fef66a7931adbbadd6eff07d5a6a'
old=stock[0x1f000:0x2b000]
image=(p/'hm42.bin').read_bytes()
assert len(image)+64<=len(old) and struct.unpack_from('<I',image,4)[0]&1
header=bytearray(old[:64])
struct.pack_into('<4BII',header,0,0x70,0x51,0xaa,9,len(image),zlib.crc32(image))
new=(header+image).ljust(len(old),b'\xff')
if args.from_v2 or args.rollback_v2:
    old=Path('previous-v2/slot.bin').read_bytes()
    assert hashlib.sha256(old).hexdigest()=='885a0c250d4b250b71303c42962aa0fd3a8f5d81ffbe7a4e83973dbfa08807ba'
if args.from_v3 or args.rollback_v3:
    old=Path('release-qr-v3/slot.bin').read_bytes()
    assert hashlib.sha256(old).hexdigest()=='0188acbacee8159ffacecc4b58cee70e2fc26833a0b0adb2f00409b811cf0d4a'
if args.from_v4 or args.rollback_v4:
    old=Path('local-wechat-v4/slot.bin').read_bytes()
    assert hashlib.sha256(old).hexdigest()=='961b97a982e12773640862a7bccc8d77fbf4e3badf4ca3f371975b1b78666802'
if args.from_v5 or args.rollback_v5:
    old=Path('local-wechat-v5/slot.bin').read_bytes()
    assert hashlib.sha256(old).hexdigest()=='ef27afda61f4bfedc370eef14f1d78a388e69811e55449ac3d30fb04bb680b0c'
if args.from_v6 or args.rollback_v6:
    old=Path('local-wechat-v6/slot.bin').read_bytes()
    assert hashlib.sha256(old).hexdigest()=='3d1eb8186ee8b1592396b57286298026f7780610299fcd42530b4b2979e476b7'
if args.from_v7 or args.rollback_v7:
    old=Path('local-wechat-v7/slot.bin').read_bytes()
    assert hashlib.sha256(old).hexdigest()=='faef5fbb5ddeda124997f98b17510b9ce6734ef78365af7703fabed2d3c7da61'
if args.from_v8 or args.rollback_v8:
    old=Path('local-wechat-v8/slot.bin').read_bytes()
    assert hashlib.sha256(old).hexdigest()=='a9103f739ce2965a5ebac8b86d312e8f0109de007d8a5cbd176a6afd500a8d6f'
if args.restore or args.rollback_v2 or args.rollback_v3 or args.rollback_v4 or args.rollback_v5 or args.rollback_v6 or args.rollback_v7 or args.rollback_v8:new,old=old,new
(p/'slot.bin').write_bytes(new)
(p/'slot.h').write_text(f'#define SLOT_CRC 0x{zlib.crc32(new):08x}u\n#define OLD_CRC 0x{zlib.crc32(old):08x}u\n')
(p/'payload.S').write_text('.section .rodata.slot,"a"\n.align 2\n.global slot\nslot:\n.incbin "out/slot.bin"\n')
(p/'slot.ld').write_text(Path('../ram.ld').read_text().replace('0x3800','0xd000').replace('0x07fc3ff0','0x07fceff0'))
gcc='C:/Program Files (x86)/GNU Arm Embedded Toolchain/10 2021.10/bin/arm-none-eabi-'
subprocess.run([gcc+'gcc.exe','-Os','-mcpu=cortex-m0','-mthumb','-ffreestanding','-fno-builtin','-ffunction-sections','-fdata-sections','-nostdlib','-Iout','-I../../fw','-T','out/slot.ld','../../fw/startup.s','slot.c','../../fw/epd_hw.c','../../fw/spi_flash.c','out/payload.S','-Wl,--gc-sections','-o','out/slot.elf','-lgcc'],check=True)
subprocess.run([gcc+'objcopy.exe','-O','binary','out/slot.elf','out/writer.bin'],check=True)
assert len((p/'writer.bin').read_bytes())<0xd000
print((p/'slot.h').read_text(),len((p/'writer.bin').read_bytes()))
