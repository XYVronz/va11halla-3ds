#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
提取原版 Jill 公寓平板电脑（手机）全套像素素材：
- tablet_bg1_spr (Boss & Me 锁屏壁纸 199x260 -> 等比微裁/缩至 199x204 完美塞进 3DS 下屏平板内框)
- candado_spr (锁屏解锁锁头 32x32)
- return_spr / home_spr (平板底部返回与主页键)
- augmentedeyeicon_spr / dangeruicon_spr / mikiicon_spr / musicicon_spr / save_icon / practiceicon_spr / clockicon_spr
"""

import argparse
import os
import struct
from PIL import Image

from extract_assets import GMDataWin
from pica_tex import FMT_RGBA5551, FMT_RGBA8, save_vtex
from build_font import build_vfont

TABLET_SPRITES = [
    ("tablet_bg1_spr",        "crop_lock", FMT_RGBA5551),
    ("candado_spr",           "orig",      FMT_RGBA8),
    ("return_spr",            "orig",      FMT_RGBA8),
    ("home_spr",              "orig",      FMT_RGBA8),
    ("augmentedeyeicon_spr",  "orig",      FMT_RGBA8),
    ("ae_alert_spr",          "orig",      FMT_RGBA8),
    ("dangeruicon_spr",       "orig",      FMT_RGBA8),
    ("dange_alert_spr",       "orig",      FMT_RGBA8),
    ("mikiicon_spr",          "orig",      FMT_RGBA8),
    ("miki_alert_spr",        "orig",      FMT_RGBA8),
    ("musicicon_spr",         "orig",      FMT_RGBA8),
    ("save_icon",             "orig",      FMT_RGBA8),
    ("practiceicon_spr",      "orig",      FMT_RGBA8),
    ("clockicon_spr",         "orig",      FMT_RGBA8),
    ("addappsmall_spr",       "orig",      FMT_RGBA8),
    ("addappicon_spr",        "orig",      FMT_RGBA8),
    ("nanocamo_spr",          "orig",      FMT_RGBA8),
]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--game-dir", required=True)
    ap.add_argument("--out-dir", default="assets_out")
    args = ap.parse_args()

    gm = GMDataWin(os.path.join(args.game_dir, "data.win"))
    spr_dir = os.path.join(args.out_dir, "sprites")
    dbg_dir = os.path.join(args.out_dir, "_debug_png")
    os.makedirs(spr_dir, exist_ok=True)
    os.makedirs(dbg_dir, exist_ok=True)

    sprt_map = {}
    for ptr in gm.read_ptr_list("SPRT"):
        sprt_map[gm.read_str(struct.unpack_from("<I", gm.data, ptr)[0])] = ptr

    cnt = 0
    for sname, mode, fmt in TABLET_SPRITES:
        ptr = sprt_map.get(sname)
        if not ptr:
            print("[WARN] missing:", sname)
            continue
        tpag0 = struct.unpack_from("<I", gm.data, ptr + 60)[0]
        img = gm.crop_tpag(tpag0)
        if mode == "crop_lock":
            # 199x260 -> 缩放保留完整 Boss & Me 画面适配 199x204 内屏
            img = img.resize((199, 204), Image.LANCZOS)
        save_vtex(img, os.path.join(spr_dir, f"{sname}.vtex"), fmt=fmt)
        img.save(os.path.join(dbg_dir, f"tab_{sname}.png"))
        cnt += 1

    # 补充星期英文简写 TUE/WED/THU/FRI/SAT/SUN/MON 和“欢迎，Jill！”进字库
    extra_p = os.path.join(args.out_dir, "data", "tablet_chars.txt")
    with open(extra_p, "w", encoding="utf-8", newline="\n") as f:
        f.write("TUE WED THU FRI SAT SUN MON 欢迎，Jill！解锁平板返回主页去上班商店存款\n")

    fnt = build_vfont(
        scripts_dir=os.path.join(args.game_dir, "scripts", "chn"),
        out_path=os.path.join(args.out_dir, "font", "cn12.vfont"),
        extra_text_files=[
            os.path.join(args.out_dir, "data", "shop_items.txt"),
            os.path.join(args.out_dir, "data", "news.txt"),
            os.path.join(args.out_dir, "data", "fore_lines.txt"),
            os.path.join(args.out_dir, "data", "wishes.txt"),
            os.path.join(args.out_dir, "data", "intro_text.txt"),
            os.path.join(args.out_dir, "data", "calendar_chars.txt"),
            extra_p,
        ],
    )
    print(f"已导出 {cnt} 个原版平板 UI 精灵；字库共 {fnt['glyph_count']} 字。")


if __name__ == "__main__":
    main()
