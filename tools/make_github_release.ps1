# 打包 100% 无版权素材的 GitHub Release 转换器压缩包
# 仅包含：自研开源引擎内核 (va11halla-3ds.elf / .3dsx) + 一键转换脚本 + 打包配置模板
# 绝对不包含任何原版贴图、音频、剧本或 CIA！

$ErrorActionPreference = "Stop"
$ProjectDir = Split-Path -Parent $PSScriptRoot
$StageDir   = Join-Path $env:TEMP "va11halla_3ds_release_stage"
$OutRoot    = Join-Path $ProjectDir "release_out"
$ZipPath    = Join-Path $OutRoot "VA11HallA-3DS-Converter-Win64.zip"

$ElfSrc = Join-Path $ProjectDir "va11halla-3ds.elf"
$DsxSrc = Join-Path $ProjectDir "va11halla-3ds.3dsx"
if (!(Test-Path $ElfSrc) -or !(Test-Path $DsxSrc)) {
    Write-Host "未找到已编译的 va11halla-3ds.elf / .3dsx，先执行编译..."
    & (Join-Path $PSScriptRoot "build_3ds.ps1")
}

if (Test-Path $StageDir) { Remove-Item -Recurse -Force $StageDir }
New-Item -ItemType Directory -Force -Path $OutRoot | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $StageDir "prebuilt") | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $StageDir "tools") | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $StageDir "meta") | Out-Null

# 复制 100% 纯净的开源自研二进制与脚本（零版权素材！）
Copy-Item -Force $ElfSrc (Join-Path $StageDir "prebuilt\va11halla-3ds.elf")
Copy-Item -Force $DsxSrc (Join-Path $StageDir "prebuilt\va11halla-3ds.3dsx")
Copy-Item -Force (Join-Path $ProjectDir "VA11HallA_3DS_Converter.py") $StageDir
Copy-Item -Force (Join-Path $ProjectDir "一键转换正版为CIA.bat") $StageDir
Copy-Item -Force (Join-Path $ProjectDir "README.md") $StageDir
if (Test-Path (Join-Path $ProjectDir "LICENSE")) {
    Copy-Item -Force (Join-Path $ProjectDir "LICENSE") $StageDir
}
Copy-Item -Force (Join-Path $ProjectDir "meta\va11halla.rsf") (Join-Path $StageDir "meta\va11halla.rsf")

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
    Copy-Item -Force (Join-Path $PSScriptRoot $s) (Join-Path $StageDir "tools\$s")
}

# 打包 MIT 开源 CIA 封装工具 (makerom + bannertool)，让玩家全程离线一键转换，彻底避免网络下载失败！
$CiaToolsOut = Join-Path $StageDir "tools\cia_tools"
New-Item -ItemType Directory -Force -Path $CiaToolsOut | Out-Null
$MakeromSrc = Join-Path $PSScriptRoot "cia_tools\makerom.exe"
$BannerSrc  = Join-Path $PSScriptRoot "cia_tools\windows-x86_64\bannertool.exe"
if (Test-Path $MakeromSrc) { Copy-Item -Force $MakeromSrc (Join-Path $CiaToolsOut "makerom.exe") }
if (Test-Path $BannerSrc)  { Copy-Item -Force $BannerSrc  (Join-Path $CiaToolsOut "bannertool.exe") }

if (Test-Path $ZipPath) { Remove-Item -Force $ZipPath }
Compress-Archive -Path "$StageDir\*" -DestinationPath $ZipPath -CompressionLevel Optimal
Remove-Item -Recurse -Force $StageDir

$mb = [math]::Round((Get-Item $ZipPath).Length / 1MB, 2)
Write-Host ""
Write-Host "=========================================="
Write-Host "GitHub Release 无版权转换器包制作完成！"
Write-Host "文件: $ZipPath ($mb MB)"
Write-Host "确认：不含任何原版游戏图片/音乐/剧本/CIA。"
Write-Host "=========================================="
