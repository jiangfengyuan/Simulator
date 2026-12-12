#!/usr/bin/env python3
import math
import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "assets")
SOURCE = os.path.join(OUT, "source")
runtime_only = "--runtime-only" in sys.argv
os.makedirs(SOURCE, exist_ok=True)

class Art:
    def __init__(self, width, height, background=(0, 0, 0, 0)):
        self.width = width
        self.height = height
        self.pixels = bytearray(width * height * 4)
        self.shapes = []
        if background[3]:
            self.rect(0, 0, width, height, background)

    def fill(self, x, y, color):
        if not (0 <= x < self.width and 0 <= y < self.height):
            return
        i = (y * self.width + x) * 4
        r, g, b, a = color
        if a == 255:
            self.pixels[i:i + 4] = bytes((r, g, b, 255))
            return
        old = self.pixels[i:i + 4]
        alpha = a / 255.0
        self.pixels[i:i + 4] = bytes((int(r * alpha + old[j] * (1 - alpha)) for j in range(3))) + b'\xff'

    def rect(self, x, y, w, h, color, rx=0):
        self.shapes.append(("rect", (x, y, w, h, rx), color))
        for yy in range(max(0, int(y)), min(self.height, int(y + h))):
            for xx in range(max(0, int(x)), min(self.width, int(x + w))):
                if rx:
                    cx = min(abs(xx - (x + rx)), abs(xx - (x + w - rx - 1)))
                    cy = min(abs(yy - (y + rx)), abs(yy - (y + h - rx - 1)))
                    if xx < x + rx or xx >= x + w - rx:
                        if yy < y + rx or yy >= y + h - rx:
                            if (cx - rx) ** 2 + (cy - rx) ** 2 > rx ** 2:
                                continue
                self.fill(xx, yy, color)

    def polygon(self, points, color):
        self.shapes.append(("polygon", points, color))
        min_y = max(0, int(min(p[1] for p in points)))
        max_y = min(self.height - 1, int(max(p[1] for p in points)))
        for y in range(min_y, max_y + 1):
            nodes = []
            j = len(points) - 1
            for i in range(len(points)):
                xi, yi = points[i]
                xj, yj = points[j]
                if (yi < y <= yj) or (yj < y <= yi):
                    nodes.append(int(xi + (y - yi) / (yj - yi) * (xj - xi)))
                j = i
            nodes.sort()
            for i in range(0, len(nodes), 2):
                if i + 1 < len(nodes):
                    for x in range(max(0, nodes[i]), min(self.width, nodes[i + 1] + 1)):
                        self.fill(x, y, color)

    def line(self, points, color, width=2):
        self.shapes.append(("polyline", points, color, width))
        for a, b in zip(points, points[1:]):
            x1, y1 = a
            x2, y2 = b
            steps = max(1, int(max(abs(x2 - x1), abs(y2 - y1))))
            for i in range(steps + 1):
                x = int(x1 + (x2 - x1) * i / steps)
                y = int(y1 + (y2 - y1) * i / steps)
                self.rect(x - width // 2, y - width // 2, width, width, color)
                self.shapes.pop()

    def circle(self, cx, cy, radius, color):
        self.shapes.append(("circle", (cx, cy, radius), color))
        for y in range(max(0, cy - radius), min(self.height, cy + radius + 1)):
            for x in range(max(0, cx - radius), min(self.width, cx + radius + 1)):
                if (x - cx) ** 2 + (y - cy) ** 2 <= radius ** 2:
                    self.fill(x, y, color)

    def svg(self, path):
        if runtime_only:
            return
        def color(c):
            return "#%02x%02x%02x" % c[:3], c[3] / 255.0
        parts = ['<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d">' % (self.width, self.height, self.width, self.height),
                 '<!-- Original editable vector source. No business values or text are baked into this artwork. -->']
        for shape in self.shapes:
            kind, data, c = shape[:3]
            fill, opacity = color(c)
            if kind == "rect":
                x, y, w, h, rx = data
                parts.append('<rect x="%s" y="%s" width="%s" height="%s" rx="%s" fill="%s" fill-opacity="%.3f"/>' % (x, y, w, h, rx, fill, opacity))
            elif kind == "polygon":
                parts.append('<polygon points="%s" fill="%s" fill-opacity="%.3f"/>' % (" ".join("%s,%s" % p for p in data), fill, opacity))
            elif kind == "circle":
                parts.append('<circle cx="%s" cy="%s" r="%s" fill="%s" fill-opacity="%.3f"/>' % (*data, fill, opacity))
            elif kind == "polyline":
                parts.append('<polyline points="%s" fill="none" stroke="%s" stroke-opacity="%.3f" stroke-width="%s" stroke-linecap="round" stroke-linejoin="round"/>' % (" ".join("%s,%s" % p for p in data), fill, opacity, shape[3]))
        parts.append('</svg>')
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write("\n".join(parts))

    def bmp(self, path, chroma=False):
        row_size = (self.width * 3 + 3) & ~3
        data = bytearray()
        for y in range(self.height - 1, -1, -1):
            row = bytearray()
            for x in range(self.width):
                i = (y * self.width + x) * 4
                r, g, b, a = self.pixels[i:i + 4]
                if chroma and a == 0:
                    r, g, b = 255, 0, 255
                row.extend((b, g, r))
            row.extend(b'\0' * (row_size - len(row)))
            data.extend(row)
        header = struct.pack('<2sIHHI', b'BM', 54 + len(data), 0, 0, 54)
        info = struct.pack('<IIIHHIIIIII', 40, self.width, self.height, 1, 24, 0, len(data), 2835, 2835, 0, 0)
        with open(path, 'wb') as f:
            f.write(header + info + data)

NAVY = (33, 51, 71, 255)
TEAL = (27, 145, 137, 255)
GOLD = (226, 166, 67, 255)
PAPER = (247, 244, 236, 255)
WHITE = (255, 255, 255, 255)
BLUE = (83, 129, 173, 255)
GREEN = (91, 151, 105, 255)
RED = (195, 86, 72, 255)
SHADOW = (42, 54, 66, 40)

IDS = ["agriculture", "mining", "manufacturing", "energy", "environment", "construction", "wholesale", "retail", "logistics", "food", "hospitality", "software", "telecom", "finance", "property", "rental", "research", "personal", "education", "health", "media", "sport"]

def icon(index):
    a = Art(64, 64)
    dark, accent = NAVY, (TEAL, GOLD, BLUE, GREEN)[index % 4]
    if index == 0:
        a.line([(32, 49), (32, 22)], dark, 4); a.polygon([(30, 29), (14, 16), (14, 31), (30, 38)], accent); a.polygon([(34, 24), (49, 12), (50, 28), (34, 35)], GREEN)
    elif index == 1:
        a.polygon([(8, 47), (25, 15), (39, 47)], dark); a.polygon([(26, 47), (44, 23), (57, 47)], accent); a.rect(9, 48, 47, 5, GOLD)
    elif index == 2:
        a.rect(9, 28, 46, 25, dark); a.polygon([(9, 29), (20, 20), (20, 29), (33, 20), (33, 29)], accent); a.rect(40, 11, 9, 22, dark); a.rect(16, 37, 8, 16, GOLD)
    elif index == 3:
        a.polygon([(34, 5), (13, 35), (29, 35), (23, 59), (52, 25), (35, 25)], GOLD); a.circle(32, 32, 27, (*accent[:3], 35))
    elif index == 4:
        a.polygon([(32, 6), (15, 31), (12, 42), (17, 53), (29, 58), (43, 55), (52, 44), (49, 32)], BLUE); a.polygon([(23, 45), (32, 27), (39, 47)], WHITE)
    elif index == 5:
        a.line([(12, 53), (51, 53)], dark, 4); a.line([(18, 51), (18, 12), (48, 12)], dark, 4); a.line([(18, 12), (39, 26)], accent, 3); a.line([(44, 12), (44, 36)], GOLD, 3); a.rect(38, 36, 12, 9, GOLD)
    elif index == 6:
        for x, y, c in [(10, 31, dark), (31, 31, accent), (20, 10, GOLD)]:
            a.polygon([(x, y + 8), (x + 11, y + 3), (x + 22, y + 8), (x + 11, y + 14)], c); a.rect(x, y + 8, 22, 17, c)
    elif index == 7:
        a.rect(10, 25, 44, 29, dark); a.polygon([(7, 25), (13, 10), (51, 10), (57, 25)], accent); a.rect(17, 34, 13, 20, PAPER); a.rect(37, 34, 10, 9, GOLD)
    elif index == 8:
        a.rect(6, 19, 34, 25, accent); a.polygon([(40, 27), (51, 27), (58, 37), (58, 44), (40, 44)], dark); a.circle(18, 48, 7, dark); a.circle(48, 48, 7, dark); a.circle(18, 48, 3, PAPER); a.circle(48, 48, 3, PAPER)
    elif index == 9:
        a.polygon([(10, 26), (54, 26), (49, 48), (16, 48)], accent); a.line([(17, 20), (22, 8)], dark, 3); a.line([(30, 20), (34, 6)], dark, 3); a.line([(43, 20), (48, 9)], dark, 3); a.rect(17, 51, 32, 4, GOLD)
    elif index == 10:
        a.rect(8, 17, 48, 35, dark); a.rect(12, 12, 19, 12, accent); a.rect(12, 29, 40, 18, PAPER); a.rect(9, 51, 46, 5, GOLD)
    elif index == 11:
        a.rect(7, 10, 50, 43, dark, 5); a.line([(20, 23), (12, 31), (20, 39)], accent, 4); a.line([(43, 23), (51, 31), (43, 39)], GOLD, 4); a.line([(35, 18), (28, 45)], WHITE, 3)
    elif index == 12:
        a.circle(32, 42, 7, accent); a.line([(32, 42), (32, 55)], dark, 4); a.line([(15, 30), (7, 22)], dark, 3); a.line([(49, 30), (57, 22)], dark, 3); a.line([(23, 19), (19, 9)], accent, 3); a.line([(41, 19), (45, 9)], accent, 3); a.circle(32, 42, 20, (*GOLD[:3], 35))
    elif index == 13:
        a.circle(32, 32, 24, GOLD); a.circle(32, 32, 18, PAPER); a.line([(32, 18), (32, 46)], dark, 4); a.line([(24, 24), (40, 24)], dark, 3); a.line([(24, 40), (40, 40)], dark, 3)
    elif index == 14:
        a.polygon([(7, 29), (32, 9), (57, 29)], accent); a.rect(13, 29, 38, 26, dark); a.rect(27, 38, 11, 17, GOLD); a.rect(18, 34, 7, 7, PAPER)
    elif index == 15:
        a.circle(22, 24, 12, GOLD); a.circle(22, 24, 5, PAPER); a.line([(30, 33), (52, 54)], dark, 7); a.line([(42, 44), (49, 37)], dark, 5); a.line([(48, 50), (55, 43)], dark, 5)
    elif index == 16:
        a.polygon([(25, 8), (39, 8), (39, 27), (53, 48), (47, 56), (17, 56), (11, 48), (25, 27)], accent); a.rect(24, 8, 17, 5, dark); a.polygon([(20, 41), (44, 41), (49, 49), (45, 52), (19, 52), (15, 48)], GOLD)
    elif index == 17:
        a.line([(14, 15), (50, 51)], dark, 9); a.circle(16, 16, 10, accent); a.polygon([(39, 44), (55, 40), (51, 56)], GOLD)
    elif index == 18:
        a.polygon([(7, 15), (28, 19), (28, 52), (7, 47)], accent); a.polygon([(57, 15), (36, 19), (36, 52), (57, 47)], dark); a.line([(32, 20), (32, 53)], GOLD, 3)
    elif index == 19:
        a.circle(32, 32, 25, accent); a.rect(27, 15, 10, 34, WHITE, 2); a.rect(15, 27, 34, 10, WHITE, 2)
    elif index == 20:
        a.rect(7, 16, 50, 34, dark, 3); a.polygon([(25, 23), (25, 43), (43, 33)], GOLD); a.rect(12, 10, 40, 8, accent); a.line([(15, 10), (23, 18)], PAPER, 3); a.line([(30, 10), (38, 18)], PAPER, 3)
    else:
        a.polygon([(16, 10), (48, 10), (45, 32), (32, 43), (19, 32)], GOLD); a.rect(28, 41, 8, 10, dark); a.rect(18, 50, 28, 6, dark); a.line([(16, 15), (7, 15), (10, 29), (21, 33)], accent, 3); a.line([(48, 15), (57, 15), (54, 29), (43, 33)], accent, 3)
    return a

atlas = Art(64 * 11, 64 * 2)
for i, sector in enumerate(IDS):
    item = icon(i)
    item.svg(os.path.join(SOURCE, "icon-%02d-%s.svg" % (i + 1, sector)))
    item.bmp(os.path.join(OUT, "icon-%02d-%s.bmp" % (i + 1, sector)), chroma=True)
    for y in range(64):
        for x in range(64):
            source = (y * 64 + x) * 4
            target = (((i // 11) * 64 + y) * atlas.width + (i % 11) * 64 + x) * 4
            atlas.pixels[target:target + 4] = item.pixels[source:source + 4]
atlas.shapes = []
atlas.svg(os.path.join(SOURCE, "industry-atlas.svg"))
atlas.bmp(os.path.join(OUT, "industry-atlas.bmp"), chroma=True)

def base_scene(name, group=False):
    a = Art(1280, 720, (232, 235, 231, 255) if not group else (218, 225, 226, 255))
    a.rect(0, 0, 1280, 410, (239, 241, 236, 255) if not group else (39, 57, 67, 255))
    a.rect(0, 410, 1280, 310, (191, 181, 161, 255) if not group else (94, 102, 101, 255))
    a.polygon([(0, 410), (1280, 335), (1280, 480), (0, 560)], (255, 255, 255, 25))
    a.rect(50, 55, 260, 285, (179, 211, 220, 255), 4)
    a.rect(65, 70, 230, 255, (202, 227, 231, 255))
    a.rect(175, 65, 10, 265, PAPER); a.rect(60, 190, 240, 10, PAPER)
    a.polygon([(65, 325), (295, 325), (690, 650), (310, 650)], (255, 244, 196, 42))
    a.rect(350, 85, 260, 16, (168, 176, 166, 255) if not group else (95, 125, 126, 255))
    a.rect(370, 101, 12, 115, NAVY); a.rect(560, 101, 12, 115, NAVY)
    a.rect(389, 120, 55, 65, GOLD); a.rect(458, 104, 75, 81, TEAL)
    a.circle(1135, 160, 45, GREEN); a.polygon([(1110, 180), (1160, 180), (1150, 260), (1120, 260)], GOLD)
    a.polygon([(240, 345), (1020, 315), (1190, 625), (110, 655)], SHADOW)
    a.polygon([(220, 320), (1020, 295), (1160, 585), (105, 610)], (167, 127, 86, 255) if not group else (92, 75, 61, 255))
    a.polygon([(105, 610), (1160, 585), (1160, 620), (110, 648)], (111, 83, 59, 255) if not group else (58, 50, 45, 255))
    a.polygon([(380, 365), (850, 352), (915, 555), (345, 572)], PAPER)
    a.polygon([(392, 382), (835, 370), (883, 533), (365, 548)], (255, 253, 247, 255))
    a.polygon([(150, 350), (310, 344), (342, 473), (155, 480)], GOLD)
    a.polygon([(166, 337), (291, 332), (306, 354), (169, 359)], (241, 193, 92, 255))
    a.polygon([(936, 360), (1065, 356), (1100, 470), (956, 478)], (128, 144, 150, 255))
    a.polygon([(947, 371), (1052, 368), (1075, 449), (962, 454)], (219, 224, 219, 255))
    for y in range(385, 440, 14): a.line([(965, y), (1045, y - 2)], (146, 158, 158, 255), 2)
    a.polygon([(900, 180), (1110, 176), (1110, 310), (900, 315)], NAVY)
    a.rect(915, 193, 180, 99, (63, 105, 119, 255) if not group else (40, 119, 113, 255))
    a.rect(988, 313, 25, 54, NAVY); a.polygon([(945, 367), (1065, 365), (1080, 378), (930, 381)], NAVY)
    for i in range(4): a.rect(923 + i * 39, 257 - i * 12, 25, 22 + i * 12, (105, 184, 173, 255))
    a.rect(40, 675, 1200, 2, (255, 255, 255, 50))
    a.svg(os.path.join(SOURCE, name + ".svg")); a.bmp(os.path.join(OUT, name + ".bmp"))

base_scene("office-startup")
base_scene("office-group", True)

def illustration(kind):
    a = Art(640, 360, (232, 238, 235, 255))
    a.rect(0, 0, 640, 220, (239, 242, 235, 255)); a.rect(0, 220, 640, 140, (185, 192, 178, 255))
    a.rect(24, 28, 145, 120, (190, 220, 225, 255)); a.rect(92, 28, 7, 120, PAPER)
    a.polygon([(24, 148), (169, 148), (390, 342), (195, 342)], (255, 244, 195, 45))
    if kind == "retail-stockroom":
        for x in (215, 385):
            a.rect(x, 72, 135, 15, NAVY); a.rect(x + 5, 87, 8, 170, NAVY); a.rect(x + 122, 87, 8, 170, NAVY)
            for y in (120, 177, 234): a.rect(x, y, 135, 10, NAVY)
            for row, y in enumerate((91, 148, 205)):
                for col in range(3): a.rect(x + 18 + col * 36, y, 28, 28, (GOLD, TEAL, BLUE)[(row + col) % 3])
        a.polygon([(80, 234), (268, 222), (320, 302), (104, 315)], (149, 113, 77, 255))
        for x, y in ((387, 271), (459, 277), (425, 238)):
            a.rect(x, y, 63, 45, GOLD); a.polygon([(x, y), (x + 20, y - 12), (x + 81, y - 12), (x + 63, y)], (238, 193, 113, 255)); a.line([(x + 31, y), (x + 31, y + 44)], PAPER, 4)
    elif kind == "manufacturing-workshop":
        a.rect(205, 75, 280, 105, (107, 132, 137, 255), 8); a.rect(225, 94, 100, 62, NAVY); a.circle(276, 125, 23, GOLD)
        a.rect(355, 98, 100, 15, TEAL); a.rect(355, 127, 75, 12, PAPER); a.rect(232, 180, 22, 90, NAVY); a.rect(438, 180, 22, 90, NAVY)
        a.polygon([(58, 252), (510, 224), (572, 278), (90, 314)], NAVY)
        for x in range(105, 510, 78):
            a.polygon([(x, 246), (x + 49, 242), (x + 65, 264), (x + 14, 270)], GOLD)
        a.rect(515, 67, 80, 128, PAPER); a.line([(530, 94), (578, 94)], TEAL, 7); a.line([(530, 120), (578, 120)], GOLD, 7); a.line([(530, 146), (578, 146)], BLUE, 7)
    else:
        a.polygon([(72, 210), (510, 190), (580, 290), (100, 320)], (155, 118, 80, 255))
        for x, y in ((145, 183), (315, 176)):
            a.rect(x, y - 82, 128, 82, NAVY, 5); a.rect(x + 10, y - 71, 108, 57, (54, 105, 119, 255)); a.line([(x + 22, y - 54), (x + 83, y - 54)], TEAL, 4); a.line([(x + 22, y - 39), (x + 98, y - 39)], GOLD, 4)
            a.circle(x + 60, y + 45, 24, BLUE); a.rect(x + 35, y + 66, 55, 45, NAVY, 12)
        a.rect(500, 42, 105, 135, PAPER); a.rect(513, 56, 78, 20, TEAL); a.rect(513, 88, 58, 20, GOLD); a.rect(513, 120, 78, 20, BLUE)
    a.svg(os.path.join(SOURCE, kind + ".svg")); a.bmp(os.path.join(OUT, kind + ".bmp"))

for name in ("retail-stockroom", "manufacturing-workshop", "software-project"):
    illustration(name)

manifest = """frontend art assets\n===================\nOriginal work created for Simulator; no external artwork or baked business values.\nEditable sources: assets/source/*.svg. Runtime textures: assets/*.bmp.\nExport: python frontend/tools/make_art.py (Python standard library only).\nIndustry atlas: 704x128, 11 columns x 2 rows, 64x64 cells; magenta is keyed transparent at load.\nIndividual icons: 64x64, same transparent color key; do not bake labels into icons.\nOffice scenes: 1280x720, opaque 24-bit BMP, scale to the content area; all labels are program text.\nIllustrations: 640x360, opaque 24-bit BMP, consistent light from upper-left; no numeric business data.\nScaling: nearest-neighbor for icons at integer sizes, linear scaling for scene illustrations.\nFont: Noto Sans CJK SC Regular OTF, SIL Open Font License 1.1; see NotoSansSC-OFL.txt.\n"""
if not runtime_only:
    with open(os.path.join(OUT, "MANIFEST.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write(manifest)
print("Generated 22 icons, 2 offices and 3 illustrations in", OUT)
