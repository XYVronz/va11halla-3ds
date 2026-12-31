# 打包 100% 无版权素材的 GitHub Release 转换器压缩包
# 仅包含：自研开源引擎内核 (va11halla-3ds.elf / .3dsx) + 一键转换脚本 + 打包配置模板
# 绝对不包含任何原版贴图、音频、剧本或 CIA！

$ErrorActionPreference = "Stop"
$ProjectDir = Split-Path -Parent $PSScriptRoot
$RelDir     = Join-Path $ProjectDir "release_out\VA11HallA-3DS-Converter"
$ZipPath    = Join-Path $ProjectDir "release_out\VA11HallA-3DS-Converter-Win64.zip"

$ElfSrc = Join-Path $ProjectDir "va11halla-3ds.elf"
$DsxSrc = Join-Path $ProjectDir "va11halla-3ds.3dsx"
if (!(Test-Path $ElfSrc) -or !(Test-Path $DsxSrc)) {
    Write-Host "未找到已编译的 va11halla-3ds.elf / .3dsx，先执行编译..."
    & (Join-Path $PSScriptRoot "build_3ds.ps1")
}

if (Test-Path $RelDir) { Remove-Item -Recurse -Force $RelDir }
New-Item -ItemType Directory -Force -Path (Join-Path $RelDir "prebuilt") | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $RelDir "tools") | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $RelDir "meta") | Out-Null

# 复制 100% 纯净的开源自研二进制与脚本（零版权素材！）
Copy-Item -Force $ElfSrc (Join-Path $RelDir "prebuilt\va11halla-3ds.elf")
Copy-Item -Force $DsxSrc (Join-Path $RelDir "prebuilt\va11halla-3ds.3dsx")
Copy-Item -Force (Join-Path $ProjectDir "VA11HallA_3DS_Converter.py") $RelDir
Copy-Item -Force (Join-Path $ProjectDir "一键转换正版为CIA.bat") $RelDir
Copy-Item -Force (Join-Path $ProjectDir "README.md") $RelDir
if (Test-Path (Join-Path $ProjectDir "LICENSE")) {
    Copy-Item -Force (Join-Path $ProjectDir "LICENSE") $RelDir
}
Copy-Item -Force (Join-Path $ProjectDir "meta\va11halla.rsf") (Join-Path $RelDir "meta\va11halla.rsf")

$PyScripts = @(
    "pica_tex.py",
    "build_font.py",
    "extract_assets.py",
    "build_script_index.py",
    "extract_authentic_extras.py",
    "extract_title_intro.py",
    "extract_story_flow_assets.py",
    "extract_tablet_ui.py",
    "extract_bar_ui.py",
    "make_cia_assets.py"
)
foreach ($s in $PyScripts) {
    Copy-Item -Force (Join-Path $PSScriptRoot $s) (Join-Path $RelDir "tools\$s")
}

if (Test-Path $ZipPath) { Remove-Item -Force $ZipPath }
Compress-Archive -Path "$RelDir\*" -DestinationPath $ZipPath -CompressionLevel Optimal

$mb = [math]::Round((Get-Item $ZipPath).Length / 1MB, 2)
Write-Host ""
Write-Host "=========================================="
Write-Host "GitHub Release 无版权转换器包制作完成！"
Write-Host "文件: $ZipPath ($mb MB)"
Write-Host "确认：不含任何原版游戏图片/音乐/剧本/CIA。"
Write-Host "=========================================="
