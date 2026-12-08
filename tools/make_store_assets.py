#!/usr/bin/env python3
"""Generates the MSIX tile logos (store/Assets) and the Partner Center listing images (store/listing/images)."""
from PIL import Image, ImageDraw, ImageFont
import os
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
icon = Image.open(f"{ROOT}/assets/app_icon.png").convert("RGBA")
A = f"{ROOT}/store/Assets"; L = f"{ROOT}/store/listing/images"

def square(n, pad=0.06):
    im = Image.new("RGBA", (n, n), (0, 0, 0, 0)); s = int(n * (1 - 2 * pad))
    im.alpha_composite(icon.resize((s, s), Image.LANCZOS), ((n - s) // 2, (n - s) // 2)); return im
def wide(w, h, pad=0.08):
    im = Image.new("RGBA", (w, h), (0, 0, 0, 0)); s = int(h * (1 - 2 * pad))
    im.alpha_composite(icon.resize((s, s), Image.LANCZOS), ((w - s) // 2, (h - s) // 2)); return im

for name, n in (("Square44x44Logo", 44), ("Square71x71Logo", 71), ("Square150x150Logo", 150), ("Square310x310Logo", 310), ("StoreLogo", 50)):
    square(n, 0.02 if n <= 50 else 0.08).save(f"{A}/{name}.png")
wide(310, 150).save(f"{A}/Wide310x150Logo.png")
wide(620, 300, 0.1).save(f"{A}/SplashScreen.png")

# ---------------- listing artwork
def font(size, bold=True):
    for p in ("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf"):
        if os.path.exists(p): return ImageFont.truetype(p, size)
    return ImageFont.load_default()
def gradient(w, h, c1=(8, 24, 56), c2=(40, 22, 96)):
    g = Image.new("RGB", (w, h)); px = g.load()
    for y in range(h):
        for x in range(w):
            t = (x / w + y / h) / 2; px[x, y] = tuple(int(c1[i] + (c2[i] - c1[i]) * t) for i in range(3))
    return g.convert("RGBA")
def poster(w, h, name):
    im = gradient(w, h); d = ImageDraw.Draw(im); s = int(min(w, h) * 0.58)
    im.alpha_composite(icon.resize((s, s), Image.LANCZOS), ((w - s) // 2, int(h * 0.10)))
    f = font(int(w * 0.095)); t = "Tavrynexo Archive"; tw = d.textlength(t, font=f)
    d.text(((w - tw) / 2, int(h * 0.12) + s + int(h * 0.04)), t, font=f, fill="white")
    f2 = font(int(w * 0.042)); t2 = "ZIP  \u2022  7z  \u2022  TAR  \u2022  AES-256"; tw2 = d.textlength(t2, font=f2)
    d.text(((w - tw2) / 2, int(h * 0.12) + s + int(h * 0.04) + int(w * 0.13)), t2, font=f2, fill=(220, 235, 245))
    im.convert("RGB").save(f"{L}/{name}")
poster(1080, 1080, "box_art_1080x1080.png"); poster(720, 1080, "poster_720x1080.png")
g = gradient(300, 300); g.alpha_composite(icon.resize((260, 260), Image.LANCZOS), (20, 20)); g.convert("RGB").save(f"{L}/app_icon_300x300.png")
print("store assets ok")
