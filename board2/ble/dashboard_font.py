"""Rasterise the fixed HM42 labels offline. Firmware builds use the checked-in result.

Run with Python + Pillow on Windows. Pass a Noto Sans SC variable font as argv[1]
when using a different OS. No fonts or font engines are needed on the display.
"""
from math import cos, pi, sin
from pathlib import Path
from sys import argv

from PIL import Image, ImageDraw, ImageFont

destination = Path(__file__).parent / "src" / "dashboard_art.h"
source = argv[1] if len(argv) > 1 else "C:/Windows/Fonts/NotoSansSC-VF.ttf"
art = ["// Rendered by dashboard_font.py with Noto Sans SC. Regenerate to change labels."]


def raster(text, w, h, size, weight):
    font = ImageFont.truetype(source, size)
    font.set_variation_by_axes([weight])
    out = Image.new("L", (w, h))
    draw = ImageDraw.Draw(out)
    x0, y0, x1, y1 = draw.textbbox((0, 0), text, font=font)
    assert x1 - x0 <= w and y1 - y0 <= h, (text, w, h, x0, y0, x1, y1)
    draw.text(((w - x1 - x0) // 2, (h - y1 - y0) // 2), text, font=font, fill=255)
    if text == "-":
        mask = out.crop(out.getbbox())
        out = Image.new("L", (w, h))
        out.paste(mask, ((w - mask.width) // 2, (h - mask.height) // 2))
    return out.point(lambda p: int(p >= 105), mode="1").tobytes()


def emit(name, bitmaps):
    art.append("static const u8 " + name + "[] = {")
    for label, raw in bitmaps:
        art.append("    // " + label)
        for i in range(0, len(raw), 32):
            art.append("    " + ",".join(map(str, raw[i:i+32])) + ",")
    art.append("};")


emit("dash_title", [("家庭信息板", raster("家庭信息板", 112, 24, 22, 780))])
emit("dash_subtitle", [("FAMILY CALENDAR", raster("FAMILY CALENDAR", 96, 10, 10, 600))])
labels = ("年月日周一二三四五六七八九十初廿正冬腊闰"
          "今日天气晴多云阴雨雪雾雷高低体感湿度降水未来三天"
          "近期日程暂无微信同步请用更新小程序可")
cjk = "".join(sorted(set(labels)))
art.append('static const u16 dash_codes[] = {' + ",".join(str(ord(ch)) for ch in cjk) + '};')
emit("dash_labels", [(ch, raster(ch, 16, 16, 15, 530)) for ch in cjk])
emit("dash_numbers", [(ch, raster(ch, 10, 16, 16, 670)) for ch in "0123456789-"])
emit("dash_big", [(ch, raster(ch, 32, 44, 54, 710)) for ch in "0123456789-"])
emit("dash_small", [(ch, raster(ch, 8, 14, 13, 570)) for ch in "0123456789-/"])
emit("dash_percent", [("%", raster("%", 16, 14, 13, 570))])


def symbol(kind):
    # Small hand-hinted 16 px forecast icons.
    canvas = Image.new("1", (16, 16))
    pen = ImageDraw.Draw(canvas)
    if kind in (0, 1):
        cx, cy = ((7, 7) if kind == 0 else (5, 5))
        r = 4 if kind == 0 else 3
        pen.ellipse((cx-r, cy-r, cx+r, cy+r), fill=1)
        for x, y in [(1, 0), (0, 1), (1, 1), (1, -1)]:
            for sign in [1, -1]:
                d = (r + 2 if not x or not y else r) * sign
                pen.line((cx+x*d, cy+y*d, cx+x*(d+sign), cy+y*(d+sign)), fill=1)
    if kind == 5:
        for y in (2, 5, 8, 11, 14):
            x = (y % 2) * 2
            pen.line((x, y, x+12, y), fill=1)
    elif kind:
        top = 6 if kind == 1 else 4 if kind == 2 else 1
        for r, ink in [(1, 0), (0, 1)]:
            for x, y, radius in [(3, 5, 3), (8, 4, 4), (12, 5, 3)]:
                rad = radius + r
                pen.ellipse((x-rad, y+top-rad, x+rad, y+top+rad), fill=ink)
            pen.rectangle((3-r, top+5, 12+r, top+8+r), fill=ink)
        if kind == 3:
            for x in (4, 9, 14):
                pen.line((x, 11, x-2, 14), fill=1, width=2)
        elif kind == 4:
            for x in (2, 8, 14):
                pen.line((x-1, 12, x+1, 14), fill=1)
                pen.line((x+1, 12, x-1, 14), fill=1)
        elif kind == 6:
            pen.polygon([(7, 8), (11, 8), (8, 12), (10, 12), (5, 15), (6, 13), (4, 13)], fill=1)
    return canvas.tobytes()


emit("dash_icons", [(str(i), symbol(i)) for i in range(7)])


def large_symbol(kind):
    # Render the large icon separately so the curves stay smooth.
    canvas = Image.new("1", (40, 40))
    pen = ImageDraw.Draw(canvas)

    def disc(x, y, radius, ink=1):
        pen.ellipse((x-radius, y-radius, x+radius, y+radius), fill=ink)

    if kind in (0, 1):
        cx, cy, r = (19, 19, 11) if not kind else (14, 14, 8)
        disc(cx, cy, r)
        for i in range(8):
            theta = pi * i / 4
            ray = [(cx+round(a*cos(theta)), cy+round(a*sin(theta))) for a in (r+4, r+7)]
            pen.line(ray, fill=1, width=3)
            for x, y in ray:
                disc(x, y, 1)
    if kind == 5:
        for i in range(5):
            x = 3 + (i % 2) * 6
            y = 6 + i*7
            pen.line((x, y, x+27, y), fill=1, width=3)
            disc(x, y, 1)
            disc(x+27, y, 1)
    elif kind:
        top = 13 if kind == 1 else 8 if kind == 2 else 1
        left = 6 if kind == 1 else 1
        for r, ink in [(2, 0), (0, 1)]:
            disc(left+8, top+15, 8+r, ink)
            disc((left+39)//2+1, top+11, 11+r, ink)
            disc(31, top+16, 7+r, ink)
            pen.rectangle((left+8, top+15, 31, top+23+r), fill=ink)
        if kind == 3:
            for x in (12, 22, 32):
                pen.line((x, 29, x-4, 37), fill=1, width=4)
        elif kind == 4:
            for x in (7, 19, 31):
                pen.line((x, 28, x, 38), fill=1, width=2)
                pen.line((x-4, 31, x+4, 35), fill=1, width=2)
                pen.line((x-4, 35, x+4, 31), fill=1, width=2)
        elif kind == 6:
            pen.polygon([(19, 19), (28, 19), (22, 29), (27, 29), (13, 39), (17, 32), (12, 32)], fill=1)
    return canvas.tobytes()


emit("dash_conditions", [(str(i), large_symbol(i)) for i in range(7)])
degree = Image.new("1", (12, 12))
ImageDraw.Draw(degree).ellipse((0, 0, 11, 11), outline=1, width=2)
emit("dash_degree", [("degrees", degree.tobytes())])
destination.write_text("\n".join(art) + "\n", encoding="utf-8")
