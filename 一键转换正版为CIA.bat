@echo off
chcp 65001 >nul
title VA-11 Hall-A 3DS 正版资源一键转换器
cd /d "%~dp0"

where python >nul 2>nul
if errorlevel 1 (
    echo [错误] 未检测到 Python 3！
    echo 请先安装 Python 3.10+ (https://www.python.org/downloads/) 并勾选 "Add Python to PATH"。
    pause
    exit /b 1
)

python -c "import PIL" >nul 2>nul
if errorlevel 1 (
    echo 首次运行：正在自动安装图像处理依赖 Pillow ...
    python -m pip install --upgrade pillow
    if errorlevel 1 (
        echo [错误] Pillow 安装失败，请手动执行: pip install pillow
        pause
        exit /b 1
    )
)

python "%~dp0VA11HallA_3DS_Converter.py"
if errorlevel 1 pause
