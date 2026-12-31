# 一键打包独立单文件 All-in-One CIA (内置完整 RomFS，无需外置 SD 文件夹，FBI 直接安装开玩！)
$ErrorActionPreference = "Stop"

$root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$meta = Join-Path $root "meta"
$ciaTools = Join-Path $root "tools\cia_tools"
$makerom = Join-Path $ciaTools "makerom.exe"
$bannertool = Join-Path $ciaTools "windows-x86_64\bannertool.exe"
$romfsDir = Join-Path $root "sd_card_ready\3ds\va11halla"

if (-not (Test-Path (Join-Path $romfsDir "font\cn12.vfont"))) {
    Write-Error "未找到完整资源目录: $romfsDir"
    exit 1
}

Write-Host "[1/4] 编译最新 va11halla-3ds.elf (支持内置 RomFS + 独立 SD 存档) ..."
& powershell -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "build_3ds.ps1")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "[2/4] 确保图标与 Banner 资源就绪 ..."
if (-not (Test-Path (Join-Path $meta "icon.icn"))) {
    python (Join-Path $PSScriptRoot "make_cia_assets.py")
    & $bannertool makesmdh -s "VA-11 Hall-A" -l "VA-11 Hall-A: Cyberpunk Bartender Action" -p "Homebrew Dual-Screen Port" -i (Join-Path $meta "icon.png") -o (Join-Path $meta "icon.icn")
    & $bannertool makebanner -i (Join-Path $meta "banner.png") -a (Join-Path $meta "banner_audio.wav") -o (Join-Path $meta "banner.bnr")
}

Write-Host "[3/4] 生成内置 RomFS 专用 RSF 配置 ..."
$baseRsf = Get-Content (Join-Path $meta "va11halla.rsf") -Raw
$romfsPosix = $romfsDir -replace '\\', '/'
$standaloneRsfPath = Join-Path $meta "va11halla_allinone.rsf"
$standaloneRsf = $baseRsf + "`nRomFs:`n  RootPath: `"$romfsPosix`"`n"
[System.IO.File]::WriteAllText($standaloneRsfPath, $standaloneRsf, (New-Object System.Text.UTF8Encoding($false)))

Write-Host "[4/4] 使用 makerom 整合全部 354MB 游戏资源打包单文件 CIA（请稍候 10-30 秒）..."
$outCia = Join-Path $root "va11halla-3ds-allinone.cia"
& $makerom -f cia `
    -o $outCia `
    -DAPP_ENCRYPTED=false `
    -rsf $standaloneRsfPath `
    -target t `
    -exefslogo `
    -elf (Join-Path $root "va11halla-3ds.elf") `
    -icon (Join-Path $meta "icon.icn") `
    -banner (Join-Path $meta "banner.bnr")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$info = Get-Item $outCia
Write-Host "`n=========================================="
Write-Host "单文件整合 CIA 打包成功！"
Write-Host "文件路径: $($info.FullName)"
Write-Host "文件大小: $([math]::Round($info.Length/1MB, 2)) MB"
Write-Host "=========================================="
