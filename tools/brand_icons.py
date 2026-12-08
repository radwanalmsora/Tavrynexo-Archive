"""Tavrynexo brand artwork v2 - premium zipper mark, no letters. Rendered per size with 4x supersampling."""
from PIL import Image, ImageDraw, ImageFilter
import numpy as np, math

def _grad(w, h, stops, angle_deg=90):
    """Linear gradient image. stops = [(pos, (r,g,b,a)), ...]; angle 90 = top->bottom, 0 = left->right."""
    a = math.radians(angle_deg); dx, dy = math.cos(a), math.sin(a)
    ys, xs = np.mgrid[0:h, 0:w].astype(np.float32)
    t = ((xs / w - .5) * dx + (ys / h - .5) * dy) / (abs(dx) + abs(dy)) + .5
    t = np.clip(t, 0, 1); out = np.zeros((h, w, 4), np.float32)
    pos = [p for p, _ in stops]
    for c in range(4): out[..., c] = np.interp(t, pos, [col[c] for _, col in stops])
    return Image.fromarray(out.astype(np.uint8), "RGBA")

def _squircle_mask(n, r):
    m = Image.new("L", (n, n), 0); ImageDraw.Draw(m).rounded_rectangle([0, 0, n - 1, n - 1], r, fill=255); return m

def _shadow(layer_alpha, blur, color=(0, 0, 0), opacity=0.45, offset=(0, 0)):
    n = layer_alpha.size; s = Image.new("RGBA", n, color + (0,)); a = layer_alpha.point(lambda v: int(v * opacity))
    s.putalpha(a.filter(ImageFilter.GaussianBlur(blur)))
    out = Image.new("RGBA", n, (0, 0, 0, 0)); out.alpha_composite(s, offset); return out

def _poly(d, pts, fill, S): d.polygon([(x * S, y * S) for x, y in pts], fill=fill)

def _rrect(im, box, radius, fill, S, outline=None, width=0):
    d = ImageDraw.Draw(im); d.rounded_rectangle([v * S for v in box], radius * S, fill=fill, outline=outline, width=int(width * S))

def _gold(w, h, angle=100):
    return _grad(max(w, 1), max(h, 1), [(0, (255, 226, 130, 255)), (.5, (255, 190, 50, 255)), (1, (214, 138, 8, 255))], angle)

def _paste_grad(base, grad_fn, mask_draw_fn, S, box):
    x0, y0, x1, y1 = [int(v * S) for v in box]; w, h = x1 - x0, y1 - y0
    g = grad_fn(w, h); m = Image.new("L", base.size, 0); mask_draw_fn(ImageDraw.Draw(m))
    gm = m.crop((x0, y0, x1, y1)); layer = Image.new("RGBA", base.size, (0, 0, 0, 0)); layer.paste(g, (x0, y0), gm); base.alpha_composite(layer)

def _zipper(im, S, cx, y_open, y_end, simple, tape=True, light_bg=False):
    """Closed teeth from y_open to y_end, open V above y_open (drawn by caller)."""
    d = ImageDraw.Draw(im)
    pitch = 0.088 if simple else 0.056; tw = 0.085 if simple else 0.075; th = pitch * 0.56
    y = y_open + 0.06; i = 0
    while y + th < y_end:
        side_left = i % 2 == 0
        x0, x1 = (cx - tw, cx + 0.004) if side_left else (cx - 0.004, cx + tw)
        sh = Image.new("RGBA", im.size, (0, 0, 0, 0)); sd = ImageDraw.Draw(sh)
        sd.rounded_rectangle([x0 * S, (y + 0.006) * S, x1 * S, (y + th + 0.006) * S], th * S * .38, fill=(0, 20, 40, 120)); im.alpha_composite(sh.filter(ImageFilter.GaussianBlur(S * .004)))
        d.rounded_rectangle([x0 * S, y * S, x1 * S, (y + th) * S], th * S * .38, fill=(150, 162, 186, 255))
        d.rounded_rectangle([(x0 + .002) * S, (y + .002) * S, (x1 - .002) * S, (y + th - .004) * S], th * S * .33, fill=(238, 243, 250, 255))
        d.rounded_rectangle([(x0 + .006) * S, (y + .004) * S, (x1 - .006) * S, (y + th * .46) * S], th * S * .25, fill=(255, 255, 255, 255))
        y += pitch * 0.5 + (0.0 if side_left else 0.0); i += 1

def _slider(im, S, cx, cy, simple):
    sw = 0.16; sh = 0.125
    # soft shadow
    m = Image.new("L", im.size, 0); md = ImageDraw.Draw(m)
    body = [(cx - sw / 2, cy - sh / 2), (cx + sw / 2, cy - sh / 2), (cx + sw * .36, cy + sh / 2), (cx - sw * .36, cy + sh / 2)]
    md.polygon([(x * S, y * S) for x, y in body], fill=255)
    tab_w, tab_h = 0.105, 0.2; tx0, ty0 = cx - tab_w / 2, cy + sh / 2 - 0.012
    md.rounded_rectangle([tx0 * S, ty0 * S, (tx0 + tab_w) * S, (ty0 + tab_h) * S], tab_w * S * .42, fill=255)
    im.alpha_composite(_shadow(m, S * .012, (0, 15, 40), .55, (int(S * .006), int(S * .018))))
    # tab (drawn first, slider overlaps its top)
    box = (tx0, ty0, tx0 + tab_w, ty0 + tab_h)
    _paste_grad(im, lambda w, h: _gold(w, h, 100), lambda d: d.rounded_rectangle([v * S for v in box], tab_w * S * .42, fill=255), S, box)
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([v * S for v in box], tab_w * S * .42, outline=(176, 108, 0, 255), width=max(1, int(S * .004)))
    if not simple:
        hr = tab_w * .26; hc = (cx, ty0 + tab_h * .72)                                   # pull hole
        d.ellipse([(hc[0] - hr) * S, (hc[1] - hr) * S, (hc[0] + hr) * S, (hc[1] + hr) * S], fill=(120, 70, 0, 235))
        d.ellipse([(hc[0] - hr) * S, (hc[1] - hr) * S, (hc[0] + hr) * S, (hc[1] + hr) * S], outline=(255, 214, 110, 255), width=max(1, int(S * .003)))
        d.rounded_rectangle([(tx0 + .015) * S, (ty0 + .02) * S, (tx0 + .03) * S, (ty0 + tab_h * .5) * S], S * .006, fill=(255, 245, 205, 150))
    # slider body
    bb = (cx - sw / 2, cy - sh / 2, cx + sw / 2, cy + sh / 2)
    _paste_grad(im, lambda w, h: _gold(w, h, 115), lambda dd: dd.polygon([(x * S, y * S) for x, y in body], fill=255), S, bb)
    d = ImageDraw.Draw(im); pts = [(x * S, y * S) for x, y in body] + [(body[0][0] * S, body[0][1] * S)]
    d.line(pts, fill=(176, 108, 0, 255), width=max(1, int(S * .005)), joint="curve")
    d.polygon([((cx - sw / 2 + .012) * S, (cy - sh / 2 + .010) * S), ((cx + sw / 2 - .012) * S, (cy - sh / 2 + .010) * S), ((cx + sw / 2 - .02) * S, (cy - sh / 2 + .034) * S), ((cx - sw / 2 + .02) * S, (cy - sh / 2 + .034) * S)], fill=(255, 250, 220, 190))
    if not simple:                                                                      # center rivet
        r = 0.018; d.ellipse([(cx - r) * S, (cy + .004 - r) * S, (cx + r) * S, (cy + .004 + r) * S], fill=(184, 112, 0, 255))
        d.ellipse([(cx - r * .55) * S, (cy + .0 - r * .55) * S, (cx + r * .2) * S, (cy + .0 + r * .2) * S], fill=(255, 235, 160, 255))

def app_icon(n):
    """Rounded-square app icon: teal/violet split fabric, open zipper with glowing contents, gold slider."""
    simple = n <= 48; S = n * 4 if n < 512 else n * 2
    pad = 0.045; inner = 1 - 2 * pad
    base = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    # ----- body squircle
    box = (pad, pad, 1 - pad, 1 - pad); rad = inner * 0.225
    bm = Image.new("L", (S, S), 0); ImageDraw.Draw(bm).rounded_rectangle([v * S for v in box], rad * S, fill=255)
    base.alpha_composite(_shadow(bm, S * .018, (5, 10, 40), .55, (0, int(S * .02))))
    left = _grad(S, S, [(0, (22, 196, 207, 255)), (.55, (0, 140, 176, 255)), (1, (0, 82, 128, 255))], 70)
    right = _grad(S, S, [(0, (150, 108, 255, 255)), (.55, (104, 62, 226, 255)), (1, (62, 34, 160, 255))], 110)
    two = left.copy(); rm = Image.new("L", (S, S), 0); ImageDraw.Draw(rm).rectangle([S // 2, 0, S, S], fill=255); two.paste(right, (0, 0), rm)
    body = Image.new("RGBA", (S, S), (0, 0, 0, 0)); body.paste(two, (0, 0), bm)
    # open V interior (dark with glow), clipped to body
    cx, apex = .5, .385
    v = Image.new("RGBA", (S, S), (0, 0, 0, 0)); vd = ImageDraw.Draw(v)
    top_half = 0.215
    vd.polygon([(cx * S, apex * S), ((cx - top_half) * S, 0), ((cx + top_half) * S, 0)], fill=(6, 14, 46, 255))
    glow = Image.new("RGBA", (S, S), (0, 0, 0, 0)); gd = ImageDraw.Draw(glow)
    gd.ellipse([(cx - .17) * S, (apex - .22) * S, (cx + .17) * S, (apex + .07) * S], fill=(120, 230, 255, 190))
    glow = glow.filter(ImageFilter.GaussianBlur(S * .045))
    vm = Image.new("L", (S, S), 0); ImageDraw.Draw(vm).polygon([(cx * S, apex * S), ((cx - top_half) * S, 0), ((cx + top_half) * S, 0)], fill=255)
    glow.putalpha(Image.composite(glow.getchannel("A"), Image.new("L", (S, S), 0), vm)); v.alpha_composite(glow)
    # light rays from the opening
    if not simple:
        ray = Image.new("RGBA", (S, S), (0, 0, 0, 0)); rd = ImageDraw.Draw(ray)
        for k, wd in enumerate((.02, .035, .02)):
            xo = (-0.055 + .055 * k) ; rd.polygon([((cx + xo * .3) * S, apex * S), ((cx + xo - wd) * S, 0), ((cx + xo + wd) * S, 0)], fill=(200, 245, 255, 38))
        ray.putalpha(Image.composite(ray.getchannel("A"), Image.new("L", (S, S), 0), vm)); v.alpha_composite(ray)
    # clip V to squircle
    vc = Image.new("RGBA", (S, S), (0, 0, 0, 0)); vc.paste(v, (0, 0), bm); body.alpha_composite(vc)
    # inner edges of the open flaps
    d = ImageDraw.Draw(body)
    for sgn in (-1, 1):
        d.line([(cx * S, apex * S), ((cx + sgn * top_half) * S, 0)], fill=(236, 242, 252, 255), width=max(1, int(S * .008)))
    # tape depth + stitching along closed part
    if not simple:
        tp = Image.new("RGBA", (S, S), (0, 0, 0, 0)); td = ImageDraw.Draw(tp)
        td.rectangle([(cx - .13) * S, apex * S, (cx + .13) * S, (1 - pad) * S], fill=(0, 0, 30, 46)); tp.putalpha(Image.composite(tp.getchannel("A"), Image.new("L", (S, S), 0), bm)); body.alpha_composite(tp)
        d = ImageDraw.Draw(body); y = apex + .05
        while y < 1 - pad - .05:
            for sx in (-1, 1): d.rounded_rectangle([(cx + sx * .105 - .003) * S, y * S, (cx + sx * .105 + .003) * S, (y + .022) * S], S * .003, fill=(255, 255, 255, 150))
            y += .042
    _zipper(body, S, cx, apex, 1 - pad - .03, simple)
    _slider(body, S, cx, apex + .005, simple)
    # glossy highlight + rim light
    gl = Image.new("RGBA", (S, S), (0, 0, 0, 0)); gld = ImageDraw.Draw(gl)
    gld.ellipse([-.25 * S, -.55 * S, 1.25 * S, .48 * S], fill=(255, 255, 255, 46))
    gl.putalpha(Image.composite(gl.getchannel("A"), Image.new("L", (S, S), 0), bm)); body.alpha_composite(gl)
    rim = Image.new("RGBA", (S, S), (0, 0, 0, 0)); rimd = ImageDraw.Draw(rim)
    rimd.rounded_rectangle([v_ * S for v_ in box], rad * S, outline=(255, 255, 255, 90), width=max(1, int(S * .006)))
    body.alpha_composite(rim)
    base.alpha_composite(body)
    return base.resize((n, n), Image.LANCZOS)

def archive_icon(n):
    """Document icon for .zip/.7z/.tar files: page with fold, gradient zipper tape, gold slider."""
    simple = n <= 48; S = n * 4 if n < 512 else n * 2
    base = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    px0, px1, py0, py1, fold = .17, .83, .04, .96, .22
    page = [(px0, py0), (px1 - fold, py0), (px1, py0 + fold), (px1, py1), (px0, py1)]
    pm = Image.new("L", (S, S), 0); ImageDraw.Draw(pm).polygon([(x * S, y * S) for x, y in page], fill=255)
    base.alpha_composite(_shadow(pm, S * .016, (10, 20, 50), .45, (0, int(S * .016))))
    pg = _grad(S, S, [(0, (255, 255, 255, 255)), (1, (226, 232, 244, 255))], 80)
    pl = Image.new("RGBA", (S, S), (0, 0, 0, 0)); pl.paste(pg, (0, 0), pm); base.alpha_composite(pl)
    d = ImageDraw.Draw(base); d.line([(x * S, y * S) for x, y in page + [page[0]]], fill=(120, 132, 158, 255), width=max(1, int(S * .008)), joint="curve")
    d.polygon([((px1 - fold) * S, py0 * S), ((px1 - fold) * S, (py0 + fold) * S), (px1 * S, (py0 + fold) * S)], fill=(206, 214, 232, 255), outline=(120, 132, 158, 255))
    # gradient tape
    cx = .5 - .03; tw = .15
    tm = Image.new("L", (S, S), 0); ImageDraw.Draw(tm).rectangle([(cx - tw / 2) * S, py0 * S + 1, (cx + tw / 2) * S, .74 * S], fill=255)
    tm = Image.composite(tm, Image.new("L", (S, S), 0), pm)
    tg = _grad(S, S, [(0, (22, 196, 207, 255)), (.5, (0, 130, 176, 255)), (1, (104, 62, 226, 255))], 90)
    tl = Image.new("RGBA", (S, S), (0, 0, 0, 0)); tl.paste(tg, (0, 0), tm); base.alpha_composite(tl)
    _zipper(base, S, cx, .13, .70, simple)
    _slider(base, S, cx, .70, True if n <= 64 else simple)
    if not simple:
        d = ImageDraw.Draw(base)
        for k, ww in enumerate((.36, .30, .22)):
            y = .90 - k * .0; yy = .835 + k * .035
            d.rounded_rectangle([(.5 - ww / 2 - .0) * S, yy * S, (.5 + ww / 2) * S, (yy + .014) * S], S * .007, fill=(176, 188, 212, 255))
    return base.resize((n, n), Image.LANCZOS)

if __name__ == "__main__":
    import sys; app_icon(512).save("/tmp/app512.png"); archive_icon(512).save("/tmp/arc512.png")
