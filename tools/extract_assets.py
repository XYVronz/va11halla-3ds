#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
VA-11 Hall-A 3DS 完整移植版全量原版资源提取流水线
================================================
只读解析玩家正版 Steam 安装目录，一键生成完整游戏所需的全部 3DS 原生资产：
1. 标题界面、Jill 公寓房间与 19 件家具叠层、商店、中场休息、Mini-CG、全部 6 大结局 CG (.vtex)
2. 全部 37 位主线角色 + 柯基犬序章客人完整立绘/表情/眨眼/口型 + 全 26 种酒杯 + 原版 UI (.vtex)
3. 全部官方中文剧本（教程 + Day 1~19 + Anna 线 + 6 个后日谈 + 摸鱼彩蛋 + DLC 1.2 序章 4 篇）+ .flow
4. 原版官中商店目录 (data/shop_items.txt) + 原版官中每日新闻 (data/news.txt)
5. 全部 80 首原声 OST (.ogg + bgm/playlist.txt) + 全部 40 个原版 SFX (.ogg)
6. 覆盖全剧本+商店+新闻的 12px 锐利点阵中文字库 (font/cn12.vfont)
"""

import argparse
import glob
import io
import json
import os
import struct
from PIL import Image

from pica_tex import FMT_RGBA5551, FMT_RGBA8, save_vtex
from build_font import build_vfont
from build_script_index import build_all_flows


# 640x360 大图自动高质量缩放至 3DS 上屏精确 400x240，既满屏无裁切又节省 60% Old 3DS 显存
FULLSCREEN_400X240_SPRITES = {
    "jilltitle_spr",
    "title_sprcn",
    "moon_spr",
    "jillmoon_spr",
    "break_bg1",
    "curry_spr",
    "concert_spr",
    "hair_spr",
    "vacation_spr",
    "anna_cg",
}

CORE_SPRITE_EXACT = {
    # 吧台与 UI
    "barground",
    "spr_textbox_arrow",
    "adelhyde", "adelhyde_hover", "adelhyde_off",
    "bronson", "bronson_hover", "bronson_off",
    "delta", "delta_hover", "delta_off",
    "flanergide", "flanergide_hover", "flanergide_off",
    "karmotrine", "karmotrine_hover", "karmotrine_off",
    "shaker_spr",
    "shakerpulse_white", "shakerpulse_red", "shakerpulse_yellow",
    "shakerpulse_blue", "shakerpulse_green", "shakerpulse_cyan",
    "agesprite", "icesprite",
    "resetsprite", "resetsprite_hover",
    "mixspriteno", "mixspriteno_hover",
    "mixspriteyes", "mixspriteyes_hover",
    # 全 26 种 35x53 酒杯
    "flaming_moai_spr", "sugar_sush_spr", "sparkle_star_spr",
    "blue_fairy_spr", "fluffy_dream_spr", "sunshine_cloud_spr",
    "moonblast_spr", "gut_punch_spr", "piledriver_spr",
    "suplex_spr", "marsblast_spr", "crevice_spike_spr",
    "beer_spr", "bleeding_jane_spr", "badtouch_spr",
    "brandtini_spr", "cobalt_velvet_spr", "fringe_weaver_spr",
    "mercuryblast_spr", "grizzly_temple_spr", "bloom_light_spr",
    "zen_star_spr", "piano_man_spr", "piano_woman_spr",
    "glitchbottle", "tea_spr",
    # 房间底图与全部可购买家具叠加层 (276x187 / 276x166 原比例 1:1!)
    "jillroom_default_spr_cn",
    "shop_bg_spr",
    "room_casitas_spr", "room_maneki_spr", "room_miki_spr",
    "room_poster_spr", "room_book_spr", "room_daruma_spr",
    "room_y2k_spr", "room_snatcher_spr", "room_christmas_spr",
    "room_rom_spr", "room_crt_spr", "room_fan_spr",
    "room_plant_spr", "room_beer_spr", "room_clothes_spr",
    "room_lamp_spr", "room_banner_spr", "room_walls_spr",
    "room_kotatsu_spr",
    # 酒吧特写 Mini-CG (263x147)
    "annapants_minicg_spr",
    "dorojust_minicg_spr",
    "almashout_minicg_spr",
    # 序章柯基犬客人
    "doge_spr", "doge_eyes", "doge_lips",
} | FULLSCREEN_400X240_SPRITES

ALL_CHARACTER_PREFIXES = (
    "alma", "anna", "art_", "betty_", "brian_", "dana", "deal_",
    "doge_", "donovan_", "dorothy_", "doro", "essentia_", "gaby_", "gil_",
    "ingram_", "jamie_", "jess_", "jill_", "kim_", "lexi_",
    "mario_", "miki_", "nacho_", "norma_", "painsei_", "rad_",
    "sei_", "stella_", "stream_", "taylor_", "tomcat_", "vella_",
    "virgilio_",
)

# 原版 16 件可购买房间家具目录（严格对应 data.win STR[4263..4297] 官中名称与房间贴图）
SHOP_CATALOG = [
    # (id, sprite_name, price, name_str_idx, desc_str_idx)
    (0,  "room_casitas_spr",   300,  4263, 4279),
    (1,  "room_maneki_spr",    400,  4264, 4280),
    (2,  "room_miki_spr",      500,  4265, 4281),
    (3,  "room_poster_spr",    450,  4266, 4282),
    (4,  "room_book_spr",      600,  4267, 4283),
    (5,  "room_daruma_spr",    350,  4268, 4284),
    (6,  "room_y2k_spr",       700,  4269, 4285),
    (7,  "room_snatcher_spr",  500,  4270, 4286),
    (8,  "room_christmas_spr", 800,  4271, 4287),
    (9,  "room_rom_spr",       900,  4272, 4288),
    (10, "room_fan_spr",       650,  4273, 4290),
    (11, "room_plant_spr",     550,  4274, 4291),
    (12, "room_lamp_spr",      480,  4275, 4292),
    (13, "room_beer_spr",      250,  4276, 4294),
    (14, "room_banner_spr",   1200,  4277, 4296),
    (15, "room_kotatsu_spr",  1500,  4278, 4297),
]


def prettify_track_name(raw_name: str) -> str:
    words = raw_name.replace("_", " ").split()
    out = []
    for i, w in enumerate(words):
        if w == "valhalla":
            out.append("VA-11 HALL-A")
        elif w == "jc":
            out.append("JC")
        elif w == "youve":
            out.append("You've")
        elif i > 0 and w in ("a", "an", "of", "the", "in", "to", "for", "is", "who", "that", "and"):
            out.append(w)
        else:
            out.append(w.capitalize())
    return " ".join(out)


class GMDataWin:
    def __init__(self, path: str):
        with open(path, "rb") as f:
            self.data = f.read()
        magic, total = struct.unpack_from("<4sI", self.data, 0)
        if magic != b"FORM":
            raise ValueError("无效的 data.win 文件")
        self.chunks: dict[str, tuple[int, int]] = {}
        pos = 8
        while pos < total + 8:
            cname = self.data[pos:pos + 4].decode("ascii", "replace")
            csize = struct.unpack_from("<I", self.data, pos + 4)[0]
            self.chunks[cname] = (pos + 8, csize)
            pos += 8 + csize
        self._textures_cache: dict[int, Image.Image] = {}

    def read_str(self, ptr: int) -> str:
        slen = struct.unpack_from("<I", self.data, ptr - 4)[0]
        return self.data[ptr:ptr + slen].decode("utf-8", "replace")

    def read_strg_by_index(self, idx: int) -> str:
        off, _ = self.chunks["STRG"]
        cnt = struct.unpack_from("<I", self.data, off)[0]
        if idx < 0 or idx >= cnt:
            return ""
        ptr = struct.unpack_from("<I", self.data, off + 4 + idx * 4)[0]
        slen = struct.unpack_from("<I", self.data, ptr)[0]
        return self.data[ptr + 4:ptr + 4 + slen].decode("utf-8", "ignore").replace("\r\n", " ").replace("\n", " ").strip()

    def read_ptr_list(self, cname: str) -> list[int]:
        off, _ = self.chunks[cname]
        cnt = struct.unpack_from("<I", self.data, off)[0]
        return list(struct.unpack_from(f"<{cnt}I", self.data, off + 4))

    def get_texture_page(self, txtr_idx: int) -> Image.Image:
        if txtr_idx in self._textures_cache:
            return self._textures_cache[txtr_idx]
        txtr_ptrs = self.read_ptr_list("TXTR")
        tp = txtr_ptrs[txtr_idx]
        _, v1, v2 = struct.unpack_from("<III", self.data, tp)
        bp = v1 if self.data[v1:v1 + 4] == b"\x89PNG" else v2
        end_pos = self.chunks["TXTR"][0] + self.chunks["TXTR"][1]
        if txtr_idx + 1 < len(txtr_ptrs):
            _, nv1, nv2 = struct.unpack_from("<III", self.data, txtr_ptrs[txtr_idx + 1])
            nbp = nv1 if self.data[nv1:nv1 + 4] == b"\x89PNG" else nv2
            if nbp > bp:
                end_pos = nbp
        img = Image.open(io.BytesIO(self.data[bp:end_pos])).convert("RGBA")
        self._textures_cache[txtr_idx] = img
        return img

    def crop_tpag(self, tpag_ptr: int) -> Image.Image:
        sx, sy, sw, sh, tx, ty, tw, th, bw, bh, tid = struct.unpack_from("<11H", self.data, tpag_ptr)
        canvas = Image.new("RGBA", (bw, bh), (0, 0, 0, 0))
        if sw == 0 or sh == 0 or tw == 0 or th == 0:
            return canvas
        if tw == 1 and th == 1 and (sw > 4 or sh > 4):
            return canvas
        page = self.get_texture_page(tid)
        sub = page.crop((sx, sy, sx + sw, sy + sh))
        if (sw, sh) != (tw, th):
            sub = sub.resize((tw, th), Image.NEAREST)
        canvas.paste(sub, (tx, ty))
        return canvas

    def extract_sprites(self, out_sprites_dir: str, debug_png_dir: str | None = None) -> dict:
        os.makedirs(out_sprites_dir, exist_ok=True)
        if debug_png_dir:
            os.makedirs(debug_png_dir, exist_ok=True)

        sprt_ptrs = self.read_ptr_list("SPRT")
        exported_count = 0
        total_bytes = 0

        for ptr in sprt_ptrs:
            name = self.read_str(struct.unpack_from("<I", self.data, ptr)[0])
            nl = name.lower()

            want = (name in CORE_SPRITE_EXACT)
            if not want and any(nl.startswith(p) for p in ALL_CHARACTER_PREFIXES):
                if not any(bad in nl for bad in ("homepage", "entry", "codec", "hitbox", "flowers", "crutch")):
                    want = True
            if not want:
                continue

            w, h = struct.unpack_from("<II", self.data, ptr + 4)
            orig_x, orig_y = struct.unpack_from("<ii", self.data, ptr + 48)
            fcnt = struct.unpack_from("<I", self.data, ptr + 56)[0]
            if fcnt == 0 or w == 0 or h == 0 or w > 1024 or h > 1024:
                continue

            tpag_ptrs = struct.unpack_from(f"<{fcnt}I", self.data, ptr + 60)
            is_fs = (name in FULLSCREEN_400X240_SPRITES)
            use_fmt = FMT_RGBA8 if ("pulse" in nl or name == "barground" or name == "title_sprcn") else FMT_RGBA5551

            if "eyes" in nl:
                max_frames = min(fcnt, 3)
            elif "lips" in nl or "mouth" in nl or "fucked" in nl or "glitch" in nl or "murder" in nl:
                max_frames = min(fcnt, 4)
            else:
                max_frames = 1

            for fi in range(max_frames):
                img = self.crop_tpag(tpag_ptrs[fi])
                if is_fs and img.size != (400, 240):
                    # 640x360 -> 400x240 清晰缩放适配 3DS 上屏
                    img = img.resize((400, 240), Image.LANCZOS)
                fname = f"{name}.vtex" if max_frames == 1 else f"{name}_{fi}.vtex"
                out_p = os.path.join(out_sprites_dir, fname)
                _, _, bsz = save_vtex(img, out_p, fmt=use_fmt, origin_x=orig_x, origin_y=orig_y)
                total_bytes += bsz
                if debug_png_dir and fi == 0:
                    img.save(os.path.join(debug_png_dir, f"{name}.png"))

            exported_count += 1

        # 导出 BGND 中的 logo_bg 和 gamover (Bad End CG)
        for ptr in self.read_ptr_list("BGND"):
            name = self.read_str(struct.unpack_from("<I", self.data, ptr)[0])
            if name in ("logo_bg", "gamover"):
                tpag_p = struct.unpack_from("<I", self.data, ptr + 16)[0]
                if tpag_p:
                    img = self.crop_tpag(tpag_p)
                    if name == "gamover":
                        img = img.resize((400, 240), Image.LANCZOS)
                    out_p = os.path.join(out_sprites_dir, f"{name}.vtex")
                    _, _, bsz = save_vtex(img, out_p, fmt=FMT_RGBA5551 if name == "gamover" else FMT_RGBA8)
                    total_bytes += bsz
                    exported_count += 1

        return {"count": exported_count, "bytes": total_bytes}

    def extract_shop_and_news(self, out_data_dir: str) -> tuple[str, str]:
        os.makedirs(out_data_dir, exist_ok=True)
        shop_path = os.path.join(out_data_dir, "shop_items.txt")
        with open(shop_path, "w", encoding="utf-8", newline="\n") as f:
            for item_id, spr, price, nidx, didx in SHOP_CATALOG:
                name = self.read_strg_by_index(nidx).replace("|", "/")
                desc = self.read_strg_by_index(didx).replace("|", "/")
                f.write(f"{item_id}|{spr}|{price}|{name}|{desc}\n")

        news_path = os.path.join(out_data_dir, "news.txt")
        with open(news_path, "w", encoding="utf-8", newline="\n") as f:
            for idx in range(4094, 4145):
                s = self.read_strg_by_index(idx).replace("|", "/")
                if s:
                    f.write(s + "\n")
        return shop_path, news_path

    def extract_audio(self, out_bgm_dir: str, out_sfx_dir: str) -> dict:
        os.makedirs(out_bgm_dir, exist_ok=True)
        os.makedirs(out_sfx_dir, exist_ok=True)

        sond_ptrs = self.read_ptr_list("SOND")
        audo_ptrs = self.read_ptr_list("AUDO")
        bgm_list = []
        sfx_cnt = 0
        total_bytes = 0

        for idx, ptr in enumerate(sond_ptrs):
            name = self.read_str(struct.unpack_from("<I", self.data, ptr)[0])
            aid = struct.unpack_from("<i", self.data, ptr + 32)[0]
            if not (0 <= aid < len(audo_ptrs)):
                continue
            ap = audo_ptrs[aid]
            alen = struct.unpack_from("<I", self.data, ap)[0]
            blob = self.data[ap + 4:ap + 4 + alen]
            if not blob.startswith(b"OggS"):
                continue

            if idx < 80:
                with open(os.path.join(out_bgm_dir, f"{name}.ogg"), "wb") as f:
                    f.write(blob)
                bgm_list.append((name, prettify_track_name(name)))
                total_bytes += len(blob)
            else:
                with open(os.path.join(out_sfx_dir, f"{name}.ogg"), "wb") as f:
                    f.write(blob)
                sfx_cnt += 1
                total_bytes += len(blob)

        featured = [
            "every_day_is_night", "welcome_to_valhalla", "commencing_simulation",
            "a_neon_glow_lights_the_way", "good_for_health_bad_for_education",
            "karmotrine_dream", "safe_haven", "friendly_conversation",
            "heart_of_the_city", "glitch_city", "skyline", "your_love_is_a_drug",
        ]
        featured_set = set(featured)
        lookup = dict(bgm_list)
        ordered = [(fn, lookup[fn]) for fn in featured if fn in lookup]
        ordered.extend((fn, t) for fn, t in bgm_list if fn not in featured_set)

        with open(os.path.join(out_bgm_dir, "playlist.txt"), "w", encoding="utf-8", newline="\n") as pf:
            for fn, title in ordered:
                pf.write(f"{fn}|{title}\n")

        return {"bgm": len(bgm_list), "sfx": sfx_cnt, "bytes": total_bytes}


def copy_all_chinese_scripts(game_dir: str, out_scripts_dir: str) -> int:
    src_dir = os.path.join(game_dir, "scripts", "chn")
    os.makedirs(out_scripts_dir, exist_ok=True)
    count = 0

    def copy_norm(src: str, dst: str):
        nonlocal count
        with open(src, "r", encoding="utf-8-sig", errors="replace") as f:
            text = f.read().replace("\r\n", "\n").replace("\r", "\n")
        with open(dst, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        count += 1

    for fp in glob.glob(os.path.join(src_dir, "*.txt")):
        copy_norm(fp, os.path.join(out_scripts_dir, os.path.basename(fp)))

    # 同步复制 DLC 1.2 序章四篇 (pro1, pro2, pro3, anna -> anna_dlc)
    dlc_dir = os.path.join(src_dir, "1.2")
    if os.path.isdir(dlc_dir):
        for fname in ("pro1.txt", "pro2.txt", "pro3.txt"):
            sp = os.path.join(dlc_dir, fname)
            if os.path.isfile(sp):
                copy_norm(sp, os.path.join(out_scripts_dir, fname))
        sp_anna = os.path.join(dlc_dir, "anna.txt")
        if os.path.isfile(sp_anna):
            copy_norm(sp_anna, os.path.join(out_scripts_dir, "anna_dlc.txt"))
    return count


def main():
    ap = argparse.ArgumentParser(description="提取 VA-11 Hall-A 完整移植版全量资源包")
    ap.add_argument("--game-dir", required=True, help="Steam 版 VA-11 HALL-A 安装目录")
    ap.add_argument("--out-dir", default="assets_out", help="输出目录")
    ap.add_argument("--skip-audio", action="store_true", help="若音频已提取则跳过以节省时间")
    args = ap.parse_args()

    data_win_path = os.path.join(args.game_dir, "data.win")
    scripts_chn_dir = os.path.join(args.game_dir, "scripts", "chn")
    os.makedirs(args.out_dir, exist_ok=True)

    print(f"[1/5] 读取 {data_win_path} ...")
    gm = GMDataWin(data_win_path)

    print("[2/5] 提取标题/房间/19件家具/结局CG/全角色立绘 (.vtex) ...")
    spr_info = gm.extract_sprites(os.path.join(args.out_dir, "sprites"))
    print(f"      导出 {spr_info['count']} 组精灵 ({spr_info['bytes']/1024/1024:.2f} MB)")

    print("[3/5] 提取全剧本(主线+DLC序章+Anna+后日谈+彩蛋) + 商店/新闻数据 ...")
    out_sc = os.path.join(args.out_dir, "scripts")
    sc_cnt = copy_all_chinese_scripts(args.game_dir, out_sc)
    flow_cnt = build_all_flows(out_sc)
    shop_p, news_p = gm.extract_shop_and_news(os.path.join(args.out_dir, "data"))
    print(f"      已提取 {sc_cnt} 个剧本，生成 {flow_cnt} 处点单节点，已导出商店与新闻数据")

    if not args.skip_audio:
        print("[4/5] 提取全部 80 首 OST + 40 个 SFX ...")
        aud_info = gm.extract_audio(os.path.join(args.out_dir, "bgm"), os.path.join(args.out_dir, "sfx"))
        print(f"      已导出 {aud_info['bgm']} 首 BGM + {aud_info['sfx']} 个 SFX")
    else:
        print("[4/5] 跳过音频提取（沿用已有 80 首 BGM + 40 个 SFX）")

    print("[5/5] 重建完整点阵中文字库 (含剧本+DLC+商店+新闻全部字符) ...")
    fnt_info = build_vfont(
        scripts_dir=scripts_chn_dir,
        out_path=os.path.join(args.out_dir, "font", "cn12.vfont"),
        extra_text_files=[shop_p, news_p],
    )
    print(f"      字库完成: {fnt_info['glyph_count']} 字，图集 {fnt_info['tex_w']}x{fnt_info['tex_h']} ({fnt_info['file_size']/1024:.1f} KB)")
    print("完整移植版全量资源生成完毕！")


if __name__ == "__main__":
    main()
