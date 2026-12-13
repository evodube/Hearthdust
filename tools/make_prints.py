# Hearthdust - makes the footprint decal textures (our own art, nothing of Bethesda's):
#   data/textures/Hearthdust/print_l.dds, print_r.dds      white, the print in the alpha (the decal's colour tints it)
#   data/textures/Hearthdust/print_l_n.dds, print_r_n.dds  normal maps: the pressed sole and the dust pushed up round it
# Uncompressed BGRA8 with mipmaps. Toes point up the texture; the left foot's big toe is on its right.
#   python3 tools/make_prints.py
import os
import struct

import numpy as np

W, H = 128, 256
OUT = os.path.join(os.path.dirname(__file__), "..", "data", "textures", "Hearthdust")
rng = np.random.default_rng(7)


def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def ellipse_sd(x, y, cx, cy, rx, ry, angle=0.0):
    """roughly signed distance (pixels) to an ellipse: negative inside"""
    c, s = np.cos(angle), np.sin(angle)
    dx, dy = x - cx, y - cy
    u, v = c * dx + s * dy, -s * dx + c * dy
    k = np.sqrt((u / rx) ** 2 + (v / ry) ** 2)
    return (k - 1.0) * min(rx, ry)


def smin(a, b, k):
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0.0, 1.0)
    return b * (1 - h) + a * h - k * h * (1 - h)


def noise(scale, octaves=4):
    """value noise, tiled smooth, 0..1"""
    out = np.zeros((H, W))
    amp, total = 1.0, 0.0
    for o in range(octaves):
        n = max(2, int(scale * 2**o))
        g = rng.random((n + 2, n * W // H + 3))
        ys = np.linspace(0, n, H)
        xs = np.linspace(0, n * W / H, W)
        y0, x0 = ys.astype(int), xs.astype(int)
        fy, fx = smoothstep(0, 1, ys - y0)[:, None], smoothstep(0, 1, xs - x0)[None, :]
        a = g[y0][:, x0]
        b = g[y0][:, x0 + 1]
        c = g[y0 + 1][:, x0]
        d = g[y0 + 1][:, x0 + 1]
        out += amp * ((a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy)
        total += amp
        amp *= 0.5
    return out / total


def left_print():
    y, x = np.mgrid[0:H, 0:W].astype(float)
    y = H - 1 - y  # y up: toes at the top
    grain = noise(10)
    ragged = noise(18, 3)
    # a leather boot's sole: a broad forefoot leaning to the big toe (right, for a left foot), the arch cut in on the
    # inner side so the waist leans out, and a heel a little narrower than the forefoot
    fore = ellipse_sd(x, y, 66, 176, 37, 50, angle=-0.12)
    toe = ellipse_sd(x, y, 72, 208, 29, 27, angle=-0.25)
    waist = ellipse_sd(x, y, 56, 118, 28, 38, angle=0.08)
    heel = ellipse_sd(x, y, 60, 58, 31, 33)
    sole = smin(smin(fore, toe, 12), smin(waist, heel, 16), 16)
    arch = ellipse_sd(x, y, 106, 104, 26, 34, angle=0.0)  # the inner arch never touches the floor
    sole = smin(-smin(-sole, arch + 4.0, 10), 1e9, 1)  # a soft curve, not a notch
    sole += (ragged - 0.5) * 3.5  # dust doesn't hold a clean edge
    inside = smoothstep(1.5, -1.5, sole)
    rim = np.exp(-((sole - 3.0) ** 2) / 8.0) * (0.5 + ragged)  # dust pushed up just outside the edge, unevenly

    # pressure: the ball of the foot and the heel press hardest, the waist barely touches
    ball = smoothstep(34, 0, np.hypot(x - 72, y - 180))
    heelp = smoothstep(30, 0, np.hypot(x - 60, y - 56))
    press = 0.45 + 0.55 * np.maximum(ball, heelp)
    # a worn welt just inside the edge, faint, and a few scuffs where the sole flexes
    welt = np.exp(-((sole + 5.0) ** 2) / 3.0) * (0.5 + 0.5 * grain)
    scuff = smoothstep(0.62, 0.8, noise(24, 2)) * smoothstep(135, 160, y) * smoothstep(215, 190, y)

    speck = rng.random((H, W)) ** 8
    alpha = inside * (0.34 * press + 0.20 * grain - 0.08 * welt - 0.10 * scuff) + 0.30 * rim * (0.5 + 0.5 * grain)
    alpha = np.clip(alpha + 0.12 * speck * (inside + rim), 0, 1)
    alpha *= smoothstep(-2, 18, y) * smoothstep(H + 2, H - 26, y)
    lum = np.clip(0.80 + 0.20 * grain - 0.12 * speck, 0, 1)

    # height for the normal map: the sole pressed in (deepest at the ball and heel), the rim raised, a faint welt
    height = -0.9 * inside * press + 0.7 * rim + 0.15 * welt * inside + 0.25 * grain * (inside + 0.5 * rim)
    return lum, alpha, height


def normals(height, strength=2.0):
    gy, gx = np.gradient(height)
    gy = -gy  # rows run down the image; the texture's v runs up
    n = np.dstack([-gx * strength, -gy * strength, np.ones_like(height)])
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    return (n * 0.5 + 0.5)


def mips(rgba):
    out = [rgba]
    while out[-1].shape[0] > 1 and out[-1].shape[1] > 1:
        a = out[-1]
        out.append(0.25 * (a[0::2, 0::2] + a[1::2, 0::2] + a[0::2, 1::2] + a[1::2, 1::2]))
    return out


def write_dds(path, rgba, keep_alpha_coverage=True):
    levels = mips(rgba)
    h, w = rgba.shape[:2]
    flags = 0x1 | 0x2 | 0x4 | 0x1000 | 0x20000 | 0x8  # caps, height, width, pixelformat, mipmapcount, pitch
    header = struct.pack(
        "<4sIIIIIII44x", b"DDS ", 124, flags, h, w, w * 4, 0, len(levels)
    )
    # pixel format: 32 bpp, RGB + alpha, BGRA in memory
    pf = struct.pack("<II4sIIIII", 32, 0x41, b"\0\0\0\0", 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000)
    caps = struct.pack("<IIII4x", 0x1000 | 0x8 | 0x400000, 0, 0, 0)
    with open(path, "wb") as f:
        f.write(header + pf + caps)
        for lv in levels:
            px = np.clip(lv * 255 + 0.5, 0, 255).astype(np.uint8)
            f.write(px[:, :, [2, 1, 0, 3]].tobytes())  # RGBA -> BGRA


def main():
    os.makedirs(OUT, exist_ok=True)
    lum, alpha, height = left_print()
    diffuse = np.dstack([lum, lum, lum, alpha])
    nrm = normals(height)
    normal = np.dstack([nrm, np.zeros_like(lum)])  # no specular: dust is matte
    for side, flip in (("l", False), ("r", True)):
        d = diffuse[:, ::-1] if flip else diffuse
        n = normal[:, ::-1].copy() if flip else normal
        if flip:
            n[:, :, 0] = 1.0 - n[:, :, 0]  # mirrored: the x slope turns round
        write_dds(os.path.join(OUT, f"print_{side}.dds"), d)
        write_dds(os.path.join(OUT, f"print_{side}_n.dds"), n)
    print("written to", os.path.normpath(OUT))


if __name__ == "__main__":
    main()
