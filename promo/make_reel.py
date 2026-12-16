#!/usr/bin/env python3
"""30 s vertical promo reel for ProyecThor (1080x1920, 30 fps).

Renders frames with PIL and pipes them to ffmpeg. No music (add it in your editor).
Usage: python3 promo/make_reel.py [fonts_dir]
"""
import math
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "promo" / "reel_30s.mp4"
FONTS = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "promo" / "fonts"
W, H, FPS, DUR = 1080, 1920, 30, 30.0
N = int(FPS * DUR)

TEAL = (38, 208, 206)
CORAL = (255, 107, 90)
BLUE = (70, 120, 255)
BG = (9, 11, 16)
WHITE = (245, 247, 250)
MUTED = (160, 168, 182)


def font(name, size):
    return ImageFont.truetype(str(FONTS / f"{name}.ttf"), size)


F_HERO = font("InterDisplay-Black", 132)
F_HEAD = font("InterDisplay-Black", 104)
F_SUB = font("Inter-SemiBold", 44)
F_OVER = font("Inter-Bold", 34)
F_SMALL = font("Inter-SemiBold", 38)
F_URL = font("Inter-Bold", 44)


# ---------- easing ----------
def clamp(x, a=0.0, b=1.0):
    return max(a, min(b, x))


def ease_out(t):
    t = clamp(t)
    return 1 - (1 - t) ** 3


def ease_in_out(t):
    t = clamp(t)
    return 3 * t * t - 2 * t * t * t


def window(t, t0, t1, fin=0.45, fout=0.35):
    """Opacity 0..1 for a block shown between t0 and t1."""
    return clamp((t - t0) / fin) * clamp((t1 - t) / fout)


# ---------- assets ----------
def load_bg(name):
    im = Image.open(ROOT / "assets" / name).convert("RGB")
    s = max(W * 1.25 / im.width, H * 1.25 / im.height)
    im = im.resize((int(im.width * s), int(im.height * s)), Image.LANCZOS)
    im = im.filter(ImageFilter.GaussianBlur(28))
    arr = np.asarray(im).astype(np.float32)
    lum = arr.mean(axis=2, keepdims=True)
    arr = (lum + (arr - lum) * 0.55) * 0.2  # desaturate + darken
    return Image.fromarray(arr.clip(0, 255).astype(np.uint8))


BGS = [load_bg(n) for n in ("splash_bg7.jpg", "splash_bg2.jpg", "splash_bg5.jpg", "splash_bg1.jpg")]

LOGO = Image.open(ROOT / "icon" / "logofinal.png").convert("RGBA")


def glow_layer():
    """Two soft brand-colour glows, precomputed."""
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    out = np.zeros((H, W, 3), np.float32)
    for (cx, cy, r, col, a) in ((180, 260, 700, TEAL, 0.22), (950, 1700, 760, CORAL, 0.18), (900, 700, 520, BLUE, 0.12)):
        d = np.exp(-(((xx - cx) ** 2 + (yy - cy) ** 2) / (r * r)))
        out += d[..., None] * np.array(col, np.float32) * a
    return out


GLOW = glow_layer()

# Vertical scrim: darker at the top (text) and bottom.
_y = np.linspace(0, 1, H, dtype=np.float32)
SCRIM = (1 - 0.55 * np.exp(-((_y - 0.62) ** 2) / 0.08))[:, None, None]


def background(t):
    idx = int(t / 7.5) % len(BGS)
    nxt = (idx + 1) % len(BGS)
    local = (t % 7.5) / 7.5
    def place(im, phase):
        ox = int((im.width - W) * (0.5 + 0.3 * math.sin(phase * 2.1)))
        oy = int((im.height - H) * (0.5 + 0.3 * math.cos(phase * 1.7)))
        return np.asarray(im.crop((ox, oy, ox + W, oy + H))).astype(np.float32)
    a = place(BGS[idx], t * 0.15)
    mix = ease_in_out((local - 0.85) / 0.15)
    if mix > 0:
        a = a * (1 - mix) + place(BGS[nxt], t * 0.15) * mix
    arr = (a + np.array(BG, np.float32) * 0.6) * SCRIM + GLOW
    return Image.fromarray(arr.clip(0, 255).astype(np.uint8)).convert("RGBA")


# ---------- screenshot cards ----------
CARD_W, CARD_H, RADIUS = 960, 1060, 36
CARD_Y = 640


def rounded_mask(w, h, r):
    m = Image.new("L", (w * 2, h * 2), 0)
    ImageDraw.Draw(m).rounded_rectangle((0, 0, w * 2 - 1, h * 2 - 1), r * 2, fill=255)
    return m.resize((w, h), Image.LANCZOS)


CARD_MASK = rounded_mask(CARD_W, CARD_H, RADIUS)


def shadow(w, h, r, blur=40, alpha=170):
    pad = blur * 2
    s = Image.new("RGBA", (w + pad * 2, h + pad * 2), (0, 0, 0, 0))
    ImageDraw.Draw(s).rounded_rectangle((pad, pad + 20, pad + w, pad + h + 20), r, fill=(0, 0, 0, alpha))
    return s.filter(ImageFilter.GaussianBlur(blur)), pad


CARD_SHADOW, SH_PAD = shadow(CARD_W, CARD_H, RADIUS)


class Shot:
    def __init__(self, name, focus, w0=930, w1=600, focus1=None):
        self.im = Image.open(ROOT / "web-shots" / name).convert("RGB")
        self.focus0 = focus
        self.focus1 = focus1 or focus
        self.w0, self.w1 = w0, w1

    def crop(self, p):
        cw = self.w0 + (self.w1 - self.w0) * p
        ch = cw * CARD_H / CARD_W
        fx = self.focus0[0] + (self.focus1[0] - self.focus0[0]) * p
        fy = self.focus0[1] + (self.focus1[1] - self.focus0[1]) * p
        x0 = clamp(fx - cw / 2, 0, self.im.width - cw)
        y0 = clamp(fy - ch / 2, 0, self.im.height - ch)
        return self.im.resize((CARD_W, CARD_H), Image.BICUBIC, box=(x0, y0, x0 + cw, y0 + ch))


def paste_card(frame, img, alpha, dy=0, scale=1.0):
    if alpha <= 0.01:
        return
    card = img.convert("RGBA")
    card.putalpha(CARD_MASK)
    sh = CARD_SHADOW
    if scale != 1.0:
        card = card.resize((int(CARD_W * scale), int(CARD_H * scale)), Image.LANCZOS)
        sh = sh.resize((int(sh.width * scale), int(sh.height * scale)), Image.LANCZOS)
    x = (W - card.width) // 2
    y = CARD_Y + int(dy) + (CARD_H - card.height) // 2
    if alpha < 1:
        card.putalpha(Image.fromarray((np.asarray(card.getchannel("A")) * alpha).astype(np.uint8)))
        sh = sh.copy()
        sh.putalpha(Image.fromarray((np.asarray(sh.getchannel("A")) * alpha).astype(np.uint8)))
    frame.alpha_composite(sh, (x - int(SH_PAD * scale), y - int(SH_PAD * scale)))
    frame.alpha_composite(card, (x, y))
    # Hairline border.
    ImageDraw.Draw(frame).rounded_rectangle(
        (x, y, x + card.width - 1, y + card.height - 1), int(RADIUS * scale),
        outline=(255, 255, 255, int(40 * alpha)), width=2)


# ---------- text ----------
def text_layer(frame, text, fnt, y, color, alpha, dy=0, center=True, x=72):
    if alpha <= 0.01:
        return
    layer = Image.new("RGBA", frame.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    if center:
        bb = d.multiline_textbbox((0, 0), text, font=fnt, align="center", spacing=8)
        x = (W - (bb[2] - bb[0])) // 2 - bb[0]
    d.multiline_text((x, y + dy), text, font=fnt, fill=color + (int(255 * alpha),), align="center" if center else "left", spacing=8)
    frame.alpha_composite(layer)


def gradient_text(frame, text, fnt, y, alpha, dy=0):
    """Headline filled with the teal -> blue -> coral brand gradient."""
    if alpha <= 0.01:
        return
    mask = Image.new("L", frame.size, 0)
    d = ImageDraw.Draw(mask)
    bb = d.textbbox((0, 0), text, font=fnt)
    x = (W - (bb[2] - bb[0])) // 2 - bb[0]
    d.text((x, y + dy), text, font=fnt, fill=int(255 * alpha))
    xs = np.linspace(0, 1, W, dtype=np.float32)
    stops = [(0.0, TEAL), (0.5, BLUE), (1.0, CORAL)]
    grad = np.zeros((W, 3), np.float32)
    for i in range(3):
        grad[:, i] = np.interp(xs, [s for s, _ in stops], [c[i] for _, c in stops])
    g = Image.fromarray(np.broadcast_to(grad, (H, W, 3)).astype(np.uint8)).convert("RGBA")
    g.putalpha(mask)
    frame.alpha_composite(g)


def pill(frame, text, cx, y, alpha, col=TEAL):
    if alpha <= 0.01:
        return
    layer = Image.new("RGBA", frame.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    bb = d.textbbox((0, 0), text, font=F_OVER)
    tw, th = bb[2] - bb[0], bb[3] - bb[1]
    pw, ph = tw + 56, th + 30
    x0 = int(cx - pw / 2)
    a = int(255 * alpha)
    d.rounded_rectangle((x0, y, x0 + pw, y + ph), ph // 2, fill=col + (int(46 * alpha),), outline=col + (int(170 * alpha),), width=2)
    d.text((x0 + 28 - bb[0], y + 15 - bb[1]), text, font=F_OVER, fill=WHITE + (a,))
    frame.alpha_composite(layer)


# ---------- scenes ----------
SCENES = [
    # (t0, t1, shot, overline, headline, sub)
    (3.0, 7.0, Shot("songs.png", (1150, 460), w0=860, w1=640, focus1=(1450, 380)), "01  ·  CANCIONES", "Letras en vivo", "Estrofas a un clic, con tu estilo"),
    (7.0, 11.0, Shot("bible.png", (720, 440), w0=860, w1=620, focus1=(1500, 330)), "02  ·  BIBLIA", "La Biblia\nen segundos", "Busca, selecciona y proyecta"),
    (11.0, 15.0, Shot("media.png", (900, 420), w0=860, w1=660, focus1=(1000, 380)), "03  ·  MULTIMEDIA", "Videos y fondos", "Imágenes, videos y cola de reproducción"),
    (15.0, 19.0, Shot("services.png", (960, 514), w0=820, w1=640, focus1=(960, 500)), "04  ·  CULTOS", "Cultos y plantillas", "Prepara el servicio y reutilízalo"),
    (19.0, 22.5, Shot("alerts.png", (800, 460), w0=860, w1=660, focus1=(1000, 420)), "05  ·  AVISOS", "Avisos en pantalla", "Sin interrumpir lo que se proyecta"),
    (22.5, 25.5, Shot("locked.png", (1450, 560), w0=860, w1=560, focus1=(1660, 300)), "06  ·  EN VIVO", "Multipantalla", "Público · Stage · LAN · Bloqueo"),
]

HEAD_Y = 250


def draw_scene(frame, t, sc):
    t0, t1, shot, over, head, sub = sc
    if not (t0 - 0.25 <= t <= t1 + 0.25):
        return
    p = clamp((t - t0 + 0.2) / (t1 - t0 + 0.4))
    a_card = window(t, t0 - 0.2, t1 + 0.2, 0.45, 0.4)
    dy = (1 - ease_out((t - t0 + 0.2) / 0.6)) * 140 - ease_in_out((t - (t1 - 0.2)) / 0.4) * 80
    paste_card(frame, shot.crop(ease_in_out(p)), a_card, dy=dy)

    a_over = window(t, t0 + 0.05, t1, 0.4, 0.3)
    pill(frame, over, W / 2, HEAD_Y - 120, a_over)
    lines = head.count("\n") + 1
    fnt = F_HEAD if lines == 1 and len(head) < 18 else font("InterDisplay-Black", 92)
    a_head = window(t, t0 + 0.12, t1, 0.45, 0.3)
    text_layer(frame, head, fnt, HEAD_Y, WHITE, a_head, dy=(1 - ease_out((t - t0 - 0.12) / 0.5)) * 40)
    sub_y = HEAD_Y + (125 if lines == 1 else 220)
    a_sub = window(t, t0 + 0.3, t1, 0.45, 0.3)
    text_layer(frame, sub, F_SUB, sub_y, MUTED, a_sub, dy=(1 - ease_out((t - t0 - 0.3) / 0.5)) * 30)



def progress_dots(frame, t, alpha):
    dots_y = CARD_Y + CARD_H + 90
    d = ImageDraw.Draw(frame)
    n = len(SCENES)
    for i, sc in enumerate(SCENES):
        cx = W / 2 + (i - (n - 1) / 2) * 40
        on = ease_in_out(clamp((t - sc[0] + 0.2) / 0.3)) * (1 - ease_in_out(clamp((t - sc[1] + 0.1) / 0.3)))
        w = 10 + 18 * on
        col = tuple(int(90 + (c - 90) * on) for c in TEAL)
        d.rounded_rectangle((cx - w / 2, dots_y, cx + w / 2, dots_y + 10), 5, fill=col + (int(255 * alpha),))


def logo_at(frame, size, cx, cy, alpha, glow=True):
    if alpha <= 0.01:
        return
    lg = LOGO.resize((size, size), Image.LANCZOS)
    if glow:
        g = Image.new("RGBA", (size * 2, size * 2), (0, 0, 0, 0))
        ImageDraw.Draw(g).ellipse((size * 0.35, size * 0.35, size * 1.65, size * 1.65), fill=TEAL + (int(110 * alpha),))
        g = g.filter(ImageFilter.GaussianBlur(size * 0.28))
        frame.alpha_composite(g, (int(cx - size), int(cy - size)))
    if alpha < 1:
        lg.putalpha(Image.fromarray((np.asarray(lg.getchannel("A")) * alpha).astype(np.uint8)))
    frame.alpha_composite(lg, (int(cx - size / 2), int(cy - size / 2)))


def intro(frame, t):
    if t > 3.2:
        return
    out = clamp((3.2 - t) / 0.4)
    s = ease_out(t / 0.9)
    size = int(300 + 60 * s)
    logo_at(frame, size, W / 2, 720 - 30 * s, s * out)
    gradient_text(frame, "ProyecThor", F_HERO, 960, window(t, 0.5, 3.2, 0.5, 0.4), dy=(1 - ease_out((t - 0.5) / 0.6)) * 50)
    text_layer(frame, "Proyección profesional.", F_SUB, 1140, WHITE, window(t, 0.9, 3.2, 0.5, 0.4), dy=(1 - ease_out((t - 0.9) / 0.5)) * 30)
    text_layer(frame, "Gratis y open source.", F_SUB, 1200, MUTED, window(t, 1.1, 3.2, 0.5, 0.4), dy=(1 - ease_out((t - 1.1) / 0.5)) * 30)


def outro(frame, t):
    t0 = 25.5
    if t < t0:
        return
    lt = t - t0
    fin = clamp((DUR - t) / 0.5)  # fade to black at the very end handled below
    s = ease_out(lt / 0.8)
    logo_at(frame, int(260 + 40 * s), W / 2, 560, s)
    gradient_text(frame, "ProyecThor", F_HERO, 760, window(t, t0 + 0.25, DUR + 1, 0.5), dy=(1 - ease_out((lt - 0.25) / 0.6)) * 40)
    text_layer(frame, "Descárgalo gratis", F_HEAD if False else font("InterDisplay-Black", 84), 950, WHITE,
               window(t, t0 + 0.5, DUR + 1, 0.5), dy=(1 - ease_out((lt - 0.5) / 0.5)) * 30)
    for i, label in enumerate(("Linux", "Windows", "macOS")):
        pill(frame, label, W / 2 + (i - 1) * 250, 1110, window(t, t0 + 0.8 + i * 0.12, DUR + 1, 0.4))
    text_layer(frame, "MIT · Sin suscripciones · Local-first", F_SMALL, 1250, MUTED, window(t, t0 + 1.2, DUR + 1, 0.5))
    text_layer(frame, "thevixcho.github.io/ProyecThor", F_URL, 1500, TEAL, window(t, t0 + 1.5, DUR + 1, 0.5),
               dy=(1 - ease_out((lt - 1.5) / 0.5)) * 20)


def render(i):
    t = i / FPS
    frame = background(t)
    intro(frame, t)
    for sc in SCENES:
        draw_scene(frame, t, sc)
    outro(frame, t)
    # Small brand mark during feature scenes.
    if 3.2 < t < 25.5:
        a = window(t, 3.2, 25.5, 0.4, 0.3)
        logo_at(frame, 64, 92, 1820, a, glow=False)
        progress_dots(frame, t, a)
        text_layer(frame, "ProyecThor", F_OVER, 1798, WHITE, a, center=False, x=140)
    rgb = frame.convert("RGB")
    # Fade from / to black.
    k = min(clamp(t / 0.35), clamp((DUR - t) / 0.4))
    if k < 1:
        rgb = Image.fromarray((np.asarray(rgb).astype(np.float32) * k).astype(np.uint8))
    return rgb


def main():
    only = [int(a) for a in sys.argv[2:]]  # optional: frame numbers to dump as PNG
    if only:
        for i in only:
            render(i).save(ROOT / "promo" / f"frame_{i:03d}.png")
        return
    cmd = ["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{W}x{H}",
           "-r", str(FPS), "-i", "-", "-c:v", "libx264", "-preset", "slow", "-crf", "17",
           "-pix_fmt", "yuv420p", "-movflags", "+faststart", str(OUT)]
    p = subprocess.Popen(cmd, stdin=subprocess.PIPE)
    for i in range(N):
        p.stdin.write(render(i).tobytes())
        if i % 60 == 0:
            print(f"frame {i}/{N}", flush=True)
    p.stdin.close()
    p.wait()
    print(OUT)


if __name__ == "__main__":
    main()
