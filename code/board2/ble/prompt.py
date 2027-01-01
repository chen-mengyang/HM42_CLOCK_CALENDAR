"""Build the WeChat startup screen. Never commit a temporary preview token."""
import os,sys
from pathlib import Path
from itertools import groupby
from PIL import Image, ImageDraw, ImageFont
import zxingcpp
import qrcode

out = Path('out')
out.mkdir(exist_ok=True)
device = sys.argv[1] if len(sys.argv)>1 else 'HM42-CLOCK'
temporary = os.environ.get('HM42_WECHAT_PREVIEW')
official = os.environ.get('HM42_WECHAT_CODE')
if temporary and official: raise ValueError('Select only one WeChat code')
im = Image.new('L', (400, 300), 255)
if official:
    # Official circular mini program codes must retain the original artwork.
    qr = Image.open(official).convert('RGBA')
    assert qr.width == qr.height and qr.width >= 220
    qr = qr.resize((220,220), Image.Resampling.LANCZOS)
    im.paste(qr, (3,68), qr)
else:
    payload = device.encode('ascii')
    if temporary:
        source = zxingcpp.read_barcode(Image.open(temporary))
        if not source or source.format != zxingcpp.BarcodeFormat.QRCode:
            raise ValueError('Expected a WeChat developer tools preview QR')
        payload = source.bytes
    code = qrcode.QRCode(box_size=1,border=4)
    code.add_data(payload, optimize=0)
    matrix = code.make_image().get_image().convert('L')
    scale = 224//matrix.width
    assert scale >= 3
    side = scale*matrix.width
    im.paste(matrix.resize((side,side), Image.Resampling.NEAREST), ((226-side)//2, (356-side)//2))
d = ImageDraw.Draw(im)

def label(x, y, text, size, bold=False):
    font = ImageFont.truetype('C:/Windows/Fonts/msyh'+('bd' if bold else '')+'.ttc', size)
    bounds = d.textbbox((x,y), text, anchor='mm', font=font)
    assert 0 <= bounds[0] and bounds[2] < 400 and bounds[1] >= 0 and bounds[3] < 300
    d.text((x,y), text, anchor='mm', font=font, fill=0)

label(101, 32, '墨水屏校时', 29, True)
label(320, 33, '等待连接', 21, True)
d.line((24, 64, 375, 64), fill=0, width=2)
label(301, 101, '微信扫一扫' if official or temporary else '打开小程序', 23, True)
label(301, 141, '小程序测试版' if temporary else ('进入小程序' if official else '在程序内扫码'), 18)
d.line((227, 180, 375, 180), fill=0, width=1)
label(301, 211, '蓝牙设备名', 18)
label(301, 249, device, 21, True)
im = im.point(lambda v: 255 if v >= 144 else 0).convert('1')
red = [(244, 28, 12, 12), (24, 62, 150, 6)]
preview = im.convert('RGB')
for x,y,w,h in red:
    assert im.crop((x,y,x+w,y+h)).getextrema()[0] == 255 or y == 62
    preview.paste('#bc151e', (x,y,x+w,y+h))
preview.save(out/'startup.png')
if not official: assert zxingcpp.read_barcode(preview).bytes == payload

# XOR each scanline with the preceding one. QR rows repeat six times.
raw = im.tobytes()
delta = bytes(a^b for a,b in zip(raw, bytes(50)+raw))
data, literal = bytearray(), bytearray()
def flush():
    if literal:
        data.append(len(literal))
        data.extend(literal)
        literal.clear()
for value, group in groupby(delta):
    n = len(list(group))
    if n < 3:
        for _ in range(n):
            literal.append(value)
            if len(literal) == 127: flush()
    else:
        flush()
        while n:
            count = min(n,127)
            data.extend([128+count, value])
            n -= count
flush()
# Check both the bytecode and the scanline filter before linking.
test = bytearray()
i = 0
while i < len(data):
    code = data[i]
    i += 1
    if code & 128:
        test.extend([data[i]]*(code&127))
        i += 1
    else:
        test.extend(data[i:i+code])
        i += code
for i in range(50,len(test)): test[i] ^= test[i-50]
assert bytes(test) == raw and len(raw) == 15000
print('boot bytes', len(data))
(out/'prompt.h').write_text('static const unsigned char startup_rle[]={'+','.join(map(str,data))+'};\n'
    + 'static void startup_color(void){\n' + ''.join('box(%d,%d,%d,%d,RED);\n'%r for r in red) + '}\n')
