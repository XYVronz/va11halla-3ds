#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
提取 100% 原版启动闪屏、主菜单动态图层（夜景高楼+Jill飘动4帧+镂空Logo+手套光标+加号图标）
以及点“新游戏”后的完整三幕开场过场动画精灵（jillintro_spr / moon_spr / jillmoon_spr / barintro_spr）
并按 3DS 上屏 400x240 精确比例编码为 .vtex。
"""

import argparse
import os
import struct
from PIL import Image

from extract_assets import GMDataWin
from pica_tex import FMT_RGBA5551, FMT_RGBA8, save_vtex
from build_font import build_vfont

# (sprite_name, max_frames, resize_mode, fmt)
# resize_mode: "fs" -> 400x240, "logo" -> 按 400/640 等比缩放, "orig" -> 1:1 原像素
TARGET_SPRITES = [
    # 开机闪屏
    ("sukebanlogo",      1, "fs",   FMT_RGBA5551),
    ("yslogo",           1, "fs",   FMT_RGBA5551),
    # 原版主菜单分层动画（完全对应 PC 原版 title_screen）
    ("city_backdrop",    1, "fs",   FMT_RGBA5551),
    ("city_front",       1, "fs",   FMT_RGBA8),
    ("jilltitle_spr",    4, "fs",   FMT_RGBA8),
    ("intrologo2",       1, "logo", FMT_RGBA8),
    ("intrologo",        1, "logo", FMT_RGBA8),
    ("cursor_spr",       1, "orig", FMT_RGBA8),
    ("plus_button",      1, "orig", FMT_RGBA8),
    # 原版三幕开场动画 (intro1 / intro2 / intro3)
    ("jillintro_spr",    4, "fs",   FMT_RGBA5551),
    ("moon_spr",         4, "fs",   FMT_RGBA5551),
    ("jillmoon_spr",     4, "fs",   FMT_RGBA8),
    ("jillmoon_blink_spr", 2, "fs", FMT_RGBA8),
    ("barintro_spr",     3, "fs",   FMT_RGBA5551),
]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--game-dir", required=True)
    ap.add_argument("--out-dir", default="assets_out")
    args = ap.parse_args()

    gm = GMDataWin(os.path.join(args.game_dir, "data.win"))
    spr_dir = os.path.join(args.out_dir, "sprites")
    data_dir = os.path.join(args.out_dir, "data")
    dbg_dir = os.path.join(args.out_dir, "_debug_png")
    os.makedirs(spr_dir, exist_ok=True)
    os.makedirs(data_dir, exist_ok=True)
    os.makedirs(dbg_dir, exist_ok=True)

    sprt_map = {}
    for ptr in gm.read_ptr_list("SPRT"):
        sprt_map[gm.read_str(struct.unpack_from("<I", gm.data, ptr)[0])] = ptr

    # 按 16:9 画面居中嵌入 400x240（400x225 上下各留 7~8px 黑边，完全不拉扁变形，像原版一样极简黑边！）
    def fit_16_9_to_400x240(im: Image.Image) -> Image.Image:
        scaled = im.resize((400, 225), Image.NEAREST if im.width <= 640 else Image.LANCZOS)
        canvas = Image.new("RGBA", (400, 240), (0, 0, 0, 0))
        canvas.paste(scaled, (0, 7))
        return canvas

    exported = 0
    dbg_imgs = {}
    for sname, maxf, mode, fmt in TARGET_SPRITES:
        ptr = sprt_map.get(sname)
        if not ptr:
            print(f"[WARN] 未找到精灵: {sname}")
            continue
        fcnt = min(struct.unpack_from("<I", gm.data, ptr + 56)[0], maxf)
        tpag_ptrs = struct.unpack_from(f"<{fcnt}I", gm.data, ptr + 60)
        for fi in range(fcnt):
            img = gm.crop_tpag(tpag_ptrs[fi])
            if mode == "fs":
                img = fit_16_9_to_400x240(img)
            elif mode == "logo":
                nw = max(8, int(round(img.width * (400.0 / 640.0))))
                nh = max(8, int(round(img.height * (225.0 / 360.0))))
                img = img.resize((nw, nh), Image.NEAREST)
            fname = f"{sname}.vtex" if maxf == 1 else f"{sname}_{fi}.vtex"
            save_vtex(img, os.path.join(spr_dir, fname), fmt=fmt)
            exported += 1
            if fi == 0:
                dbg_imgs[sname] = img
                img.save(os.path.join(dbg_dir, f"title_{sname}.png"))

    # 合成一张主菜单上屏预览图检查还原度
    comp = Image.new("RGBA", (400, 240), (0, 0, 0, 255))
    for layer in ("city_backdrop", "city_front", "jilltitle_spr"):
        if layer in dbg_imgs:
            comp.alpha_composite(dbg_imgs[layer], (0, 0))
    if "intrologo2" in dbg_imgs:
        lg = dbg_imgs["intrologo2"]
        comp.alpha_composite(lg, ((400 - lg.width) // 2, 118))
    comp.save(os.path.join(dbg_dir, "title_authentic_preview.png"))

    # 导出原版闪屏 + 三幕开场官中旁白全文，确保字库 100% 覆盖
    intro_txt_path = os.path.join(data_dir, "intro_text.txt")
    with open(intro_txt_path, "w", encoding="utf-8", newline="\n") as f:
        for idx in range(3770, 3783):
            s = gm.read_strg_by_index(idx)
            f.write(f"{idx}|{s}\n")
        f.write("9999|©2016 Sukeban Games - Published by Ysbryd Games\n")

    # 增量重建 cn12.vfont 以确保版权符号 © 和所有开场旁白汉字都在字库内
    fnt = build_vfont(
        scripts_dir=os.path.join(args.game_dir, "scripts", "chn"),
        out_path=os.path.join(args.out_dir, "font", "cn12.vfont"),
        extra_text_files=[
            os.path.join(data_dir, "shop_items.txt"),
            os.path.join(data_dir, "news.txt"),
            os.path.join(data_dir, "fore_lines.txt"),
            os.path.join(data_dir, "wishes.txt"),
            intro_txt_path,
        ],
    )
    print(f"已导出 {exported} 个原版闪屏/主菜单/开场动画纹理；字库共 {fnt['glyph_count']} 字。")


if __name__ == "__main__":
    main()
