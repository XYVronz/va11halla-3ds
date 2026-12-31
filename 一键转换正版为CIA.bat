@echo off
chcp 65001 >nul
title VA-11 Hall-A 3DS Converter
cd /d "%~dp0"

set "PY_CMD="
where python >nul 2>nul
if not errorlevel 1 set "PY_CMD=python"
if "%PY_CMD%"=="" where py >nul 2>nul
if "%PY_CMD%"=="" if not errorlevel 1 set "PY_CMD=py -3"
if "%PY_CMD%"=="" goto :no_python

%PY_CMD% -c "import PIL" >nul 2>nul
if not errorlevel 1 goto :run_gui

echo 首次运行：正在自动安装图像处理依赖 Pillow ...
%PY_CMD% -m pip install --upgrade pillow
if errorlevel 1 goto :pip_fail

:run_gui
echo 正在启动 VA-11 Hall-A 3DS 正版转换器图形界面...
%PY_CMD% "%~dp0VA11HallA_3DS_Converter.py"
if errorlevel 1 goto :run_fail
exit /b 0

:no_python
echo [错误] 未检测到 Python 3！
echo 请先下载安装 Python 3.10+ : https://www.python.org/downloads/
echo 安装时务必勾选 Add Python to PATH，然后重新运行本脚本。
pause
exit /b 1

:pip_fail
echo [错误] Pillow 自动安装失败，请尝试手动运行: pip install pillow
pause
exit /b 1

:run_fail
echo.
echo [错误] 转换器异常退出，请查看上方报错信息。
pause
exit /b 1
