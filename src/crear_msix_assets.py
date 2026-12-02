# Genera las imágenes del paquete MSIX en msix/Assets/ (mismo dibujo que src/app.ico)
# Uso (desde la carpeta del repo):  py src\crear_msix_assets.py
import os
import sys
from PIL import Image

sys.path.insert(0, os.path.dirname(__file__))
os.makedirs("msix/Assets", exist_ok=True)


def logo(S):   # copia de src/crear_store.py (sin importar ese script, que genera las capturas)
    from PIL import ImageDraw
    k = S / 256
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    bg = Image.new("RGBA", (S, S))
    db = ImageDraw.Draw(bg)
    for y in range(S):
        t = y / S
        db.line([(0, y), (S, y)], fill=(int(28 + 10 * t), int(30 + 6 * t), int(48 + 20 * t), 255))
    mask = Image.new("L", (S, S), 0)
    ImageDraw.Draw(mask).rounded_rectangle([8 * k, 8 * k, S - 8 * k, S - 8 * k], radius=56 * k, fill=255)
    im.paste(bg, (0, 0), mask)
    d = ImageDraw.Draw(im)
    for i, (y, w) in enumerate([(70, 150), (100, 110), (130, 70)]):
        d.rounded_rectangle([40 * k, y * k, (40 + w) * k, (y + 16) * k], radius=8 * k,
                            fill=(255, 64, 64, 255) if i == 0 else (255, 110, 80, 220 - i * 40))
    d.rounded_rectangle([34 * k, 168 * k, S - 34 * k, 214 * k], radius=16 * k, fill=(255, 255, 255, 40))
    for i, c in enumerate([(96, 205, 255), (130, 230, 140), (255, 200, 61), (255, 107, 107)]):
        x = 52 + i * 42
        d.rounded_rectangle([x * k, 178 * k, (x + 28) * k, 204 * k], radius=7 * k, fill=c + (255,))
    return im


BIG = logo(2048)


def L(n):
    return BIG.resize((n, n), Image.LANCZOS)


def save(img, name):
    img.save(os.path.join("msix/Assets", name))


def padded(size, inner):   # logo centrado con margen (los mosaicos de Windows lo prefieren así)
    im = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    lg = L(inner)
    im.paste(lg, ((size - inner) // 2, (size - inner) // 2), lg)
    return im


for sc in (100, 125, 150, 200, 400):
    f = sc / 100
    save(L(round(44 * f)), f"Square44x44Logo.scale-{sc}.png")
    save(padded(round(150 * f), round(100 * f)), f"Square150x150Logo.scale-{sc}.png")
    save(L(round(50 * f)), f"StoreLogo.scale-{sc}.png")
    w, h = round(310 * f), round(150 * f)
    wide = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    lg = L(round(100 * f))
    wide.paste(lg, ((w - lg.width) // 2, (h - lg.height) // 2), lg)
    save(wide, f"Wide310x150Logo.scale-{sc}.png")
    save(padded(round(310 * f), round(200 * f)), f"Square310x310Logo.scale-{sc}.png")
for t in (16, 20, 24, 30, 32, 36, 40, 48, 60, 64, 72, 80, 96, 256):
    save(L(t), f"Square44x44Logo.targetsize-{t}.png")
    save(L(t), f"Square44x44Logo.targetsize-{t}_altform-unplated.png")
    save(L(t), f"Square44x44Logo.targetsize-{t}_altform-lightunplated.png")
print("ok", len(os.listdir("msix/Assets")))
