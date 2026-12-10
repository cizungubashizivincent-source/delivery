#!/usr/bin/env python3
"""Street Delivery (PSP) - génération des textures à partir des photos.

Photos attendues:
  assets/photos/josard.jpg  (ou .png)
  assets/photos/paul.jpg
  assets/photos/vincent.jpg

Sortie:
  src/assets_gen.c / src/assets_gen.h
  assets/preview_faces.png  (aperçu de contrôle)
"""
import os
import sys
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
PHOTO_DIR = os.path.join(ROOT, "assets", "photos")
OUT_C = os.path.join(ROOT, "src", "assets_gen.c")
OUT_H = os.path.join(ROOT, "src", "assets_gen.h")

PHOTOS = {
    # nom      : (cx relatif, cy relatif, taille relative au plus petit côté)
    "josard":  (0.505, 0.262, 0.30),
    "paul":    (0.405, 0.330, 0.30),
    "vincent": (0.350, 0.150, 0.30),
}

TEX_SIZE = 128
FONT_COLS = 16
FONT_ROWS = 6
GLYPH_W = 32
GLYPH_H = 42
FONT_W = FONT_COLS * GLYPH_W   # 512
FONT_H = 256


def find_photo(name):
    for ext in (".jpg", ".jpeg", ".png"):
        p = os.path.join(PHOTO_DIR, name + ext)
        if os.path.exists(p):
            return p
    return None


def face_texture(name, cx, cy, size_rel):
    path = find_photo(name)
    if not path:
        return None, None
    im = Image.open(path).convert("RGB")
    w, h = im.size
    side = int(min(w, h) * size_rel)
    x = int(cx * w - side / 2)
    y = int(cy * h - side / 2)
    x = max(0, min(w - side, x))
    y = max(0, min(h - side, y))
    crop = im.crop((x, y, x + side, y + side)).resize((TEX_SIZE, TEX_SIZE), Image.LANCZOS)

    # masque ovale doux (garde le visage, retire le fond)
    mask = Image.new("L", (TEX_SIZE, TEX_SIZE), 0)
    md = ImageDraw.Draw(mask)
    rx, ry = TEX_SIZE * 0.47, TEX_SIZE * 0.49
    ccx, ccy = TEX_SIZE / 2, TEX_SIZE / 2
    for yy in range(TEX_SIZE):
        for xx in range(TEX_SIZE):
            r = ((xx - ccx) / rx) ** 2 + ((yy - ccy) / ry) ** 2
            if r <= 0.78:
                a = 255
            elif r >= 1.0:
                a = 0
            else:
                a = int(255 * (1.0 - (r - 0.78) / 0.22))
            mask.putpixel((xx, yy), a)

    rgba = crop.convert("RGBA")
    rgba.putalpha(mask)
    return rgba, path


def font_atlas():
    candidates = [
        "C:/Windows/Fonts/arialbd.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
    ]
    font_path = None
    for c in candidates:
        if os.path.exists(c):
            font_path = c
            break
    try:
        font = ImageFont.truetype(font_path, 30) if font_path else ImageFont.load_default()
    except Exception:
        font = ImageFont.load_default()

    atlas = Image.new("RGBA", (FONT_W, FONT_H), (0, 0, 0, 0))
    draw = ImageDraw.Draw(atlas)
    for code in range(32, 127):
        idx = code - 32
        col = idx % FONT_COLS
        row = idx // FONT_COLS
        ox = col * GLYPH_W
        oy = row * GLYPH_H
        ch = chr(code)
        try:
            bbox = draw.textbbox((0, 0), ch, font=font)
            tw = bbox[2] - bbox[0]
            th = bbox[3] - bbox[1]
        except Exception:
            tw, th = 10, 20
        tx = ox + (GLYPH_W - tw) / 2 - 2
        ty = oy + (GLYPH_H - th) / 2 - 4
        draw.text((tx, ty), ch, font=font, fill=(255, 255, 255, 255))
    return atlas


def pack(pixels):
    """PIL RGBA -> mots 32 bits au format GU (AABBGGRR)."""
    out = []
    for r, g, b, a in pixels:
        out.append((a << 24) | (b << 16) | (g << 8) | r)
    return out


def write_array(f, name, size, values):
    f.write("__attribute__((aligned(16))) const unsigned int %s[%d] = {\n" % (name, size))
    line = []
    for i, v in enumerate(values):
        line.append("0x%08X" % v)
        if len(line) == 12:
            f.write(",".join(line) + ",\n")
            line = []
    if line:
        f.write(",".join(line) + "\n")
    f.write("};\n\n")


def main():
    os.makedirs(PHOTO_DIR, exist_ok=True)

    faces = {}
    previews = []
    missing = []
    for name, (cx, cy, sz) in PHOTOS.items():
        img, path = face_texture(name, cx, cy, sz)
        if img is None:
            missing.append(name)
            img = Image.new("RGBA", (TEX_SIZE, TEX_SIZE), (90, 70, 60, 255))
        faces[name] = img
        previews.append((name, img.copy()))

    atlas = font_atlas()

    # aperçu
    sheet = Image.new("RGB", (TEX_SIZE * 3 + 40, TEX_SIZE + 40), (20, 24, 28))
    d = ImageDraw.Draw(sheet)
    for i, (name, img) in enumerate(previews):
        x = 10 + i * (TEX_SIZE + 10)
        sheet.paste(img.convert("RGB"), (x, 30), img)
        d.text((x + 4, 8), name.upper(), fill=(245, 197, 24))
    sheet.save(os.path.join(ROOT, "assets", "preview_faces.png"))

    with open(OUT_C, "w", encoding="ascii") as f:
        f.write("/* Genere par tools/make_assets.py - ne pas editer a la main. */\n")
        f.write("#include \"assets_gen.h\"\n\n")
        write_array(f, "tex_font", FONT_W * FONT_H, pack(atlas.getdata()))
        for name in PHOTOS:
            write_array(f, "tex_" + name, TEX_SIZE * TEX_SIZE, pack(faces[name].getdata()))

    with open(OUT_H, "w", encoding="ascii") as f:
        f.write("#ifndef ASSETS_GEN_H\n#define ASSETS_GEN_H\n\n")
        f.write("#define FONT_TEX_W %d\n#define FONT_TEX_H %d\n" % (FONT_W, FONT_H))
        f.write("#define PHOTO_TEX_SIZE %d\n\n" % TEX_SIZE)
        f.write("extern const unsigned int tex_font[%d];\n" % (FONT_W * FONT_H))
        for name in PHOTOS:
            f.write("extern const unsigned int tex_%s[%d];\n" % (name, TEX_SIZE * TEX_SIZE))
        f.write("\n#endif\n")

    size = os.path.getsize(OUT_C) / (1024 * 1024)
    print("OK: %s (%.1f Mo)" % (OUT_C, size))
    if missing:
        print("Visages manquants (placeholders): " + ", ".join(missing))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
