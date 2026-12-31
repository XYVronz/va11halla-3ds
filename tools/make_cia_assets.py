#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
生成 3DS CIA 安装包专用的桌面图标 (48x48)、上屏 Banner (256x128) 与短启动音效 (WAV)
直接从用户正版游戏的 data.win 提取原版 shaker_spr / barground / logo_bg，
不依赖任何临时 _debug_png 文件。
"""

import argparse
import math
import os
import struct
import sys
import wave
from PIL import Image, ImageDraw

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, SCRIPT_DIR)


def load_from_data_win(game_dir: str):
    """直接从 data.win 提取摇酒壶、吧台背景与原版 VA-11 HALL-A Logo"""
    from extract_assets import GMDataWin

    gm = GMDataWin(os.path.join(game_dir, "data.win"))
    res = {}

    for ptr in gm.read_ptr_list("SPRT"):
        name = gm.read_str(struct.unpack_from("<I", gm.data, ptr)[0])
        if name in ("shaker_spr", "barground", "jill_spr"):
            fcnt = struct.unpack_from("<I", gm.data, ptr + 56)[0]
            if fcnt > 0:
                tp = struct.unpack_from("<I", gm.data, ptr + 60)[0]
                res[name] = gm.crop_tpag(tp)

    for ptr in gm.read_ptr_list("BGND"):
        name = gm.read_str(struct.unpack_from("<I", gm.data, ptr)[0])
        if name == "logo_bg":
            tp = struct.unpack_from("<I", gm.data, ptr + 16)[0]
            if tp:
                res["logo_bg"] = gm.crop_tpag(tp)

    return res


def make_icon(imgs: dict, dbg_dir: str, out_path: str):
    """制作 48x48 3DS 桌面图标（深紫赛博底 + 原版摇酒壶 + 霓虹边框）"""
    icon = Image.new("RGBA", (48, 48), (18, 10, 30, 255))
    draw = ImageDraw.Draw(icon)

    for y in range(48):
        r = 18 + int(y * 0.45)
        g = 10 + int(y * 0.15)
        b = 36 + int(y * 0.65)
        draw.line([(0, y), (47, y)], fill=(r, g, b, 255))

    sh = imgs.get("shaker_spr")
    if sh is None:
        shaker_p = os.path.join(dbg_dir, "shaker_spr.png")
        if os.path.exists(shaker_p):
            sh = Image.open(shaker_p).convert("RGBA")

    if sh is not None:
        sh = sh.convert("RGBA")
        bbox = sh.getbbox()
        if bbox:
            sh = sh.crop(bbox)
        sh.thumbnail((36, 36), Image.NEAREST)
        icon.alpha_composite(sh, ((48 - sh.width) // 2, (48 - sh.height) // 2))

    draw.rectangle([0, 0, 47, 47], outline=(232, 69, 156, 255), width=2)
    draw.rectangle([2, 2, 45, 45], outline=(86, 240, 255, 255), width=1)

    icon.convert("RGB").save(out_path)


def make_banner(imgs: dict, dbg_dir: str, out_path: str):
    """制作 256x128 3DS 主菜单上屏 Banner（原版吧台剪影 + 原版 VA-11 Hall-A Logo）"""
    banner = Image.new("RGBA", (256, 128), (14, 8, 26, 255))

    bg = imgs.get("barground")
    if bg is None:
        bg_p = os.path.join(dbg_dir, "barground.png")
        if os.path.exists(bg_p):
            bg = Image.open(bg_p).convert("RGBA")

    if bg is not None:
        bg = bg.convert("RGBA").crop((0, 0, 380, 190)).resize((256, 128), Image.NEAREST)
        dark = Image.new("RGBA", (256, 128), (10, 6, 20, 150))
        banner.alpha_composite(bg, (0, 0))
        banner.alpha_composite(dark, (0, 0))

    logo = imgs.get("logo_bg")
    if logo is None:
        logo_p = os.path.join(dbg_dir, "logo_bg.png")
        if os.path.exists(logo_p):
            logo = Image.open(logo_p).convert("RGBA")

    if logo is not None:
        logo = logo.convert("RGBA").copy()
        bg_rgb = logo.getpixel((0, 0))[:3]
        px = logo.load()
        lw, lh = logo.size
        for y in range(lh):
            for x in range(lw):
                r, g, b, a = px[x, y]
                if abs(r - bg_rgb[0]) <= 8 and abs(g - bg_rgb[1]) <= 8 and abs(b - bg_rgb[2]) <= 8:
                    px[x, y] = (0, 0, 0, 0)
                else:
                    if y < int(lh * 0.36):
                        px[x, y] = (86, 240, 255, 255)
                    else:
                        px[x, y] = (255, 238, 250, 255)
        bbox = logo.getbbox()
        if bbox:
            logo = logo.crop(bbox)
        logo.thumbnail((224, 90), Image.NEAREST)
        shadow = Image.new("RGBA", logo.size, (232, 69, 156, 255))
        shadow.putalpha(logo.split()[3])
        lx = (256 - logo.width) // 2
        ly = (128 - logo.height) // 2
        banner.alpha_composite(shadow, (lx + 2, ly + 2))
        banner.alpha_composite(logo, (lx, ly))

    draw = ImageDraw.Draw(banner)
    draw.rectangle([1, 1, 254, 126], outline=(232, 69, 156, 255), width=2)
    draw.rectangle([4, 4, 251, 123], outline=(86, 240, 255, 255), width=1)

    banner.save(out_path)


def make_banner_audio(out_path: str):
    """合成一段 1.5 秒柔和的赛博朋克电音琶音提示音 (22050Hz 16-bit Stereo WAV)"""
    sr = 22050
    dur = 1.5
    nframes = int(sr * dur)
    notes = [
        (0.00, 440.00),
        (0.14, 523.25),
        (0.28, 659.25),
        (0.42, 783.99),
        (0.56, 987.77),
    ]

    samples = bytearray()
    for i in range(nframes):
        t = i / sr
        val = 0.0
        for start, freq in notes:
            if t >= start:
                dt = t - start
                env = math.exp(-dt * 3.8) * min(1.0, dt * 60.0)
                s = 0.7 * math.sin(2.0 * math.pi * freq * dt) + 0.3 * math.sin(4.0 * math.pi * freq * dt)
                val += s * env * 0.28
        if t > 1.2:
            val *= max(0.0, (dur - t) / 0.3)
        iv = max(-32767, min(32767, int(val * 32767)))
        samples += struct.pack("<hh", iv, iv)

    with wave.open(out_path, "wb") as wf:
        wf.setnchannels(2)
        wf.setsampwidth(2)
        wf.setframerate(sr)
        wf.writeframes(bytes(samples))


def main():
    root = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
    ap = argparse.ArgumentParser(description="从正版游戏生成 3DS CIA 图标、Banner 与启动音效")
    ap.add_argument("--game-dir", default=None, help="正版 VA-11 HALL-A 游戏目录（含 data.win）")
    ap.add_argument("--assets-dir", default=os.path.join(root, "assets_out"))
    ap.add_argument("--meta-dir", default=os.path.join(root, "meta"))
    args = ap.parse_args()

    imgs = {}
    if args.game_dir and os.path.isfile(os.path.join(args.game_dir, "data.win")):
        imgs = load_from_data_win(args.game_dir)

    dbg_dir = os.path.join(args.assets_dir, "_debug_png")
    meta_dir = args.meta_dir
    os.makedirs(meta_dir, exist_ok=True)

    make_icon(imgs, dbg_dir, os.path.join(meta_dir, "icon.png"))
    make_banner(imgs, dbg_dir, os.path.join(meta_dir, "banner.png"))
    make_banner_audio(os.path.join(meta_dir, "banner_audio.wav"))
    print("CIA meta assets generated in:", meta_dir)


if __name__ == "__main__":
    main()
