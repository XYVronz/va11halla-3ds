#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
从原版 VA-11 Hall-A 的 data.win 中提取：
- 320x240 原版 1:1 像素调酒终端底框 (bar_mixer_frame.vtex)
- 原版双线按钮与瓶装饮品贴图 (resetsprite / mixsprite / slot* / rum / abs / fed / tea 等)
- 全部 24 张官方预渲染简体中文酒谱卡 (recipes_cn_1..24.vtex)
- 原版吧台电视画面 (no_signal_spr.vtex / anna_channel.vtex)
- 原版 Steam 1.2 深色水手服 Anna 及 5 套表情合成图 (annew_spr / happy / smug / sad / awayhalf)
"""

import argparse
import io
import os
import struct
import sys
from PIL import Image

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, SCRIPT_DIR)
from pica_tex import save_vtex, FMT_RGBA8, FMT_RGBA5551


def load_data_win(path: str):
    with open(path, "rb") as f:
        data = f.read()
    chunks = {}
    pos = 8
    while pos < len(data):
        cid = data[pos:pos + 4].decode("ascii", errors="ignore")
        clen = struct.unpack_from("<I", data, pos + 4)[0]
        chunks[cid] = (pos + 8, clen)
        pos += 8 + clen

    def read_str(off):
        slen = struct.unpack_from("<I", data, off - 4)[0]
        return data[off:off + slen].decode("utf-8", errors="replace")

    txtr_off, _ = chunks["TXTR"]
    txtr_cnt = struct.unpack_from("<I", data, txtr_off)[0]
    pages = []
    for i in range(txtr_cnt):
        p = struct.unpack_from("<I", data, txtr_off + 4 + i * 4)[0]
        png_off = struct.unpack_from("<I", data, p + 4)[0]
        end = data.find(b"IEND", png_off) + 8
        pages.append(Image.open(io.BytesIO(data[png_off:end])).convert("RGBA"))

    def extract_tpag(tp_ptr):
        sx, sy, sw, sh, tx, ty, bw, bh, cw, ch, sheet = struct.unpack_from(
            "<HHHHHHHHHHH", data, tp_ptr
        )
        img = Image.new("RGBA", (cw, ch), (0, 0, 0, 0))
        img.paste(pages[sheet].crop((sx, sy, sx + sw, sy + sh)), (tx, ty))
        return img

    sprites = {}
    off, _ = chunks["SPRT"]
    cnt = struct.unpack_from("<I", data, off)[0]
    for i in range(cnt):
        ptr = struct.unpack_from("<I", data, off + 4 + i * 4)[0]
        name = read_str(struct.unpack_from("<I", data, ptr)[0])
        fcnt = struct.unpack_from("<I", data, ptr + 56)[0]
        fptrs = [struct.unpack_from("<I", data, ptr + 60 + fi * 4)[0] for fi in range(fcnt)]
        sprites[name] = fptrs

    return sprites, extract_tpag


def build_bar_mixer_frame(frame_img: Image.Image, recipe_bg: Image.Image) -> Image.Image:
    """
    严格使用原版 frame_sprite (640x360) 与 recipe_bg (420x252) 的真实像素，
    1:1 拼出 320x240 的 3DS 下屏原版调酒终端底框。
    """
    canvas = Image.new("RGBA", (320, 240), (0x14, 0x10, 0x1F, 255))

    px = frame_img.load()
    cpx = canvas.load()
    for y in range(240):
        col = px[10, 6 + (y % 4)]
        for x in range(320):
            cpx[x, y] = col

    border_outer = (0x24, 0x1E, 0x34, 255)
    border_inner = (0x0C, 0x09, 0x14, 255)
    for x in range(4, 316):
        cpx[x, 0] = border_outer
        cpx[x, 239] = border_outer
    for y in range(0, 240):
        cpx[4, y] = border_outer
        cpx[315, y] = border_outer

    # 左上角：原版蓝底 CALICOMP 1.1 像素猫徽标 (x=24..94, y=2..44 -> 71x43)
    for y in range(2, 45):
        blue_col = (0x22, 0x52, 0xEE, 255) if (y % 2 == 0) else (0x1B, 0x44, 0xD4, 255)
        for x in range(24, 95):
            cpx[x, y] = blue_col
    cat_face = recipe_bg.crop((343, 10, 408, 53)).resize((50, 31), Image.BILINEAR)
    fpx = cat_face.load()
    for y in range(31):
        for x in range(50):
            r, g, b, a = fpx[x, y]
            if r > 120 and g > 140:
                cpx[34 + x, 3 + y] = (0xF5, 0xF8, 0xFF, 255)
    cal_txt = recipe_bg.crop((343, 55, 408, 63))
    tpx = cal_txt.load()
    for y in range(8):
        for x in range(65):
            r, g, b, a = tpx[x, y]
            if r > 160 and g > 160:
                cpx[27 + x, 36 + y] = (0xFF, 0xFF, 0xFF, 255)

    # 右上角：原版 Cyberpunk Bartender Action / VA-11 HALL-A 粉色标志
    for y in range(2, 45):
        for x in range(99, 296):
            cpx[x, y] = (0, 0, 0, 255)
    logo_crop = frame_img.crop((435, 34, 623, 77))
    canvas.paste(logo_crop, (103, 2))
    for x in range(99, 296):
        cpx[x, 2] = border_inner
        cpx[x, 44] = border_outer
    for y in range(2, 45):
        cpx[99, y] = border_inner
        cpx[295, y] = border_outer

    # 第二行与主 2x3 调酒网格：1:1 原版无缩放裁切粘贴
    canvas.paste(frame_img.crop((354, 93, 627, 120)), (24, 46))
    canvas.paste(frame_img.crop((354, 120, 627, 269)), (24, 73))

    # 底部极简菜单凹槽栏
    for y in range(224, 239):
        for x in range(24, 296):
            cpx[x, y] = (0, 0, 0, 255)
    for x in range(24, 296):
        cpx[x, 224] = border_outer
        cpx[x, 238] = border_outer
    for y in range(224, 239):
        cpx[24, y] = border_outer
        cpx[295, y] = border_outer

    return canvas


def main():
    ap = argparse.ArgumentParser(description="提取原版调酒终端、官方中文酒谱卡、TV 信号与新版 Anna 表情")
    ap.add_argument("--game-dir", required=True, help="正版 VA-11 HALL-A 游戏根目录（含 data.win）")
    ap.add_argument("--out-dir", default="assets_out", help="输出资源目录")
    args = ap.parse_args()

    out_spr = os.path.join(args.out_dir, "sprites")
    os.makedirs(out_spr, exist_ok=True)

    data_win = os.path.join(args.game_dir, "data.win")
    sprites, extract_tpag = load_data_win(data_win)

    # 1. 320x240 原版调酒终端底框
    frame_img = extract_tpag(sprites["frame_sprite"][0])
    recipe_bg = extract_tpag(sprites["recipe_bg"][0])
    mixer_frame = build_bar_mixer_frame(frame_img, recipe_bg)
    save_vtex(mixer_frame, os.path.join(out_spr, "bar_mixer_frame.vtex"), FMT_RGBA8)

    # 2. 原版按钮、瓶装饮品、吧台电视画面
    single_sprites = [
        "resetsprite", "resetsprite_hover",
        "mixspriteno", "mixspriteno_hover",
        "mixspriteyes", "mixspriteyes_hover",
        "slotsprite", "slotsprite_hover",
        "slotdone", "slotdone_hover",
        "slotout", "slotoff",
        "icesprite", "agesprite",
        "rum_spr", "abs_spr", "fed_spr", "tea_spr",
        "exdrink_button_spr", "exdrink_button_selected",
        "recipe_introcn", "cursor_spr",
        "no_signal_spr", "anna_channel",
    ]
    for name in single_sprites:
        if name not in sprites or not sprites[name]:
            continue
        img = extract_tpag(sprites[name][0])
        fmt = FMT_RGBA8 if (img.width <= 128 and img.height <= 128) else FMT_RGBA5551
        save_vtex(img, os.path.join(out_spr, f"{name}.vtex"), fmt)

    # 3. 全部 24 张官方中文酒谱卡 (recipes_cn_1..24)
    rcn_ptrs = sprites.get("recipes_cn", [])
    for idx in range(1, len(rcn_ptrs)):
        img = extract_tpag(rcn_ptrs[idx])
        save_vtex(img, os.path.join(out_spr, f"recipes_cn_{idx}.vtex"), FMT_RGBA5551)

    # 4. Steam 1.2 深色水手服 Anna + 5 套表情合成 (精确偏移 (37, 37))
    if "annew_spr" in sprites and sprites["annew_spr"]:
        base = extract_tpag(sprites["annew_spr"][0])
        face_ptrs = sprites.get("annew_faces", [])
        names = ["annew_spr", "annew_happy", "annew_smug", "annew_sad", "annew_awayhalf"]
        for idx, nm in enumerate(names):
            comp = base.copy()
            if idx < len(face_ptrs):
                fr = extract_tpag(face_ptrs[idx])
                comp.paste(fr, (37, 37), fr)
            save_vtex(comp, os.path.join(out_spr, f"{nm}.vtex"), FMT_RGBA8)

    print(f"[extract_bar_ui] 完成：调酒底框 + {len(single_sprites)} UI贴图 + {max(0, len(rcn_ptrs)-1)} 中文酒谱卡 + 5 新版Anna表情")


if __name__ == "__main__":
    main()
