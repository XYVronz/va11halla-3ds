# VA-11 Hall-A 3DS (Beta / 早期测试版)

《VA-11 Hall-A: Cyberpunk Bartender Action》的 Nintendo 3DS 原生双屏移植引擎与本地正版转换工具。

> **测试状态说明**：本项目目前处于早期测试阶段（Beta），已完成核心流程与素材管线移植，但**全 19 天主线及全部支线结局尚未完成完整通关测试**，游玩过程中仍可能遇到立绘错位、脚本跳转或界面细节问题，欢迎提交 Issue 反馈。

## 运行截图

| 3DS LL 实机运行 | Azahar 模拟器双屏画面 |
| :---: | :---: |
| <img src="docs/screenshots/3ds_ll_photo.jpg" width="360" alt="3DS LL 实机运行画面" /> | <img src="docs/screenshots/azahar_dual_screen.jpg" width="460" alt="Azahar 模拟器双屏画面" /> |

## 版权说明

本仓库仅包含自研 3DS C++ 引擎源码与本地资源转换脚本，不包含任何《VA-11 Hall-A》原版图像、音频、剧本或 CIA 文件。原版游戏版权归 Sukeban Games 与 Ysbryd Games 所有。

使用本工具前，请自行通过 Steam / GOG / itch.io 购买并安装 PC 官方中文版（1.2+），再在本地将正版文件转换为 3DS 可用格式，仅供个人游玩。

## 功能说明

- 基于 C++17 + `libctru` / `citro3d` / `citro2d` / `libvorbisidec` 原生编写，支持 Old 3DS（64MB 内存模式）与 New 3DS / 3DS LL。
- 上屏（400x240）：原版吧台场景（含电视信号画面）、角色立绘与眨眼/口型/表情、对话框、过场插画与结局 CG。
- 下屏（320x240 触屏）：按原版像素还原 CALICOMP 1.1 调酒终端（双栏位切换、五种基酒与刻度槽、非点单灰阶待机态），支持一键切换原版蓝框酒谱窗口（按名称 / 按口味 / 按种类 / 瓶装饮品，内置 24 张官方简体中文配方卡）。
- 配方固定功能：查酒谱时可手动点击「固定配方」，将当前查看的配方精简显示在上屏对话框底行，方便双屏对照调酒；上酒后自动解除。
- 完整主线与附加内容：包含开机闪屏、开场三幕动画、动态主菜单、Anna 开局、Jill 公寓（触屏平板、新闻/Danger/u//Miki 博客长图拖拽阅读、商店、家具叠层、按天数解锁应用及《Model Warrior Julianne》弹幕小游戏）、全 19 天正篇、DLC 1.2 序章、多结局后日谈与片尾名单。
- 音频与存档：NDSP 硬件流式播放全部 80 首 OST 与 40 个音效；单文件整合 CIA 运行时自动将存档写入 `sdmc:/3ds/va11halla_saves/`。

## 转换步骤（Windows）

普通用户无需安装 devkitPro，直接使用 Releases 里的转换器包即可：

1. 安装 Python 3.10+（安装时勾选 `Add Python to PATH`），并确保本机已安装 PC 官方中文版《VA-11 Hall-A》。
2. 前往右侧 **Releases** 下载 `VA11HallA-3DS-Converter-Win64.zip` 并解压。
3. 双击运行 **`一键转换正版为CIA.bat`**（Release 压缩包已内置开源工具 `makerom` 与 `bannertool`，转换全程离线进行，无需联网下载）。
4. 确认自动识别出的正版目录（或手动浏览选择包含 `data.win` 的目录），选择输出格式并点击开始转换：
   - **单文件整合 CIA**：输出 `va11halla-3ds.cia`（约 370 MB），拷入 3DS SD 卡后用 FBI 安装即可。
   - **3DSX + SD 卡资源包**：适用于 Homebrew Launcher 或 Azahar / Citra 模拟器。

也可以直接用命令行转换：

```bash
python VA11HallA_3DS_Converter.py --game-dir "你的\VA-11 HALL-A\目录" --out-dir "./output" --mode cia
```

## 操作说明

| 按键 / 触屏 | 说明 |
| :--- | :--- |
| A | 推进对话 / 确认 / 公寓中直接去酒吧上班 |
| B | 跳过打字机或开场动画 / 返回上一级 |
| X | 切换下屏调酒终端与蓝框酒谱窗口 |
| Y | 清空当前摇酒壶栏位（重做） |
| L | 打开 / 关闭上屏历史对话记录（方向键上下翻阅） |
| R | 切换下一首点唱机曲目 |
| 下屏触屏 | 调酒操作、查酒谱与固定配方、滑动阅读平板长图、存档与设置 |
| START | 退出游戏 |

## 从源码编译

需要 devkitPro 环境（`devkitARM`, `libctru`, `citro3d`, `citro2d`, `3dstools`, `3ds-libogg`, `3ds-libvorbisidec`）。

```bash
# Linux / macOS / MSYS2
make ENABLE_OGG=1 -j$(nproc)

# Windows PowerShell 编译
powershell -ExecutionPolicy Bypass -File tools/build_3ds.ps1

# 打包不含原版素材的 Release 转换器压缩包
powershell -ExecutionPolicy Bypass -File tools/make_github_release.ps1
```

## 目录结构

```text
source/                     3DS C++ 引擎与各场景源码
tools/                      本地正版素材提取、PICA200 纹理编码与字库构建脚本
meta/va11halla.rsf          CIA 打包配置模板
VA11HallA_3DS_Converter.py  图形化 / 命令行正版转 CIA 工具
一键转换正版为CIA.bat        Windows 启动脚本
Makefile                    devkitARM 构建文件
```
