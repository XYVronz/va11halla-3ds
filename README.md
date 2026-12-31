# VA-11 Hall-A: Cyberpunk Bartender Action — Nintendo 3DS 原生双屏移植项目

> **⚠️ 版权与合规声明**
> 本仓库**仅包含开源 C++ 3DS 引擎源代码与正版游戏资源转换程序**，**绝对不包含**任何《VA-11 Hall-A》原版图像、音乐、音效、剧本或 `.cia` 安装包。
> 您必须先在 [Steam](https://store.steampowered.com/app/447530/) / GOG / itch.io 购买并安装正版 PC 游戏，再使用本工具在本地将自己的正版文件一键转化为 Nintendo 3DS 可安装的 `.cia`（或 `.3dsx`），仅供个人学习与游玩。
> 原版游戏版权归 **Sukeban Games** 与 **Ysbryd Games** 所有。

---

## ✨ 移植特性（Old 3DS / New 3DS 全机型 60FPS 原生运行）

- **1:1 忠实还原双屏布局**：
  - **上屏 (400×240)**：原版吧台画面（含 `KIRIRIN Light` 霓虹灯、吧台电视 `NO SIGNAL` / `anna_channel`）、全部 37+ 角色立绘及眨眼/口型/表情、原版暗色凹槽对话框、全部过场插画与结局 CG。
  - **下屏 (320×240 触屏)**：1:1 原版像素裁切还原 **CALICOMP 1.1 调酒终端**（`栏位 1/2` 双槽、5 种基酒与 2×5 刻度方框、原版橙/粉/绿按钮、非点单灰阶待机态），一键切换 **原版蓝色 CALICOMP 酒谱窗口**（按名称 / 按口味 / 按种类 / 瓶装饮品，内置全部 24 张官方预渲染简体中文配方卡）。
  - **3DS 专属零遮挡「固定配方」**：在蓝框酒谱里找到配方后，可手动点击「固定配方」将其彩色精简公式钉在上屏黑框底行，既保留自己翻找酒谱的乐趣，又免去切屏背配方的烦恼。
- **完整原版剧情与无缝章节流程**：
  - 原版开机闪屏 → 三幕开场过场动画 → 动态主菜单（点「新游戏」弹出双白线零食提示窗）→ Anna 吧台梦境开局 → 惊醒进入 12月13日 Jill 公寓 → 教程热身无缝衔接全 19 天正篇、周日休息、中场休息、下班工资条与房租结算、多分支真结局后日谈、官中片尾制作人员滚动名单。
  - 完整包含 DLC 1.2 序章（柯基包场 3 篇）、Anna 番外线、自由调酒模式。
- **1:1 双屏 Jill 公寓 & 可手滑平板电脑**：
  - 上屏展示原版房间与实时叠加的 16 件已购家具、两行 Fore 吐槽对话与存款。
  - 下屏居中还原原版触屏平板（Boss & Me 锁屏 → 原版品红条纹磁贴桌面按天数逐步解锁 → 手指直接上下拖拽阅读 61 篇《增强之眼》长图文、25 篇 Danger/u/ 讨论串、7 篇 Kira\*Miki 博客、商店、Life Backup 1.1 存档）。
  - 购入游戏卡带后完整解锁可玩 60FPS **《模型战士朱丽安 (Model Warrior Julianne)》** 原版横版弹幕小游戏。
- **完整原声音乐与独立 SD 存档**：
  - NDSP 硬件 4 通道解码：80 首原版 OST 点唱机实时流式播放 + 40 个交互音效并发播放。
  - 支持 Old 3DS 64MB 内存模式，单文件整合 `.cia` 自动将存档写入 `sdmc:/3ds/va11halla_saves/`。

---

## 🚀 普通玩家：一键将 PC 正版转换为 3DS CIA（无需安装 devkitPro）

### 准备工作
1. 一台已安装正版 **PC 中文版《VA-11 Hall-A》**（Steam 1.2+，包含 `data.win` 与 `scripts/chn/`）的 Windows 电脑。
2. 安装 **Python 3.10+**（安装时请勾选 `Add Python to PATH`）。
3. 从本仓库右侧 **Releases** 页面下载最新的 `VA11HallA-3DS-Converter-Win64.zip` 并解压。

### 转换步骤
1. 双击运行解压目录中的 **`一键转换正版为CIA.bat`**（首次运行会自动安装 `Pillow` 依赖并打开图形界面）。
2. 工具会自动扫描并填入您电脑上的 Steam `VA-11 HALL-A` 目录（也可点击「浏览...」手动选择）。
3. 选择输出格式：
   - **单文件整合 CIA（推荐）**：生成单个 `va11halla-3ds.cia`（约 370 MB），直接拷进 3DS SD 卡用 **FBI** 安装到主桌面即可运行，无需 Homebrew Launcher。
   - **3DSX + SD 卡资源包**：适用于 Homebrew Launcher 或 PC 端 **Azahar / Citra** 模拟器测试。
4. 点击 **「开始转换为 3DS 游戏」**，等待约 1~2 分钟即可完成！（首次转换会自动下载开源打包工具 `makerom` 与 `bannertool`）

### 命令行模式（可选）
```bash
python VA11HallA_3DS_Converter.py --game-dir "你的\VA-11 HALL-A\目录" --out-dir "./output" --mode cia
```

---

## 🎮 3DS 按键说明

| 按键 / 触屏 | 功能说明 |
| :--- | :--- |
| **A 键** | 推进对话 / 确认 / 公寓中快捷去酒吧上班 |
| **B 键** | 跳过打字机或开场动画 / 返回上一级页面 |
| **X 键** | 一键开关下屏蓝色 CALICOMP 1.1 酒谱窗口 |
| **Y 键** | 快捷重做（清空当前摇酒壶栏位） |
| **L 键** | 打开 / 关闭上屏历史对话记录（方向键上下翻阅） |
| **R 键** | 快捷切换下一首原声 BGM |
| **下屏触屏** | 调酒加料、摇酒/调和、查酒谱与固定配方、滑动阅读平板长图文、存档与点唱机 |
| **START 键** | 安全退出游戏返回 3DS 主菜单 |

---

## 🛠️ 开发者：从源码编译 3DS 引擎

本项目采用原生 C++17 + `libctru` + `citro3d` + `citro2d` + `libvorbisidec (Tremor)` 编写，不依赖 GameMaker 运行时。

### 环境依赖
- [devkitPro](https://devkitpro.org/) (`devkitARM`, `libctru`, `citro3d`, `citro2d`, `3dstools`, `3ds-libogg`, `3ds-libvorbisidec`)
- Windows 下可通过 MSYS2 + `tools/setup_dkp_msys2.sh` 配置环境，详见 `Makefile`。

### 编译命令
```bash
# Linux / macOS / MSYS2
make ENABLE_OGG=1 -j$(nproc)

# Windows PowerShell 一键编译
powershell -ExecutionPolicy Bypass -File tools/build_3ds.ps1

# 打包不含版权素材的 GitHub Release 转换器压缩包
powershell -ExecutionPolicy Bypass -File tools/make_github_release.ps1
```

---

## 📂 仓库目录结构

```text
├── source/                     # 纯净自研 3DS C++ 引擎源码
│   ├── main.cpp                # 场景状态机与主循环
│   ├── engine/                 # 贴图加载器、点阵中文字库、OGG音频、配方引擎、剧本VM、存档、调酒UI
│   └── scene/                  # 标题/开场动画、Jill公寓平板、酒吧营业、朱丽安弹幕小游戏
├── tools/                      # Python 本地正版资源提取、PICA200纹理编码与字库烘焙工具
├── meta/va11halla.rsf          # Old/New 3DS 兼容的 CIA 打包配置模板
├── VA11HallA_3DS_Converter.py  # 图形化/命令行正版转 CIA 一键转换器
├── 一键转换正版为CIA.bat        # Windows 双击启动脚本
├── Makefile                    # devkitARM 构建文件
└── .github/workflows/build.yml # GitHub Actions 自动编译开源内核
```
