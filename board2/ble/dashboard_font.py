"""Rasterise the fixed HM42 labels offline. Firmware builds use the checked-in result.

Run with Python + Pillow on Windows. Pass a Noto Sans SC variable font as argv[1]
when using a different OS. No fonts or font engines are needed on the display.
"""
from pathlib import Path
from sys import argv

from PIL import Image, ImageDraw, ImageFont

destination = Path(__file__).parent / "src" / "dashboard_art.h"
source = argv[1] if len(argv) > 1 else "C:/Windows/Fonts/NotoSansSC-VF.ttf"
art = ["// Rendered by dashboard_font.py with Noto Sans SC. Regenerate to change labels."]


def raster(text, w, h, size, weight):
    font = ImageFont.truetype(source, size)
    font.set_variation_by_axes([weight])
    out = Image.new("L", (w + 6, h + 6))
    draw = ImageDraw.Draw(out)
    x0, y0, x1, y1 = draw.textbbox((0, 0), text, font=font)
    draw.text((3-x0,3-y0),text,font=font,fill=255)
    mask = out.point(lambda p: int(p >= 105), mode="1")
    mask = mask.crop(mask.getbbox())
    assert mask.width <= w and mask.height <= h, (text, w, h, mask.size)
    out = Image.new("1", (w, h))
    out.paste(mask, ((w - mask.width) // 2, (h - mask.height) // 2))
    return out.tobytes()


def emit(name, bitmaps):
    art.append("static const u8 " + name + "[] = {")
    for label, raw in bitmaps:
        art.append("    // " + label)
        for i in range(0, len(raw), 32):
            art.append("    " + ",".join(map(str, raw[i:i+32])) + ",")
    art.append("};")


def alphabet(name, labels, width, size, weight):
    cjk = sorted(set(labels))
    codes = ",".join(str(ord(ch)) for ch in cjk)
    art.append("static const u16 " + name + "_codes[] = {" + codes + "};")
    emit(name, [(ch, raster(ch, width, width, size, weight)) for ch in cjk])


lunar = "月一二三四五六七八九十初廿正冬腊闰"
terms = ("小寒大寒立春雨水惊蛰春分清明谷雨立夏小满芒种夏至"
         "小暑大暑立秋处暑白露秋分寒露霜降立冬小雪大雪冬至")
festivals = "元旦除夕春节宵端午七中秋重阳劳动国庆"
cycle = "甲乙丙丁戊己庚辛壬癸子丑寅卯辰巳午未申酉戌亥鼠牛虎兔龙蛇马羊猴鸡狗猪"
alphabet("dash_labels", cycle+"年月日一二三四五六第周近期程", 16, 15, 460)
alphabet("dash_detail", lunar+terms+festivals+"休班", 12, 12, 490)
# Slightly heavier strokes at smaller sizes keep 1-bit glyphs legible.
emit("dash_grid", [(ch, raster(ch, 16, 26, 29, 420)) for ch in "0123456789"])
emit("dash_dense", [(ch, raster(ch, 14, 21, 24, 460)) for ch in "0123456789"])
emit("dash_numbers", [(ch, raster(ch, 10, 16, 16, 500)) for ch in "0123456789-V"])
device_chars = "0123456789ABCDEF-HMLOK"
art.append(f'static const char dash_device_chars[] = "{device_chars}";')
emit("dash_device", [(ch, raster(ch, 7, 12, 10, 590)) for ch in device_chars])
destination.write_text("\n".join(art) + "\n", encoding="utf-8")
