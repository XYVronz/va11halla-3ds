#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
VA-11 Hall-A 3DS 专用点阵中文字库构建器 (.vfont)
扫描官方简体中文剧本全集与 UI / 酒谱常用汉字，烘焙成一张 1024x512 (GPU_A4, 仅 256KB 显存)
的高清 12px 点阵图集，适配 3DS 240p 屏幕零模糊渲染。
"""

import argparse
import glob
import os
import re
import struct
from PIL import Image, ImageDraw, ImageFont

from pica_tex import FMT_A4, encode_rgba_to_pica

VFNT_MAGIC = b"VFNT"
VFNT_VERSION = 1

# 游戏中所有界面、酒名、基酒、操作提示、数字字母等必含基础字符
EXTRA_UI_CHARS = (
    " !\"#$%&'()*+,-./0123456789:;<=>?@"
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`"
    "abcdefghijklmnopqrstuvwxyz{|}~"
    "！？。，、；：“”‘’（）【】《》……—·～￥×÷＋－"
    "赛博朋克酒保行动调酒器指南配方口味种类甜味苦味酸味辣味清爽"
    "经典优雅炫酷男性化女性化复古柔和快乐软饮烈酒"
    "基酒摇酒壶加冰陈化调制调和混合上酒重做重置清空返回关闭确认"
    "开始游戏教程第一天继续读取存档设置音量点唱机音乐暂停"
    "大杯小杯常规可选任选酒精浓度未知饮料失败产物"
    "甜酒酸酒布朗森提取物德尔塔粉末氟兰吉德卡莫特林"
    "啤酒糖霜冲刺星光闪烁蓝精灵蓬松之梦阳光云朵月光爆破重拳出击"
    "打桩机背摔火星爆破裂缝尖刺血腥简坏接触白兰地尼钴蓝天鹅绒"
    "边缘编织者水银爆破灰熊神殿盛放之光禅星钢琴师钢琴女郎火焰摩艾泡沫水"
    "按方向键触屏点击添加原料已装入格状态准备就绪摇晃中已调和已加冰已陈化"
    "按A继续对话按X查看酒谱按L/R切歌当前章节金钱天数进度"
    "加载中请将原版资源放入卡目录缺失文件错误"
    "菜单保存成功读取失败空档位覆盖自动记录历史对话回看上翻下翻"
    "点单需求任意含酒无酒下一天通关恭喜完成全部营业结算今日收入总计"
    "随机顺序循环播放停止正在当前曲目音效开关开启已关闭静音首页"
    "主线自由练习第天序章终章选择跳转详情价格口味类型工艺"
    "栏位按名称搜索按口味搜索按种类搜索瓶装饮品瓶装饮料辛辣发泡时尚宣传"
    "像呕吐物一样绿的精灵祖父级的酒调味茶内含香水和李子这里每种饮料的定价都是"
    "第页上一页下一页返回公寓标题退出保存覆盖清空记录回顾设置音量"
    "星期一二三四五六日月日存款去酒吧上班欢迎"
)


def collect_charset(scripts_dir: str, extra_text_files: list[str] | None = None) -> list[int]:
    chars = set(EXTRA_UI_CHARS)
    pattern = os.path.join(scripts_dir, "**", "*.txt")
    files = list(glob.glob(pattern, recursive=True))
    if extra_text_files:
        files.extend(extra_text_files)
    for fp in files:
        if not os.path.isfile(fp):
            continue
        with open(fp, "r", encoding="utf-8", errors="replace") as f:
            txt = f.read()
        clean = re.sub(r"\[[^\]]*\]", "", txt)
        for ch in clean:
            cp = ord(ch)
            if cp >= 0x20 and ch not in ("\r", "\n", "\t", "#"):
                chars.add(ch)
    return sorted(ord(c) for c in chars)


def pick_font(font_path: str | None, size: int) -> ImageFont.FreeTypeFont:
    candidates = []
    if font_path:
        candidates.append(font_path)
    candidates.extend([
        r"C:\Windows\Fonts\simsun.ttc",
        r"C:\Windows\Fonts\msyh.ttc",
        r"C:\Windows\Fonts\simhei.ttf",
    ])
    for path in candidates:
        if os.path.exists(path):
            # simsun.ttc index=0 为宋体，自带 12px 高清点阵
            return ImageFont.truetype(path, size=size, index=0)
    raise FileNotFoundError("未找到可用的中文字体文件，请通过 --font 指定")


def build_vfont(
    scripts_dir: str,
    out_path: str,
    font_path: str | None = None,
    font_size: int = 12,
    cell_size: int = 12,
    preview_path: str | None = None,
    extra_text_files: list[str] | None = None,
) -> dict:
    codepoints = collect_charset(scripts_dir, extra_text_files=extra_text_files)
    font = pick_font(font_path, font_size)

    atlas_w = 1024
    cols = atlas_w // cell_size
    rows = (len(codepoints) + cols - 1) // cols
    atlas_h = 512 if rows * cell_size <= 512 else 1024
    if rows * cell_size > atlas_h:
        raise ValueError(f"字库字符过多 ({len(codepoints)})，超过 1024x1024 纹理上限")

    # 使用灰度图关闭抗锯齿（或保留微弱灰度）以获得 240p 锐利点阵
    atlas_l = Image.new("L", (atlas_w, atlas_h), 0)
    draw = ImageDraw.Draw(atlas_l)
    # 关键：SimSun 在 12px 下使用 1-bit 模式 ("1") 会自动触发内置高质量手调点阵字模！
    draw.fontmode = "1"

    glyph_records = []
    for idx, cp in enumerate(codepoints):
        ch = chr(cp)
        col = idx % cols
        row = idx // cols
        gx = col * cell_size
        gy = row * cell_size

        # 计算字符前进宽度
        adv = int(round(font.getlength(ch)))
        if cp < 0x80:
            adv = max(4, min(cell_size, adv if adv > 0 else 6))
        else:
            adv = cell_size

        # 在格子里绘制字模（微调垂直偏移使中英文基线对齐）
        bbox = font.getbbox(ch)
        if bbox:
            bw = bbox[2] - bbox[0]
            bh = bbox[3] - bbox[1]
            # 防止超格裁切
            ox = gx - bbox[0] if bbox[0] < 0 else gx
            oy = gy
            if oy + bbox[3] > gy + cell_size:
                oy -= (oy + bbox[3]) - (gy + cell_size)
            if oy + bbox[1] < gy:
                oy = gy - bbox[1]
            draw.text((ox, oy), ch, fill=255, font=font)

        glyph_records.append((cp, gx, gy, adv))

    # 转为 RGBA（白色 + 灰度作为 Alpha），供 GPU_A4 编码
    atlas_rgba = Image.new("RGBA", (atlas_w, atlas_h), (255, 255, 255, 0))
    atlas_rgba.putalpha(atlas_l)

    if preview_path:
        # 导出黑底白字预览图方便 PC 端检查清晰度
        prev = Image.new("RGB", (atlas_w, min(atlas_h, 256)), (16, 12, 24))
        prev.paste(atlas_rgba.crop((0, 0, atlas_w, min(atlas_h, 256))), (0, 0), atlas_l.crop((0, 0, atlas_w, min(atlas_h, 256))))
        prev.save(preview_path)

    tex_bytes, tex_w, tex_h = encode_rgba_to_pica(atlas_rgba, fmt=FMT_A4)

    os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
    with open(out_path, "wb") as f:
        # Header: magic(4s), ver(H), cell_size(H), line_height(H), tex_w(H), tex_h(H), glyph_count(I), tex_size(I)
        f.write(struct.pack(
            "<4sHHHHHII",
            VFNT_MAGIC,
            VFNT_VERSION,
            cell_size,
            cell_size + 2,
            tex_w,
            tex_h,
            len(glyph_records),
            len(tex_bytes),
        ))
        # Glyph table (已按 codepoint 升序，3DS 端可 O(log N) 二分查找):
        # codepoint(I), x(H), y(H), advance(B), pad(3B) -> 12 bytes/glyph
        for cp, gx, gy, adv in glyph_records:
            f.write(struct.pack("<IHHB3x", cp, gx, gy, adv))
        f.write(tex_bytes)

    return {
        "glyph_count": len(glyph_records),
        "tex_w": tex_w,
        "tex_h": tex_h,
        "file_size": os.path.getsize(out_path),
    }


def main():
    ap = argparse.ArgumentParser(description="构建 VA-11 Hall-A 3DS 专用点阵中文字库")
    ap.add_argument("--scripts-dir", required=True, help="原版 scripts/chn 目录路径")
    ap.add_argument("--out", required=True, help="输出 .vfont 文件路径")
    ap.add_argument("--font", default=None, help="TTF/TTC 字体路径（默认自动使用 SimSun 宋体 12px 点阵）")
    ap.add_argument("--preview", default=None, help="可选：输出预览 PNG 路径")
    args = ap.parse_args()

    info = build_vfont(
        scripts_dir=args.scripts_dir,
        out_path=args.out,
        font_path=args.font,
        preview_path=args.preview,
    )
    print(f"[build_font] 生成完成: {args.out}")
    print(f"  字数={info['glyph_count']} 图集={info['tex_w']}x{info['tex_h']} (GPU_A4) 文件大小={info['file_size']/1024:.1f} KB")


if __name__ == "__main__":
    main()
