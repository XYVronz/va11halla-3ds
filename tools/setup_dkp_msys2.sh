#!/usr/bin/env bash
set -euo pipefail

echo "[1/4] 初始化 devkitPro PGP 密钥..."
pacman-key --init
pacman-key --recv BC26F752D25B92CE272E0F44F7FD5492264BB9D0 --keyserver keyserver.ubuntu.com || \
pacman-key --recv BC26F752D25B92CE272E0F44F7FD5492264BB9D0 --keyserver keys.openpgp.org || true
pacman-key --lsign BC26F752D25B92CE272E0F44F7FD5492264BB9D0 || true

echo "[2/4] 安装 devkitpro-keyring..."
pacman -U --noconfirm https://pkg.devkitpro.org/devkitpro-keyring.pkg.tar.zst || \
pacman -U --noconfirm https://pkg.devkitpro.org/devkitpro-keyring.pkg.tar.xz || true

echo "[3/4] 配置 /etc/pacman.conf 的 devkitPro 仓库..."
if ! grep -q '^\[dkp-libs\]' /etc/pacman.conf; then
cat << 'EOF' >> /etc/pacman.conf

[dkp-libs]
Server = https://pkg.devkitpro.org/packages

[dkp-windows]
Server = https://pkg.devkitpro.org/packages/windows/$arch/
EOF
fi

echo "[4/4] 安装 make、3ds-dev 与 3ds-libvorbisidec..."
pacman -Sy --noconfirm --needed make 3ds-dev 3ds-libvorbisidec

echo "=== devkitPro 3DS 工具链安装完成！ ==="
ls -la /opt/devkitpro/devkitARM/bin/arm-none-eabi-g++.exe
