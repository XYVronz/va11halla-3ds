#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
3DS PICA200 硬件纹理编码器 (.vtex)
将 PIL 图像转为 3DS GPU 原生可读的 Morton 8x8 Swizzle 纹理，
3DS 端仅需 fread 到 linearAlloc 内存即可直接提交给 C3D_Tex 渲染，
无需在 Old 3DS 上进行 PNG 解码，零加载卡顿、极低内存占用。
"""

import struct
from PIL import Image

VTEX_MAGIC = b"VTEX"
VTEX_VERSION = 1

FMT_RGBA8 = 0      # GPU_RGBA8 (4 bytes/pixel, 字节序 A, B, G, R)
FMT_RGBA5551 = 1   # GPU_RGBA5551 (2 bytes/pixel, 省 50% 显存)
FMT_A4 = 2         # GPU_A4 (0.5 byte/pixel, 用于点阵字库，省 87.5% 显存)

# PICA200 8x8 Tile 内 Morton Z-order 查找表：index (0..63) -> (x, y)
MORTON_XY = []
for _idx in range(64):
    _x = (_idx & 1) | ((_idx >> 1) & 2) | ((_idx >> 2) & 4)
    _y = ((_idx >> 1) & 1) | ((_idx >> 2) & 2) | ((_idx >> 3) & 4)
    MORTON_XY.append((_x, _y))


def next_pow2(n: int, min_val: int = 8) -> int:
    v = min_val
    while v < n:
        v <<= 1
    return v


def encode_rgba_to_pica(img: Image.Image, fmt: int = FMT_RGBA5551) -> tuple[bytes, int, int]:
    """将 PIL RGBA 图像填充到 2 的幂尺寸、Y 轴翻转并做 8x8 Morton Swizzle。"""
    if img.mode != "RGBA":
        img = img.convert("RGBA")

    orig_w, orig_h = img.size
    tex_w = next_pow2(orig_w, 8)
    tex_h = next_pow2(orig_h, 8)
    if tex_w > 1024 or tex_h > 1024:
        raise ValueError(f"纹理尺寸 {tex_w}x{tex_h} 超过 3DS PICA200 1024x1024 上限")

    # 创建 2 的幂画布，将原图放在左上角 (0, 0)
    # PICA200 硬件纹理内存第 0 行即对应 v=1.0（图像顶部），直接按从上到下顺序 Swizzle，无需翻转
    canvas = Image.new("RGBA", (tex_w, tex_h), (0, 0, 0, 0))
    canvas.paste(img, (0, 0))

    raw = canvas.tobytes()

    tiles_x = tex_w // 8
    tiles_y = tex_h // 8

    if fmt == FMT_RGBA8:
        out = bytearray(tex_w * tex_h * 4)
        pos = 0
        for ty in range(tiles_y):
            base_y = ty * 8
            for tx in range(tiles_x):
                base_x = tx * 8
                for lx, ly in MORTON_XY:
                    src = ((base_y + ly) * tex_w + (base_x + lx)) * 4
                    r = raw[src]
                    g = raw[src + 1]
                    b = raw[src + 2]
                    a = raw[src + 3]
                    # GPU_RGBA8 小端内存中按 A, B, G, R 存放
                    out[pos] = a
                    out[pos + 1] = b
                    out[pos + 2] = g
                    out[pos + 3] = r
                    pos += 4
        return bytes(out), tex_w, tex_h

    elif fmt == FMT_RGBA5551:
        out = bytearray(tex_w * tex_h * 2)
        pos = 0
        for ty in range(tiles_y):
            base_y = ty * 8
            for tx in range(tiles_x):
                base_x = tx * 8
                for lx, ly in MORTON_XY:
                    src = ((base_y + ly) * tex_w + (base_x + lx)) * 4
                    r = raw[src] >> 3
                    g = raw[src + 1] >> 3
                    b = raw[src + 2] >> 3
                    a = 1 if raw[src + 3] >= 128 else 0
                    val = (r << 11) | (g << 6) | (b << 1) | a
                    out[pos] = val & 0xFF
                    out[pos + 1] = (val >> 8) & 0xFF
                    pos += 2
        return bytes(out), tex_w, tex_h

    elif fmt == FMT_A4:
        out = bytearray((tex_w * tex_h) // 2)
        pos = 0
        for ty in range(tiles_y):
            base_y = ty * 8
            for tx in range(tiles_x):
                base_x = tx * 8
                for i in range(0, 64, 2):
                    lx0, ly0 = MORTON_XY[i]
                    lx1, ly1 = MORTON_XY[i + 1]
                    a0 = raw[((base_y + ly0) * tex_w + (base_x + lx0)) * 4 + 3] >> 4
                    a1 = raw[((base_y + ly1) * tex_w + (base_x + lx1)) * 4 + 3] >> 4
                    out[pos] = (a0 & 0xF) | ((a1 & 0xF) << 4)
                    pos += 1
        return bytes(out), tex_w, tex_h

    else:
        raise ValueError(f"不支持的纹理格式: {fmt}")


def save_vtex(
    img: Image.Image,
    out_path: str,
    fmt: int = FMT_RGBA5551,
    origin_x: int = 0,
    origin_y: int = 0,
) -> tuple[int, int, int]:
    """将单帧 PIL 图像编码并写入 .vtex 文件，返回 (tex_w, tex_h, byte_size)。"""
    orig_w, orig_h = img.size
    pixel_data, tex_w, tex_h = encode_rgba_to_pica(img, fmt=fmt)
    # 头部共 24 字节: magic(4s), ver(H), fmt(H), orig_w(H), orig_h(H), tex_w(H), tex_h(H), origin_x(h), origin_y(h), data_size(I)
    header = struct.pack(
        "<4sHHHHHHhhI",
        VTEX_MAGIC,
        VTEX_VERSION,
        fmt,
        orig_w,
        orig_h,
        tex_w,
        tex_h,
        origin_x,
        origin_y,
        len(pixel_data),
    )
    with open(out_path, "wb") as f:
        f.write(header)
        f.write(pixel_data)
    return tex_w, tex_h, len(header) + len(pixel_data)
