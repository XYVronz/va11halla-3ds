# 一键将 va11halla-3ds.elf 打包成可直接通过 FBI 安装到 Old 3DS 桌面的 va11halla-3ds.cia
$ErrorActionPreference = "Stop"

$root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$meta = Join-Path $root "meta"
$ciaTools = Join-Path $root "tools\cia_tools"
$makerom = Join-Path $ciaTools "makerom.exe"
$bannertool = Join-Path $ciaTools "windows-x86_64\bannertool.exe"

if (-not (Test-Path (Join-Path $root "va11halla-3ds.elf"))) {
    Write-Host "[0/3] 未检测到 va11halla-3ds.elf，先执行编译..."
    & powershell -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "build_3ds.ps1")
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

Write-Host "[1/3] 生成 3DS 桌面图标与 Banner 素材..."
python (Join-Path $PSScriptRoot "make_cia_assets.py")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "[2/3] 使用 bannertool 生成 .icn 与 .bnr ..."
& $bannertool makesmdh `
    -s "VA-11 Hall-A" `
    -l "VA-11 Hall-A: Cyberpunk Bartender Action" `
    -p "Homebrew Dual-Screen Port" `
    -i (Join-Path $meta "icon.png") `
    -o (Join-Path $meta "icon.icn")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& $bannertool makebanner `
    -i (Join-Path $meta "banner.png") `
    -a (Join-Path $meta "banner_audio.wav") `
    -o (Join-Path $meta "banner.bnr")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "[3/3] 使用 makerom 打包 va11halla-3ds.cia ..."
$outCia = Join-Path $root "va11halla-3ds.cia"
& $makerom -f cia `
    -o $outCia `
    -DAPP_ENCRYPTED=false `
    -rsf (Join-Path $meta "va11halla.rsf") `
    -target t `
    -exefslogo `
    -elf (Join-Path $root "va11halla-3ds.elf") `
    -icon (Join-Path $meta "icon.icn") `
    -banner (Join-Path $meta "banner.bnr")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

# 同步复制到 sd_card_ready/cias/ 方便 FBI 直接安装
$sdCias = Join-Path $root "sd_card_ready\cias"
New-Item -ItemType Directory -Force -Path $sdCias | Out-Null
Copy-Item $outCia (Join-Path $sdCias "va11halla-3ds.cia") -Force

$info = Get-Item $outCia
Write-Host "`n打包成功！产物: $($info.FullName) ($([math]::Round($info.Length/1KB, 1)) KB)"
Write-Host "已同步至: $(Join-Path $sdCias 'va11halla-3ds.cia')"
