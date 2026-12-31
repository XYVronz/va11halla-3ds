#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
原汁原味终极增补资源提取器：
1. 全部 61 篇官中《The Augmented Eye》长新闻图 (199x1000, phone_eye_0..60.vtex)
2. 全部 25 栋官中《Danger/u/》匿名论坛盖楼长帖图 (199x800, phone_dange_0..24.vtex)
3. 全部 7 篇官中《*Kira* Miki》博客长帖图 (199x575, phone_miki_0..6.vtex)
4. 完整《Model Warrior Julianne》复古横版射击小游戏原版像素精灵 + 卷轴背景 + 官中 Game Over
5. 原版 Fore 猫猫每日吐槽 (data/fore_lines.txt) + Jill 每日心愿与分心文案 (data/wishes.txt)
"""

import argparse
import os
import struct
from PIL import Image

from extract_assets import GMDataWin
from pica_tex import FMT_RGBA5551, FMT_RGBA8, save_vtex
from build_font import build_vfont


# 射击小游戏原版精灵 (name, max_frames, resize_to_400x240)
SHMUP_SPRITES = [
    ("sprplayer",      3, False),
    ("sprbullet",      2, False),
    ("sprENEMY",       1, False),
    ("enemyCHILD2spr", 1, False),
    ("enemyCHILD3spr", 1, False),
    ("enemybullet",    2, False),
    ("BOSSBULLETSPR",  2, False),
    ("sprEXPLOSION",   4, False),
    ("BOSspr",         1, False),
    ("bossgirl",       1, False),
    ("juliovercn",     1, True),
    ("dange_homepage1", 1, False),
    ("miki_homepage",  1, False),
    ("augmented_eye_base_spr", 1, False),
]

# 原版每日心愿映射: (day, shop_item_id, wish_str_idx)
DAILY_WISHES = [
    (2,  1,  4026), # 招财猫
    (4,  2,  4029), # Kira Miki 海报
    (5,  13, 4016), # 打折啤酒
    (7,  3,  4018), # 卖萌游戏海报
    (9,  5,  4014), # 破裂的达摩
    (11, 6,  4023), # Alex 手办
    (12, 10, 4013), # 小丑飓风电扇
    (14, 11, 4009), # 全息植物
    (15, 8,  4021), # Mega 圣诞树
    (17, 7,  4025), # 电影海报
    (18, 15, 4015), # 肩部按摩机
]


def extract_multi_frame_sprite(gm: GMDataWin, spr_name: str, out_dir: str, prefix: str, fmt: int = FMT_RGBA5551) -> int:
    sprt_ptrs = gm.read_ptr_list("SPRT")
    for ptr in sprt_ptrs:
        name = gm.read_str(struct.unpack_from("<I", gm.data, ptr)[0])
        if name != spr_name:
            continue
        fcnt = struct.unpack_from("<I", gm.data, ptr + 56)[0]
        tpag_ptrs = struct.unpack_from(f"<{fcnt}I", gm.data, ptr + 60)
        for fi in range(fcnt):
            img = gm.crop_tpag(tpag_ptrs[fi])
            out_p = os.path.join(out_dir, f"{prefix}_{fi}.vtex")
            save_vtex(img, out_p, fmt=fmt)
        return fcnt
    return 0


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

    print("[1/4] 导出原版官中长图：61 篇新闻 + 25 栋 Danger/u/ + 7 篇 Miki 博客 ...")
    c_eye = extract_multi_frame_sprite(gm, "augmented_eye_long_base_spr_cn", spr_dir, "phone_eye", FMT_RGBA5551)
    c_dan = extract_multi_frame_sprite(gm, "dange_thread_cn", spr_dir, "phone_dange", FMT_RGBA5551)
    c_mik = extract_multi_frame_sprite(gm, "miki_entry_cn", spr_dir, "phone_miki", FMT_RGBA5551)
    print(f"      完成: Eye={c_eye}, Danger/u/={c_dan}, Miki={c_mik}")

    print("[2/4] 导出《Model Warrior Julianne》射击小游戏全套原版精灵与视差卷轴背景 ...")
    sprt_map = {}
    for ptr in gm.read_ptr_list("SPRT"):
        sprt_map[gm.read_str(struct.unpack_from("<I", gm.data, ptr)[0])] = ptr

    shmup_cnt = 0
    for sname, maxf, to_fs in SHMUP_SPRITES:
        ptr = sprt_map.get(sname)
        if not ptr:
            continue
        fcnt = min(struct.unpack_from("<I", gm.data, ptr + 56)[0], maxf)
        tpag_ptrs = struct.unpack_from(f"<{fcnt}I", gm.data, ptr + 60)
        for fi in range(fcnt):
            img = gm.crop_tpag(tpag_ptrs[fi])
            if to_fs and img.size != (400, 240):
                img = img.resize((400, 240), Image.LANCZOS)
            fname = f"{sname}.vtex" if maxf == 1 else f"{sname}_{fi}.vtex"
            save_vtex(img, os.path.join(spr_dir, fname), fmt=FMT_RGBA5551)
            shmup_cnt += 1

    # 导出 BGND 里的视差卷轴背景 clouds, trees, trees2 (缩放到 400 宽适配上屏)
    for ptr in gm.read_ptr_list("BGND"):
        name = gm.read_str(struct.unpack_from("<I", gm.data, ptr)[0])
        if name in ("clouds", "trees", "trees2"):
            tpag_p = struct.unpack_from("<I", gm.data, ptr + 16)[0]
            if tpag_p:
                img = gm.crop_tpag(tpag_p)
                nh = max(32, int(round(img.height * (400.0 / img.width))))
                img = img.resize((400, min(240, nh)), Image.NEAREST)
                save_vtex(img, os.path.join(spr_dir, f"shmup_{name}.vtex"), fmt=FMT_RGBA5551)
                shmup_cnt += 1
    print(f"      已导出 {shmup_cnt} 个小游戏纹理文件")

    print("[3/4] 导出 Fore 每日吐槽 (24句) 与 Jill 每日心愿分心文案 ...")
    fore_path = os.path.join(data_dir, "fore_lines.txt")
    with open(fore_path, "w", encoding="utf-8", newline="\n") as f:
        for idx in range(4070, 4094):
            s = gm.read_strg_by_index(idx).replace("#", "").strip()
            if s:
                f.write(s + "\n")

    wishes_path = os.path.join(data_dir, "wishes.txt")
    with open(wishes_path, "w", encoding="utf-8", newline="\n") as f:
        for day, item_id, sidx in DAILY_WISHES:
            s = gm.read_strg_by_index(sidx).replace("|", "/").replace("#", "").strip()
            f.write(f"{day}|{item_id}|{s}\n")

    # 写入手机各频道总帧数配置
    with open(os.path.join(data_dir, "phone_counts.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write(f"{c_eye}|{c_dan}|{c_mik}\n")

    print("[4/4] 增量重建 cn12.vfont 以覆盖所有 Fore 吐槽与心愿汉字 ...")
    fnt = build_vfont(
        scripts_dir=os.path.join(args.game_dir, "scripts", "chn"),
        out_path=os.path.join(args.out_dir, "font", "cn12.vfont"),
        extra_text_files=[
            os.path.join(data_dir, "shop_items.txt"),
            os.path.join(data_dir, "news.txt"),
            fore_path,
            wishes_path,
        ],
    )
    print(f"      字库完成: {fnt['glyph_count']} 字 ({fnt['file_size']/1024:.1f} KB)")
    print("原汁原味终极增补资源全部完成！")


if __name__ == "__main__":
    main()
