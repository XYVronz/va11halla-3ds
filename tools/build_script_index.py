#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
VA-11 Hall-A 3DS 全 19 天官中剧本点单流自动分析器
解析 tutorial.txt 与 script1.txt ~ script19.txt 中全部 [XS:mix,1] 点单节点、
[RES:] 反应分支、汇聚行号，以及从对话上下文识别出的顾客目标饮品/口味/工艺提示，
生成轻量文本格式 scripts/<name>.flow 供 3DS C++ 引擎零内存负担直接加载。
"""

import os
import re

# 与 source/engine/types.hpp 中 DrinkId 枚举顺序严格一致
DRINK_KEYWORDS = [
    (1,  ["bad touch", "坏接触"]),
    (2,  ["beer", "啤酒"]),
    (3,  ["bleeding jane", "血腥简"]),
    (4,  ["bloom light", "盛放之光"]),
    (5,  ["blue fairy", "蓝精灵"]),
    (6,  ["brandtini", "白兰地尼"]),
    (7,  ["cobalt velvet", "钴蓝天鹅绒"]),
    (8,  ["crevice spike", "裂缝尖刺"]),
    (9,  ["flaming moai", "火焰摩艾"]),
    (10, ["fluffy dream", "蓬松之梦"]),
    (11, ["fringe weaver", "边缘编织者"]),
    (12, ["frothy water", "泡沫水"]),
    (13, ["grizzly temple", "灰熊神殿"]),
    (14, ["gut punch", "重拳出击"]),
    (15, ["marsblast", "火星爆破"]),
    (16, ["mercuryblast", "水银爆破"]),
    (17, ["moonblast", "月光爆破"]),
    (18, ["piano man", "钢琴师"]),
    (19, ["piano woman", "钢琴女郎"]),
    (20, ["pile driver", "piledriver", "打桩机"]),
    (21, ["sparkle star", "星光闪烁"]),
    (22, ["sugar rush", "糖霜冲刺"]),
    (23, ["sunshine cloud", "阳光云朵"]),
    (24, ["suplex", "背摔"]),
    (25, ["zen star", "禅星"]),
]

DRINK_NAMES = {
    1: "Bad Touch", 2: "Beer", 3: "Bleeding Jane", 4: "Bloom Light",
    5: "Blue Fairy", 6: "Brandtini", 7: "Cobalt Velvet", 8: "Crevice Spike",
    9: "Flaming Moai", 10: "Fluffy Dream", 11: "Fringe Weaver", 12: "Frothy Water",
    13: "Grizzly Temple", 14: "Gut Punch", 15: "Marsblast", 16: "Mercuryblast",
    17: "Moonblast", 18: "Piano Man", 19: "Piano Woman", 20: "Pile Driver",
    21: "Sparkle Star", 22: "Sugar Rush", 23: "Sunshine Cloud", 24: "Suplex",
    25: "Zen Star",
}

FLAVOR_KEYWORDS = [
    ("甜味", ["甜味", "甜的", "甜一点", "sweet"]),
    ("苦味", ["苦味", "苦的", "bitter"]),
    ("酸味", ["酸味", "酸的", "sour"]),
    ("辣味", ["辣味", "辣的", "辛辣", "spicy"]),
    ("清爽", ["清爽", "气泡", "起泡", "bubbly"]),
]

TYPE_KEYWORDS = [
    ("经典", ["经典", "classic"]),
    ("优雅", ["优雅", "高雅", "classy"]),
    ("炫酷", ["炫酷", "推销", "promo"]),
    ("男性化", ["男性化", "硬汉", "男人", "manly"]),
    ("女性化", ["女性化", "少女", "girly"]),
]


def strip_tags(s: str) -> str:
    return re.sub(r"\[[^\]]*\]", "", s).replace("#", "").strip()


def infer_order_spec(context_lines: list[str]) -> dict:
    """从点单前几句台词中提取目标酒名、口味、种类与工艺要求。"""
    joined = " ".join(strip_tags(x) for x in context_lines)
    low = joined.lower()

    target_id = 0
    # 优先取最靠近点单行出现的酒名
    for line in reversed(context_lines):
        ll = strip_tags(line).lower()
        found = 0
        for did, kws in DRINK_KEYWORDS:
            if any(k in ll for k in kws):
                found = did
                break
        if found:
            target_id = found
            break

    flavor = ""
    for fl, kws in FLAVOR_KEYWORDS:
        if any(k in low for k in kws):
            flavor = fl
            break

    dtype = ""
    for tp, kws in TYPE_KEYWORDS:
        if any(k in low for k in kws):
            dtype = tp
            break

    req_big = 1 if any(k in low for k in ["大杯", "一大杯", "双倍", "big "]) else 0
    req_iced = 1 if any(k in low for k in ["加冰", "冰块", "on the rocks"]) else 0
    req_aged = 1 if any(k in low for k in ["陈化", "aged"]) else 0
    req_alc = 0
    if any(k in low for k in ["不含酒精", "无酒精", "别加酒精", "不要酒精"]):
        req_alc = -1
    elif any(k in low for k in ["含酒精", "灌醉", "烈一点", "来点酒", "酒精"]):
        req_alc = 1

    # 生成下屏顶部简明中文提示
    parts = []
    if target_id > 0:
        parts.append(("大杯 " if req_big else "") + DRINK_NAMES[target_id])
    else:
        if flavor:
            parts.append(flavor)
        if dtype:
            parts.append(dtype)
        if req_iced:
            parts.append("加冰")
        if req_aged:
            parts.append("陈化")
        if req_alc == 1:
            parts.append("含酒精")
        elif req_alc == -1:
            parts.append("无酒精")
        if not parts:
            parts.append("任意饮品（查看上屏对话需求）")

    hint = "点单：" + " / ".join(parts)
    return {
        "target_id": target_id,
        "flavor": flavor,
        "dtype": dtype,
        "req_big": req_big,
        "req_iced": req_iced,
        "req_aged": req_aged,
        "req_alc": req_alc,
        "hint": hint,
    }


def build_flow_for_script(script_path: str, out_flow_path: str) -> int:
    with open(script_path, "r", encoding="utf-8-sig", errors="replace") as f:
        lines = [l.rstrip("\r\n") for l in f if l.rstrip("\r\n") != ""]

    entries = []
    for idx, line in enumerate(lines):
        if "[XS:mix,1]" not in line:
            continue

        # 扫描紧随其后的连续 [RES:] 分支块
        branches = []  # list of (res_start_idx, branch_end_idx)
        j = idx + 1
        while j < len(lines):
            if "[RES:]" in lines[j]:
                k = j
                while k < len(lines):
                    if re.search(r"\[E:\d+\]", lines[k]):
                        break
                    k += 1
                branches.append((j, k))
                j = k + 1
            else:
                break

        if not branches:
            # 少数脚本在点单后没有 [RES:]，直接顺延到下一行
            converge_idx = min(idx + 1, len(lines) - 1)
            branches = [(converge_idx, converge_idx)]
        else:
            converge_idx = min(branches[-1][1] + 1, len(lines) - 1)

        ctx = lines[max(0, idx - 5):idx + 1]
        spec = infer_order_spec(ctx)

        entries.append((idx, converge_idx, spec, branches))

    with open(out_flow_path, "w", encoding="utf-8", newline="\n") as out:
        out.write("# mix_line|converge_line|target_id|req_big|req_iced|req_aged|req_alc|flavor|dtype|branches(s:e,...)|hint\n")
        for mix_idx, conv_idx, spec, branches in entries:
            br_str = ",".join(f"{s}:{e}" for s, e in branches)
            hint_safe = spec["hint"].replace("|", "/")
            out.write(
                f"{mix_idx}|{conv_idx}|{spec['target_id']}|{spec['req_big']}|"
                f"{spec['req_iced']}|{spec['req_aged']}|{spec['req_alc']}|"
                f"{spec['flavor']}|{spec['dtype']}|{br_str}|{hint_safe}\n"
            )
    return len(entries)


def build_all_flows(scripts_dir: str) -> int:
    total = 0
    targets = (
        ["tutorial.txt"]
        + [f"script{d}.txt" for d in range(1, 20)]
        + ["anna_script.txt", "pro1.txt", "pro2.txt", "pro3.txt", "anna_dlc.txt"]
    )
    for fname in targets:
        sp = os.path.join(scripts_dir, fname)
        if os.path.isfile(sp):
            out_p = os.path.splitext(sp)[0] + ".flow"
            total += build_flow_for_script(sp, out_p)
    return total


if __name__ == "__main__":
    import sys
    sdir = sys.argv[1] if len(sys.argv) > 1 else "assets_out/scripts"
    n = build_all_flows(sdir)
    print(f"[build_script_index] 已生成全部章节流文件，共识别 {n} 处点单节点。")
