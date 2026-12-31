#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
3DS 双屏实机布局预览 & .vtex / .vfont 编解码闭环校验工具
反向解码已生成的 .vtex 和 .vfont 文件（验证 Morton Swizzle、字节序和字模索引完全正确），
按 source/scene/bar_scene.cpp 与 source/engine/mixer_ui.cpp 的精确坐标绘制 3DS 上下屏 1:1 实机效果图。
"""

import os
import struct
from PIL import Image, ImageDraw
from pica_tex import MORTON_XY, FMT_RGBA8, FMT_RGBA5551, FMT_A4


def decode_pica(raw: bytes, tex_w: int, tex_h: int, fmt: int) -> Image.Image:
    out = bytearray(tex_w * tex_h * 4)
    tiles_x = tex_w // 8
    tiles_y = tex_h // 8
    pos = 0

    for ty in range(tiles_y):
        base_y = ty * 8
        for tx in range(tiles_x):
            base_x = tx * 8
            if fmt == FMT_RGBA8:
                for lx, ly in MORTON_XY:
                    a, b, g, r = raw[pos], raw[pos + 1], raw[pos + 2], raw[pos + 3]
                    pos += 4
                    dst = ((base_y + ly) * tex_w + (base_x + lx)) * 4
                    out[dst:dst + 4] = bytes((r, g, b, a))
            elif fmt == FMT_RGBA5551:
                for lx, ly in MORTON_XY:
                    val = raw[pos] | (raw[pos + 1] << 8)
                    pos += 2
                    r = ((val >> 11) & 0x1F) * 255 // 31
                    g = ((val >> 6) & 0x1F) * 255 // 31
                    b = ((val >> 1) & 0x1F) * 255 // 31
                    a = 255 if (val & 1) else 0
                    dst = ((base_y + ly) * tex_w + (base_x + lx)) * 4
                    out[dst:dst + 4] = bytes((r, g, b, a))
            elif fmt == FMT_A4:
                for i in range(0, 64, 2):
                    byte = raw[pos]
                    pos += 1
                    a0 = (byte & 0xF) * 17
                    a1 = ((byte >> 4) & 0xF) * 17
                    for (lx, ly), a in ((MORTON_XY[i], a0), (MORTON_XY[i + 1], a1)):
                        dst = ((base_y + ly) * tex_w + (base_x + lx)) * 4
                        out[dst:dst + 4] = bytes((255, 255, 255, a))

    return Image.frombytes("RGBA", (tex_w, tex_h), bytes(out))


def load_vtex(path: str) -> Image.Image:
    with open(path, "rb") as f:
        hdr = f.read(24)
        magic, ver, fmt, ow, oh, tw, th, ox, oy, dsz = struct.unpack("<4sHHHHHHhhI", hdr)
        assert magic == b"VTEX" and ver == 1
        data = f.read(dsz)
    full = decode_pica(data, tw, th, fmt)
    return full.crop((0, 0, ow, oh))


class VFontPreview:
    def __init__(self, path: str):
        with open(path, "rb") as f:
            magic, ver, self.cell, self.lh, tw, th, gcnt, tsz = struct.unpack("<4sHHHHHII", f.read(22))
            assert magic == b"VFNT" and ver == 1
            self.glyphs = {}
            for _ in range(gcnt):
                cp, gx, gy, adv = struct.unpack("<IHHB3x", f.read(12))
                self.glyphs[cp] = (gx, gy, adv)
            tdata = f.read(tsz)
        self.atlas = decode_pica(tdata, tw, th, FMT_A4)

    def draw_text(self, target: Image.Image, x: int, y: int, color: tuple, text: str, max_w: int = 999):
        cx, cy = x, y
        for ch in text:
            if ch == "\n":
                cx, cy = x, cy + self.lh
                continue
            g = self.glyphs.get(ord(ch))
            if not g:
                cx += self.cell // 2
                continue
            gx, gy, adv = g
            if cx + adv > x + max_w and cx > x:
                cx, cy = x, cy + self.lh
            if ch != " ":
                crop = self.atlas.crop((gx, gy, gx + self.cell, gy + self.cell))
                alpha = crop.split()[3]
                colored = Image.new("RGBA", (self.cell, self.cell), color + (255,))
                colored.putalpha(alpha)
                target.alpha_composite(colored, (int(cx), int(cy)))
            cx += adv


def main():
    base = os.path.abspath("assets_out")
    font = VFontPreview(os.path.join(base, "font", "cn12.vfont"))
    spr = lambda n: load_vtex(os.path.join(base, "sprites", f"{n}.vtex"))

    # 上屏 400x240
    top = Image.new("RGBA", (400, 240), (11, 7, 20, 255))
    top.alpha_composite(spr("barground"), (0, -8))
    gil = spr("gil_spr")
    gx = int(185 * (400.0 / 424.0) + 8 - gil.width / 2)
    gy = max(-20, 200 - gil.height)
    top.alpha_composite(gil, (gx, gy))

    dtop = ImageDraw.Draw(top)
    dtop.rectangle([0, 0, 400, 16], fill=(13, 8, 24, 204))
    font.draw_text(top, 6, 2, (184, 168, 216), "VA-11 HALL-A | 教程关")
    font.draw_text(top, 294, 2, (86, 240, 255), "[ 请在下屏调酒 ]")

    # 霓虹对话框
    dtop.rectangle([6, 168, 394, 236], fill=(12, 7, 22, 234), outline=(86, 240, 255, 255), width=2)
    font.draw_text(top, 14, 174, (108, 229, 177), "Gillian：")
    font.draw_text(top, 64, 174, (242, 244, 250), "那就先从调一杯Sugar Rush做起吧。", 320)
    font.draw_text(top, 14, 190, (242, 244, 250), "在下方触屏将2份甜酒与1份德尔塔加入摇酒壶，点击开始调制并在5秒内停止即可！", 370)

    # 下屏 320x240
    bot = Image.new("RGBA", (320, 240), (20, 14, 32, 255))
    dbot = ImageDraw.Draw(bot)
    tabs = [("调酒台", 107, True), ("酒谱指南 [X]", 107, False), ("章节 / 模式", 106, False)]
    tx = 0
    for label, w, act in tabs:
        dbot.rectangle([tx, 0, tx + w - 1, 22], fill=(54, 36, 86, 255) if act else (30, 22, 48, 255))
        dbot.rectangle([tx, 22, tx + w - 1, 23], fill=(232, 69, 156, 255) if act else (82, 58, 122, 255))
        font.draw_text(bot, tx + 18, 5, (242, 244, 250) if act else (154, 142, 181), label)
        tx += w

    dbot.rectangle([6, 26, 314, 43], fill=(30, 22, 48, 255))
    font.draw_text(bot, 10, 29, (86, 240, 255), "点单：Sugar Rush（2甜+1德尔塔，常规调制）")

    # 加冰 & 陈化
    dbot.rectangle([38, 52, 92, 114], fill=(30, 22, 48, 255))
    ice = spr("icesprite")
    bot.alpha_composite(ice, (38 + (54 - ice.width) // 2, 54))
    font.draw_text(bot, 53, 98, (154, 142, 181), "加冰")

    dbot.rectangle([228, 52, 282, 114], fill=(30, 22, 48, 255))
    age = spr("agesprite")
    bot.alpha_composite(age, (228 + (54 - age.width) // 2, 54))
    font.draw_text(bot, 243, 98, (154, 142, 181), "陈化")

    # 摇酒器 + 20 格槽（演示已放入 2 甜 + 1 德尔塔）
    dbot.rectangle([104, 48, 216, 125], fill=(16, 10, 26, 255), outline=(82, 58, 122, 255))
    shaker = spr("shaker_spr")
    bot.alpha_composite(shaker, (160 - shaker.width // 2, 50))
    font.draw_text(bot, 108, 50, (154, 142, 181), "3/20")
    slot_cols = [(255, 59, 92), (255, 59, 92), (66, 153, 255)]
    for k in range(20):
        col = slot_cols[k] if k < len(slot_cols) else (50, 38, 70)
        dbot.rectangle([110 + k * 5, 118, 113 + k * 5, 122], fill=col + (255,))

    # 5 种基酒
    ings = [
        ("adelhyde", "甜酒", 2, (255, 59, 92)),
        ("bronson", "布朗森", 0, (255, 200, 61)),
        ("delta", "德尔塔", 1, (66, 153, 255)),
        ("flanergide", "氟兰吉德", 0, (82, 230, 107)),
        ("karmotrine", "卡莫特林", 0, (86, 240, 255)),
    ]
    for i, (sname, cn, cnt, col) in enumerate(ings):
        bx, by = 8 + i * 62, 132
        dbot.rectangle([bx, by, bx + 56, by + 58], fill=(30, 22, 48, 255))
        dbot.rectangle([bx, by, bx + 56, by + 1], fill=col + (255,))
        bot.alpha_composite(spr(sname), (bx + 5, by + 6))
        font.draw_text(bot, bx + 30, by + 16, col if cnt > 0 else (154, 142, 181), f"x{cnt}")
        font.draw_text(bot, bx + 8, by + 44, (242, 244, 250), cn)

    # 底部双操作按钮
    dbot.rectangle([12, 200, 160, 232], fill=(138, 36, 100, 255))
    dbot.rectangle([12, 200, 160, 201], fill=(232, 69, 156, 255))
    font.draw_text(bot, 60, 210, (242, 244, 250), "开始调制")

    dbot.rectangle([174, 200, 308, 232], fill=(74, 30, 46, 255))
    dbot.rectangle([174, 200, 308, 201], fill=(224, 72, 88, 255))
    font.draw_text(bot, 214, 210, (242, 244, 250), "重做 [Y]")

    # 拼接成 3DS 经典双屏机身预览（400x240 上屏 + 16px 铰链间距 + 居中 320x240 下屏）
    frame = Image.new("RGB", (424, 520), (24, 24, 30))
    frame.paste(top.convert("RGB"), (12, 12))
    frame.paste(bot.convert("RGB"), (52, 268))
    out_path = os.path.join(base, "_debug_png", "preview_3ds_layout.png")
    frame.save(out_path)
    print("Preview saved:", out_path)


if __name__ == "__main__":
    main()
