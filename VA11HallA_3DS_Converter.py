#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
VA-11 Hall-A 3DS 正版资源一键转换器 (PC 正版 -> Nintendo 3DS CIA / 3DSX)
==========================================================================
免责声明：本工具仅包含开源转换脚本与自研引擎接口，不包含《VA-11 Hall-A》
任何原版图像、音频、剧本或版权素材。您必须使用自己合法购买的 PC 正版游戏
（Steam / GOG / itch.io 官方中文版）进行本地转换，生成的文件仅供个人游玩。
"""

import argparse
import glob
import io
import os
import platform
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import urllib.request
import zipfile
from pathlib import Path

ROOT_DIR = os.path.dirname(os.path.abspath(__file__))
TOOLS_DIR = os.path.join(ROOT_DIR, "tools")
CIA_TOOLS_DIR = os.path.join(TOOLS_DIR, "cia_tools")
META_DIR = os.path.join(ROOT_DIR, "meta")

MAKEROM_URL = "https://github.com/3DSGuy/Project_CTR/releases/download/makerom-v0.19.0/makerom-v0.19.0-win_x86_64.zip"
BANNERTOOL_URL = "https://github.com/diasurgical/bannertool/releases/download/1.2.0/bannertool.zip"


def detect_steam_game_dirs() -> list[str]:
    """自动扫描常见的 Steam / GOG 游戏安装目录，查找正版 VA-11 HALL-A"""
    candidates = []

    # 1. 读取 Windows 注册表获取 Steam 路径并解析 libraryfolders.vdf
    if platform.system() == "Windows":
        try:
            import winreg
            for hive, sub in [
                (winreg.HKEY_CURRENT_USER, r"Software\Valve\Steam"),
                (winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\WOW6432Node\Valve\Steam"),
                (winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\Valve\Steam"),
            ]:
                try:
                    with winreg.OpenKey(hive, sub) as k:
                        sp, _ = winreg.QueryValueEx(k, "SteamPath")
                        if sp:
                            candidates.append(os.path.join(sp, "steamapps", "common", "VA-11 HALL-A"))
                            vdf = os.path.join(sp, "steamapps", "libraryfolders.vdf")
                            if os.path.isfile(vdf):
                                with open(vdf, "r", encoding="utf-8", errors="ignore") as vf:
                                    for m in re.finditer(r'"path"\s+"([^"]+)"', vf.read()):
                                        lib = m.group(1).replace("\\\\", "\\")
                                        candidates.append(os.path.join(lib, "steamapps", "common", "VA-11 HALL-A"))
                except OSError:
                    pass
        except Exception:
            pass

        # 2. 遍历各盘符常见目录
        for drv in "CDEFGHVXYZ":
            candidates.extend([
                f"{drv}:\\SteamLibrary\\steamapps\\common\\VA-11 HALL-A",
                f"{drv}:\\Program Files (x86)\\Steam\\steamapps\\common\\VA-11 HALL-A",
                f"{drv}:\\Program Files\\Steam\\steamapps\\common\\VA-11 HALL-A",
                f"{drv}:\\Games\\VA-11 HALL-A",
                f"{drv}:\\GOG Games\\VA-11 Hall-A",
            ])

    valid = []
    seen = set()
    for p in candidates:
        norm = os.path.normpath(p)
        if norm.lower() in seen:
            continue
        seen.add(norm.lower())
        if validate_game_dir(norm)[0]:
            valid.append(norm)
    return valid


def validate_game_dir(game_dir: str) -> tuple[bool, str]:
    """校验用户选择的目录是否为合法的官方中文版 VA-11 Hall-A"""
    if not game_dir or not os.path.isdir(game_dir):
        return False, "所选路径不是有效文件夹。"
    data_win = os.path.join(game_dir, "data.win")
    if not os.path.isfile(data_win):
        return False, "未找到 data.win，请确认选择的是 VA-11 HALL-A 游戏根目录。"
    chn_script = os.path.join(game_dir, "scripts", "chn", "script1.txt")
    if not os.path.isfile(chn_script):
        return False, "未找到官方中文剧本 (scripts/chn/script1.txt)，请确认正版已更新至官方中文版（1.2+）。"
    return True, "已验证为合法的正版 VA-11 HALL-A（含官方中文剧本与 data.win）"


def find_prebuilt_binary(name: str) -> str | None:
    """查找随 Release 发布的开源引擎二进制（不含任何原版版权素材）"""
    for p in [
        os.path.join(ROOT_DIR, "prebuilt", name),
        os.path.join(ROOT_DIR, name),
    ]:
        if os.path.isfile(p):
            return p
    return None


def find_cia_tool(exe_name: str) -> str | None:
    for root, _, files in os.walk(CIA_TOOLS_DIR):
        if exe_name in files:
            return os.path.join(root, exe_name)
    return None


def ensure_cia_tools(log_fn) -> tuple[str, str]:
    """确保 makerom.exe 与 bannertool.exe 就绪；若本地缺失则自动从官方 GitHub Release 下载"""
    os.makedirs(CIA_TOOLS_DIR, exist_ok=True)
    makerom = find_cia_tool("makerom.exe")
    bannertool = find_cia_tool("bannertool.exe")

    if not makerom:
        log_fn("[工具] 正在下载开源打包工具 makerom v0.19.0 ...")
        req = urllib.request.Request(MAKEROM_URL, headers={"User-Agent": "VA11HallA-3DS-Converter/1.0"})
        raw = urllib.request.urlopen(req, timeout=60).read()
        with zipfile.ZipFile(io.BytesIO(raw)) as zf:
            for member in zf.namelist():
                if member.lower().endswith("makerom.exe"):
                    with open(os.path.join(CIA_TOOLS_DIR, "makerom.exe"), "wb") as out:
                        out.write(zf.read(member))
                    break
        makerom = find_cia_tool("makerom.exe")

    if not bannertool:
        log_fn("[工具] 正在下载开源打包工具 bannertool v1.2.2 ...")
        req = urllib.request.Request(BANNERTOOL_URL, headers={"User-Agent": "VA11HallA-3DS-Converter/1.0"})
        raw = urllib.request.urlopen(req, timeout=60).read()
        with zipfile.ZipFile(io.BytesIO(raw)) as zf:
            zf.extractall(CIA_TOOLS_DIR)
        bannertool = find_cia_tool("bannertool.exe")

    if not makerom or not bannertool:
        raise RuntimeError("无法获取 makerom.exe 或 bannertool.exe，请检查网络连接或手动放入 tools/cia_tools/。")
    return makerom, bannertool


def run_step(cmd: list[str], log_fn, cwd: str | None = None):
    env = os.environ.copy()
    env["PYTHONIOENCODING"] = "utf-8"
    env["PYTHONUTF8"] = "1"
    proc = subprocess.Popen(
        cmd,
        cwd=cwd or ROOT_DIR,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        encoding="utf-8",
        errors="replace",
        env=env,
        creationflags=subprocess.CREATE_NO_WINDOW if platform.system() == "Windows" else 0,
    )
    assert proc.stdout is not None
    for line in proc.stdout:
        line = line.rstrip()
        if line:
            log_fn("  " + line)
    rc = proc.wait()
    if rc != 0:
        raise RuntimeError(f"步骤执行失败 (退出码 {rc}): {' '.join(cmd)}")


def copy_tree_content(src: str, dst: str):
    if not os.path.isdir(src):
        return
    os.makedirs(dst, exist_ok=True)
    for item in os.listdir(src):
        s = os.path.join(src, item)
        d = os.path.join(dst, item)
        if os.path.isdir(s):
            shutil.copytree(s, d, dirs_exist_ok=True)
        else:
            shutil.copy2(s, d)


def convert_game(
    game_dir: str,
    out_dir: str,
    mode: str,
    keep_temp: bool,
    log_fn,
    progress_fn,
) -> str:
    """
    核心转换主流程：
    mode = "cia"  -> 生成单文件整合 va11halla-3ds.cia (内置 RomFS，FBI 一键安装)
    mode = "3dsx" -> 生成 va11halla-3ds.3dsx + sd_card_ready/3ds/va11halla/ 资源包
    """
    ok, msg = validate_game_dir(game_dir)
    if not ok:
        raise RuntimeError(msg)

    os.makedirs(out_dir, exist_ok=True)
    py = sys.executable

    # 校验预编译的开源引擎二进制
    elf_path = find_prebuilt_binary("va11halla-3ds.elf")
    dsx_path = find_prebuilt_binary("va11halla-3ds.3dsx")
    if mode == "cia" and not elf_path:
        raise RuntimeError(
            "未找到开源引擎内核 prebuilt/va11halla-3ds.elf！\n"
            "请从 GitHub Releases 下载完整转换器压缩包，或先使用 devkitPro 运行 tools/build_3ds.ps1 编译。"
        )
    if mode == "3dsx" and not dsx_path:
        raise RuntimeError(
            "未找到开源引擎文件 prebuilt/va11halla-3ds.3dsx！\n"
            "请从 GitHub Releases 下载完整转换器压缩包，或先使用 devkitPro 编译。"
        )

    work_dir = os.path.join(out_dir, "_work_assets")
    stage_dir = os.path.join(out_dir, "_work_romfs")
    meta_work = os.path.join(out_dir, "_work_meta")
    os.makedirs(work_dir, exist_ok=True)
    os.makedirs(stage_dir, exist_ok=True)
    os.makedirs(meta_work, exist_ok=True)

    try:
        progress_fn(5, "1/8 正在提取原版贴图、OST 音频、音效与官中剧本...")
        log_fn("[1/8] 提取核心贴图、80 首 OST、40 个音效与 28 份官中剧本...")
        run_step([py, os.path.join(TOOLS_DIR, "extract_assets.py"),
                  "--game-dir", game_dir, "--out-dir", work_dir], log_fn)

        progress_fn(28, "2/8 正在构建全剧本点单分支索引...")
        log_fn("[2/8] 构建全剧本点单分支索引 (.flow)...")
        run_step([py, os.path.join(TOOLS_DIR, "build_script_index.py"),
                  os.path.join(work_dir, "scripts")], log_fn)

        progress_fn(36, "3/8 正在提取手机新闻长图、Danger/u/、Miki 博客与小游戏素材...")
        log_fn("[3/8] 提取新闻长图、Danger/u/、Miki 博客与 Model Warrior Julianne 小游戏素材...")
        run_step([py, os.path.join(TOOLS_DIR, "extract_authentic_extras.py"),
                  "--game-dir", game_dir, "--out-dir", work_dir], log_fn)

        progress_fn(48, "4/8 正在提取原版闪屏、动态主菜单与三幕开场动画...")
        log_fn("[4/8] 提取原版闪屏、动态主菜单与三幕开场动画...")
        run_step([py, os.path.join(TOOLS_DIR, "extract_title_intro.py"),
                  "--game-dir", game_dir, "--out-dir", work_dir], log_fn)

        progress_fn(58, "5/8 正在提取章节片头、工资条结算与官中片尾名单...")
        log_fn("[5/8] 提取章节片头、工资条结算与官中片尾滚动名单...")
        run_step([py, os.path.join(TOOLS_DIR, "extract_story_flow_assets.py"),
                  "--game-dir", game_dir, "--out-dir", work_dir], log_fn)

        progress_fn(66, "6/8 正在提取原版公寓平板磁贴与锁屏界面...")
        log_fn("[6/8] 提取原版公寓平板磁贴与锁屏素材...")
        run_step([py, os.path.join(TOOLS_DIR, "extract_tablet_ui.py"),
                  "--game-dir", game_dir, "--out-dir", work_dir], log_fn)

        progress_fn(74, "7/8 正在合成 3DS 原版调酒终端、24 张官方中文酒谱卡与中文字库...")
        log_fn("[7/8] 合成 3DS 原版调酒终端、24 张官方中文酒谱卡与新版 Anna 表情...")
        run_step([py, os.path.join(TOOLS_DIR, "extract_bar_ui.py"),
                  "--game-dir", game_dir, "--out-dir", work_dir], log_fn)

        # 最终统一重建一次完整中文字库（包含所有 data/*.txt + scripts/chn）
        sys.path.insert(0, TOOLS_DIR)
        from build_font import build_vfont
        extra_txts = glob.glob(os.path.join(work_dir, "data", "*.txt"))
        finfo = build_vfont(
            scripts_dir=os.path.join(game_dir, "scripts", "chn"),
            out_path=os.path.join(work_dir, "font", "cn12.vfont"),
            extra_text_files=extra_txts,
        )
        log_fn(f"  [字库] cn12.vfont 烘焙完成（共 {finfo['glyph_count']} 字，{finfo['file_size']/1024:.1f} KB）")

        # 整理最终运行所需的纯净目录结构（不含 _debug_png）
        for sub in ("sprites", "font", "scripts", "bgm", "sfx", "data"):
            copy_tree_content(os.path.join(work_dir, sub), os.path.join(stage_dir, sub))

        if mode == "3dsx":
            progress_fn(90, "8/8 正在输出 .3dsx 与 SD 卡资源目录...")
            log_fn("[8/8] 正在整理 3DSX 与 SD 卡目录...")
            sd_root = os.path.join(out_dir, "sd_card_ready", "3ds", "va11halla")
            copy_tree_content(stage_dir, sd_root)
            shutil.copy2(dsx_path, os.path.join(out_dir, "sd_card_ready", "3ds", "va11halla-3ds.3dsx"))
            progress_fn(100, "转换完成！")
            log_fn(f"\n转换成功！请将以下目录复制到 3DS SD 卡根目录：\n  {os.path.join(out_dir, 'sd_card_ready')}")
            return os.path.join(out_dir, "sd_card_ready")

        # mode == "cia"
        progress_fn(82, "8/8 正在生成 3DS 图标/Banner 并封装单文件整合 CIA（约 15~30 秒）...")
        log_fn("[8/8] 生成 3DS 桌面图标、Banner 与启动音效...")
        makerom, bannertool = ensure_cia_tools(log_fn)

        run_step([py, os.path.join(TOOLS_DIR, "make_cia_assets.py"),
                  "--game-dir", game_dir, "--assets-dir", work_dir, "--meta-dir", meta_work], log_fn)

        icon_icn = os.path.join(meta_work, "icon.icn")
        banner_bnr = os.path.join(meta_work, "banner.bnr")
        run_step([
            bannertool, "makesmdh",
            "-s", "VA-11 Hall-A",
            "-l", "VA-11 Hall-A: Cyberpunk Bartender Action",
            "-p", "Sukeban Games / 3DS Port",
            "-i", os.path.join(meta_work, "icon.png"),
            "-o", icon_icn,
        ], log_fn)
        run_step([
            bannertool, "makebanner",
            "-i", os.path.join(meta_work, "banner.png"),
            "-a", os.path.join(meta_work, "banner_audio.wav"),
            "-o", banner_bnr,
        ], log_fn)

        # 生成内置 RomFS 的 RSF（无 BOM UTF-8）
        base_rsf_path = os.path.join(META_DIR, "va11halla.rsf")
        with open(base_rsf_path, "r", encoding="utf-8") as rf:
            rsf_text = rf.read()
        romfs_block = "\nRomFs:\n  RootPath: " + stage_dir.replace("\\", "/") + "\n"
        allinone_rsf = os.path.join(meta_work, "va11halla_allinone.rsf")
        with open(allinone_rsf, "w", encoding="utf-8", newline="\n") as wf:
            wf.write(rsf_text.rstrip() + "\n" + romfs_block)

        out_cia = os.path.join(out_dir, "va11halla-3ds.cia")
        log_fn("  正在调用 makerom 封装单文件整合 CIA，请稍候...")
        run_step([
            makerom,
            "-f", "cia",
            "-o", out_cia,
            "-elf", elf_path,
            "-rsf", allinone_rsf,
            "-icon", icon_icn,
            "-banner", banner_bnr,
            "-exefslogo",
            "-target", "t",
        ], log_fn)

        size_mb = os.path.getsize(out_cia) / (1024 * 1024)
        progress_fn(100, f"转换完成！已生成 {size_mb:.1f} MB 单文件 CIA")
        log_fn(f"\n==========================================")
        log_fn(f"转换成功！单文件整合 CIA 已生成：")
        log_fn(f"  {out_cia} ({size_mb:.2f} MB)")
        log_fn(f"直接拷贝到 3DS SD 卡并用 FBI 安装即可游玩！")
        log_fn(f"（存档将自动保存在 SD 卡 sdmc:/3ds/va11halla_saves/）")
        log_fn(f"==========================================")
        return out_cia

    finally:
        if not keep_temp:
            for d in (work_dir, stage_dir, meta_work):
                shutil.rmtree(d, ignore_errors=True)


def launch_gui():
    import tkinter as tk
    from tkinter import filedialog, messagebox, scrolledtext, ttk

    win = tk.Tk()
    win.title("VA-11 Hall-A 3DS 正版资源一键转换器")
    win.geometry("720x560")
    win.resizable(False, False)
    win.configure(bg="#141020")

    style = ttk.Style()
    style.theme_use("clam")
    style.configure("TProgressbar", troughcolor="#0A0812", background="#F23868", thickness=16)

    # 标题栏
    tk.Label(
        win, text="VA-11 HALL-A  ->  NINTENDO 3DS",
        font=("Consolas", 16, "bold"), fg="#F23868", bg="#141020"
    ).pack(pady=(14, 2))
    tk.Label(
        win, text="使用您自己的 PC 正版游戏，一键生成 Old/New 3DS 可玩的单文件 CIA 安装包",
        font=("Microsoft YaHei UI", 9), fg="#A8A4C0", bg="#141020"
    ).pack(pady=(0, 10))

    # 主表单框架
    frm = tk.Frame(win, bg="#1B162B", bd=1, relief="solid", padx=14, pady=12)
    frm.pack(fill="x", padx=18)

    detected = detect_steam_game_dirs()
    game_var = tk.StringVar(value=detected[0] if detected else "")
    out_var = tk.StringVar(value=os.path.join(ROOT_DIR, "output"))
    mode_var = tk.StringVar(value="cia")

    tk.Label(frm, text="正版 VA-11 HALL-A 目录（含 data.win）：", fg="#F4F6FA", bg="#1B162B",
             font=("Microsoft YaHei UI", 9)).grid(row=0, column=0, sticky="w")
    e_game = tk.Entry(frm, textvariable=game_var, width=58, bg="#0B0914", fg="#56F0FF",
                      insertbackground="#FFFFFF", relief="flat")
    e_game.grid(row=1, column=0, pady=(4, 10), ipady=4, sticky="we")

    def browse_game():
        d = filedialog.askdirectory(title="选择正版 VA-11 HALL-A 安装目录")
        if d:
            game_var.set(os.path.normpath(d))

    tk.Button(frm, text="浏览...", command=browse_game, bg="#2A2242", fg="#FFFFFF",
              activebackground="#3C305E", relief="flat", padx=12).grid(row=1, column=1, padx=(8, 0), pady=(4, 10))

    tk.Label(frm, text="转换输出目录：", fg="#F4F6FA", bg="#1B162B",
             font=("Microsoft YaHei UI", 9)).grid(row=2, column=0, sticky="w")
    e_out = tk.Entry(frm, textvariable=out_var, width=58, bg="#0B0914", fg="#F4F6FA",
                     insertbackground="#FFFFFF", relief="flat")
    e_out.grid(row=3, column=0, pady=(4, 10), ipady=4, sticky="we")

    def browse_out():
        d = filedialog.askdirectory(title="选择 CIA 输出目录")
        if d:
            out_var.set(os.path.normpath(d))

    tk.Button(frm, text="浏览...", command=browse_out, bg="#2A2242", fg="#FFFFFF",
              activebackground="#3C305E", relief="flat", padx=12).grid(row=3, column=1, padx=(8, 0), pady=(4, 10))

    # 模式选择
    m_frm = tk.Frame(frm, bg="#1B162B")
    m_frm.grid(row=4, column=0, columnspan=2, sticky="w", pady=(2, 0))
    tk.Label(m_frm, text="输出格式：", fg="#F4F6FA", bg="#1B162B",
             font=("Microsoft YaHei UI", 9)).pack(side="left")
    tk.Radiobutton(
        m_frm, text="单文件整合 CIA（推荐，FBI 直接安装）", variable=mode_var, value="cia",
        bg="#1B162B", fg="#52E68A", selectcolor="#0B0914", activebackground="#1B162B",
        font=("Microsoft YaHei UI", 9)
    ).pack(side="left", padx=(6, 16))
    tk.Radiobutton(
        m_frm, text="3DSX + SD 卡资源目录（模拟器/HBL）", variable=mode_var, value="3dsx",
        bg="#1B162B", fg="#56F0FF", selectcolor="#0B0914", activebackground="#1B162B",
        font=("Microsoft YaHei UI", 9)
    ).pack(side="left")

    # 进度条与状态
    status_var = tk.StringVar(
        value=("已自动检测到正版游戏目录，点击下方开始转换！" if detected else "请选择您本地的正版 VA-11 HALL-A 安装目录")
    )
    tk.Label(win, textvariable=status_var, fg="#FFD85A", bg="#141020",
             font=("Microsoft YaHei UI", 9)).pack(anchor="w", padx=20, pady=(10, 4))
    pbar = ttk.Progressbar(win, orient="horizontal", length=684, mode="determinate", maximum=100)
    pbar.pack(padx=18)

    # 日志框
    log_box = scrolledtext.ScrolledText(
        win, height=12, bg="#08060F", fg="#D8DCE8", font=("Consolas", 9),
        relief="flat", state="disabled"
    )
    log_box.pack(fill="both", expand=True, padx=18, pady=(10, 10))

    def append_log(text: str):
        def _do():
            log_box.configure(state="normal")
            log_box.insert("end", text + "\n")
            log_box.see("end")
            log_box.configure(state="disabled")
        win.after(0, _do)

    def set_progress(pct: int, msg: str):
        def _do():
            pbar["value"] = pct
            status_var.set(msg)
        win.after(0, _do)

    # 底部按钮
    btn_frm = tk.Frame(win, bg="#141020")
    btn_frm.pack(fill="x", padx=18, pady=(0, 14))

    start_btn = tk.Button(
        btn_frm, text="  开始转换为 3DS 游戏  ", font=("Microsoft YaHei UI", 10, "bold"),
        bg="#F23868", fg="#FFFFFF", activebackground="#FF5580", relief="flat", pady=6
    )
    start_btn.pack(side="right")

    tk.Label(
        btn_frm, text="仅使用本地正版文件转换 · 开源引擎不含原版版权素材",
        fg="#706A88", bg="#141020", font=("Microsoft YaHei UI", 8)
    ).pack(side="left", pady=6)

    def on_start():
        gdir = game_var.get().strip()
        odir = out_var.get().strip()
        mode = mode_var.get()

        ok, msg = validate_game_dir(gdir)
        if not ok:
            messagebox.showerror("目录校验失败", msg)
            return

        start_btn.configure(state="disabled", text="正在转换中，请稍候...")
        log_box.configure(state="normal")
        log_box.delete("1.0", "end")
        log_box.configure(state="disabled")

        def worker():
            try:
                res = convert_game(gdir, odir, mode, False, append_log, set_progress)
                win.after(0, lambda: (
                    start_btn.configure(state="normal", text="  开始转换为 3DS 游戏  "),
                    messagebox.showinfo("转换完成！", f"已成功生成：\n{res}\n\n请拷贝至 3DS SD 卡并用 FBI 安装！")
                ))
            except Exception as e:
                err_msg = str(e)
                append_log(f"\n[错误] {err_msg}")
                win.after(0, lambda: (
                    status_var.set("转换失败，请查看下方日志"),
                    start_btn.configure(state="normal", text="  开始转换为 3DS 游戏  "),
                    messagebox.showerror("转换失败", err_msg)
                ))

        threading.Thread(target=worker, daemon=True).start()

    start_btn.configure(command=on_start)
    win.mainloop()


def main():
    ap = argparse.ArgumentParser(description="VA-11 Hall-A 3DS 正版资源一键转换器")
    ap.add_argument("--game-dir", default=None, help="正版 VA-11 HALL-A 游戏目录（传入则以命令行模式运行）")
    ap.add_argument("--out-dir", default=os.path.join(ROOT_DIR, "output"), help="输出目录")
    ap.add_argument("--mode", choices=["cia", "3dsx"], default="cia", help="输出格式：cia 或 3dsx")
    ap.add_argument("--keep-temp", action="store_true", help="保留中间提取文件")
    args = ap.parse_args()

    if args.game_dir:
        convert_game(
            game_dir=args.game_dir,
            out_dir=args.out_dir,
            mode=args.mode,
            keep_temp=args.keep_temp,
            log_fn=print,
            progress_fn=lambda pct, msg: print(f"[{pct:3d}%] {msg}"),
        )
    else:
        launch_gui()


if __name__ == "__main__":
    main()
