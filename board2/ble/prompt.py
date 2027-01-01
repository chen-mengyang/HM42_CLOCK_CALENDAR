"""Build a 400 x 300 boot image from the same QR code as the web handout."""
from pathlib import Path
from itertools import groupby
from PIL import Image, ImageDraw, ImageFont
import zxingcpp

out = Path('out')
out.mkdir(exist_ok=True)
url = 'https://101.43.101.79/'
qr = Image.open('HM42-HTTPS.png').convert('1')
assert qr.size == (296, 296)
im = Image.new('L', (400, 300), 255)
# 29 modules plus four white modules on each side. Use integral 6 px modules.
im.paste(qr.resize((222, 222), Image.Resampling.NEAREST), (0, 68))
d = ImageDraw.Draw(im)

def label(x, y, text, size, bold=False):
    font = ImageFont.truetype('C:/Windows/Fonts/msyh'+('bd' if bold else '')+'.ttc', size)
    bounds = d.textbbox((x,y), text, anchor='mm', font=font)
    assert 0 <= bounds[0] and bounds[2] < 400 and bounds[1] >= 0 and bounds[3] < 300
    d.text((x,y), text, anchor='mm', font=font, fill=0)

label(87, 32, '扫码校时', 31, True)
label(328, 34, '等待连接', 21, True)
d.line((24, 64, 375, 64), fill=0, width=2)
label(301, 105, '用 Chrome 打开', 20)
label(301, 145, '点「连接并校时」', 20, True)
d.line((227, 180, 375, 180), fill=0, width=1)
label(301, 211, '选择蓝牙设备', 18)
label(301, 249, 'HM42-CLOCK', 23, True)
im = im.point(lambda v: 255 if v >= 144 else 0).convert('1')
red = [(251, 29, 12, 12), (24, 62, 126, 6)]
preview = im.convert('RGB')
for x,y,w,h in red:
    assert im.crop((x,y,x+w,y+h)).getextrema()[0] == 255 or y == 62
    preview.paste('#bc151e', (x,y,x+w,y+h))
preview.save(out/'startup.png')
assert zxingcpp.read_barcode(preview).text == url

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
