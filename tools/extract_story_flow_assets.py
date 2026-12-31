#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
提取原版无缝章节推进所需的核心过场美术：
- citybase_ch2_spr / citybase_ch2_title (Chapter 2 电影片头卡)
- results_screen_spr (原版下班工资条结算背景)
- codec_bg (周日通讯日常背景)
- credits_spr_cn (640x1878 -> 400x1174 切成上下两张 400x587 .vtex 供片尾无缝滚动)
"""

import argparse
import os
import struct
from PIL import Image

from extract_assets import GMDataWin
from pica_tex import FMT_RGBA5551, FMT_RGBA8, save_vtex
from build_font import build_vfont


def fit_16_9_to_400x240(im: Image.Image) -> Image.Image:
    scaled = im.resize((400, 225), Image.LANCZOS)
    canvas = Image.new("RGBA", (400, 240), (0, 0, 0, 255))
    canvas.paste(scaled, (0, 7))
    return canvas


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--game-dir", required=True)
    ap.add_argument("--out-dir", default="assets_out")
    args = ap.parse_args()

    gm = GMDataWin(os.path.join(args.game_dir, "data.win"))
    spr_dir = os.path.join(args.out_dir, "sprites")
    data_dir = os.path.join(args.out_dir, "data")
    os.makedirs(spr_dir, exist_ok=True)
    os.makedirs(data_dir, exist_ok=True)

    sprt_map = {}
    for ptr in gm.read_ptr_list("SPRT"):
        sprt_map[gm.read_str(struct.unpack_from("<I", gm.data, ptr)[0])] = ptr

    for sname, fmt in [
        ("citybase_ch2_spr",   FMT_RGBA5551),
        ("citybase_ch2_title", FMT_RGBA8),
        ("results_screen_spr", FMT_RGBA5551),
        ("codec_bg",           FMT_RGBA5551),
    ]:
        ptr = sprt_map.get(sname)
        if not ptr:
            continue
        tpag0 = struct.unpack_from("<I", gm.data, ptr + 60)[0]
        img = fit_16_9_to_400x240(gm.crop_tpag(tpag0))
        save_vtex(img, os.path.join(spr_dir, f"{sname}.vtex"), fmt=fmt)

    # 切分 credits_spr_cn (640x1878) -> 400x1174 -> 上下两块 400x587
    if "credits_spr_cn" in sprt_map:
        ptr = sprt_map["credits_spr_cn"]
        tpag0 = struct.unpack_from("<I", gm.data, ptr + 60)[0]
        im = gm.crop_tpag(tpag0)
        nh = int(round(im.height * (400.0 / im.width)))
        scaled = im.resize((400, nh), Image.LANCZOS)
        half = nh // 2
        save_vtex(scaled.crop((0, 0, 400, half)), os.path.join(spr_dir, "credits_cn_0.vtex"), fmt=FMT_RGBA5551)
        save_vtex(scaled.crop((0, half, 400, nh)), os.path.join(spr_dir, "credits_cn_1.vtex"), fmt=FMT_RGBA5551)
        print(f"已导出官中片尾名单 credits_cn_0/1 (400x{nh})")

    # 确保所有日历星期/章节/结算汉字入库
    cal_txt = os.path.join(data_dir, "calendar_chars.txt")
    with open(cal_txt, "w", encoding="utf-8", newline="\n") as f:
        f.write(
            "星期一星期二星期三星期四星期五星期六星期日\n"
            "12月13日14日15日16日17日18日19日20日21日22日23日24日25日26日27日28日29日30日31日\n"
            "1月15日1月20日2月1日2月3日2月25日8月27日\n"
            "第一章第二章第三章序章终章霓虹之光照亮前路我依然在这里再见感谢所有的美酒\n"
            "Chapter 1: Primera Chapter 2: Segunda Chapter 3: Tercera\n"
            "中场休息后台小憩回到吧台基础薪资小费无失误全勤奖励房租结余制作人员名单\n"
            "章节回顾返回主菜单继续营业周日休息日\n"
        )

    fnt = build_vfont(
        scripts_dir=os.path.join(args.game_dir, "scripts", "chn"),
        out_path=os.path.join(args.out_dir, "font", "cn12.vfont"),
        extra_text_files=[
            os.path.join(data_dir, "shop_items.txt"),
            os.path.join(data_dir, "news.txt"),
            os.path.join(data_dir, "fore_lines.txt"),
            os.path.join(data_dir, "wishes.txt"),
            os.path.join(data_dir, "intro_text.txt"),
            cal_txt,
        ],
    )
    print(f"章节与片尾资源提取完毕！字库总字数: {fnt['glyph_count']}")


if __name__ == "__main__":
    main()
