# 一键调用 MSYS2 + devkitPro 编译 va11halla-3ds.3dsx
param(
    [switch]$Clean,
    [switch]$NoOgg
)

$msysBash = "C:\msys64\usr\bin\bash.exe"
if (-not (Test-Path $msysBash)) {
    Write-Error "未找到 C:\msys64\usr\bin\bash.exe，请先安装 MSYS2。"
    exit 1
}

$projDir = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$drive = $projDir.Substring(0, 1).ToLower()
$rest = $projDir.Substring(2) -replace '\\', '/'
$msysProj = "/$drive$rest"

$makeFlags = if ($NoOgg) { "" } else { "ENABLE_OGG=1" }
$cmd = "export DEVKITPRO=/opt/devkitpro DEVKITARM=/opt/devkitpro/devkitARM PATH=/opt/devkitpro/tools/bin:/opt/devkitpro/devkitARM/bin:/usr/bin:`$PATH; cd '$msysProj'; "
if ($Clean) { $cmd += "make clean && " }
$cmd += "make $makeFlags"

& $msysBash -lc $cmd
exit $LASTEXITCODE
