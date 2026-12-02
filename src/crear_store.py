# Genera las imágenes para Microsoft Store en store/:
#   logo-300.png, logo-1080.png, logo-2160.png  (mismo dibujo que src/app.ico, en alta resolución)
#   captura-1..3.png (1920x1080) compuestas con las capturas de docs/
# Uso (desde la carpeta del repo):  py src\crear_store.py
import os
from PIL import Image, ImageDraw, ImageFilter, ImageFont

os.makedirs("store", exist_ok=True)


def logo(S):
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


big = logo(4320)
for n in (300, 1080, 2160):
    big.resize((n, n), Image.LANCZOS).save(f"store/logo-{n}.png")

# ---------- capturas
W, H = 1920, 1080
F = r"C:\Windows\Fonts"
fTitle = ImageFont.truetype(os.path.join(F, "seguisb.ttf"), 64)
fSub = ImageFont.truetype(os.path.join(F, "segoeui.ttf"), 32)


def fondo(W=W, H=H):
    im = Image.new("RGB", (W, H))
    d = ImageDraw.Draw(im)
    for y in range(H):
        t = y / H
        d.line([(0, y), (W, y)], fill=(int(18 + 22 * t), int(22 + 10 * t), int(46 + 40 * t)))
    glow = Image.new("L", (W, H), 0)
    ImageDraw.Draw(glow).ellipse([W * 0.45, -H * 0.4, W * 1.3, H * 0.7], fill=110)
    glow = glow.filter(ImageFilter.GaussianBlur(160))
    im.paste((90, 60, 170), (0, 0), glow)
    glow2 = Image.new("L", (W, H), 0)
    ImageDraw.Draw(glow2).ellipse([-W * 0.3, H * 0.5, W * 0.5, H * 1.4], fill=90)
    im.paste((200, 50, 70), (0, 0), glow2.filter(ImageFilter.GaussianBlur(180)))
    return im.convert("RGBA")


def pegar(base, img, x, y, scale=1.0, radius=14):
    img = img.convert("RGBA")
    if scale != 1.0:
        img = img.resize((round(img.width * scale), round(img.height * scale)), Image.LANCZOS)
    m = Image.new("L", img.size, 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, img.width - 1, img.height - 1], radius=radius, fill=255)
    sh = Image.new("L", (img.width + 120, img.height + 120), 0)
    ImageDraw.Draw(sh).rounded_rectangle([60, 70, img.width + 60, img.height + 70], radius=radius, fill=150)
    base.paste((0, 0, 0), (x - 60, y - 60), sh.filter(ImageFilter.GaussianBlur(28)))
    base.paste(img, (x, y), m)
    return img.size


def textos(base, t, s, y=120):
    d = ImageDraw.Draw(base)
    d.text((W // 2, y), t, font=fTitle, fill=(255, 255, 255), anchor="mm")
    d.text((W // 2, y + 70), s, font=fSub, fill=(205, 210, 230), anchor="mm")


dock = Image.open("docs/dock.png")
def recorte(path, l, t, r, b):   # quita el borde del fondo de pantalla que quedó en la captura
    im = Image.open(path)
    return im.crop((l, t, im.width - r, im.height - b))


pal = recorte("docs/paleta.png", 8, 8, 8, 8)
cal = recorte("docs/calendario.png", 0, 15, 22, 0)
acd = recorte("docs/acerca-de.png", 4, 6, 6, 0)

# 1: la barra
im = fondo()
sc = 1.6
pegar(im, dock, (W - round(dock.width * sc)) // 2, 0 if False else 40, sc, radius=0)
textos(im, "F1Zero Dock", "Tus apps, el estado del equipo y el reloj en una barra ligera", 430)
ov = Image.new("RGBA", (W, H), (0, 0, 0, 0))
d = ImageDraw.Draw(ov)
chips = ["Logo animado", "Accesos rápidos", "CPU · RAM · GPU · Red", "Reloj y calendario", "Menos de 1 MB"]
fChip = ImageFont.truetype(os.path.join(F, "segoeui.ttf"), 28)
ws = [d.textlength(c, font=fChip) + 56 for c in chips]
x = (W - (sum(ws) + 20 * (len(chips) - 1))) // 2
for c, w in zip(chips, ws):
    d.rounded_rectangle([x, 600, x + w, 660], radius=30, fill=(255, 255, 255, 30), outline=(255, 255, 255, 70), width=2)
    d.text((x + w / 2, 630), c, font=fChip, fill=(240, 240, 250), anchor="mm")
    x += w + 20
im = Image.alpha_composite(im, ov)
lg = logo(1024).resize((150, 150), Image.LANCZOS)
im.paste(lg, ((W - 150) // 2, 230), lg)
im.convert("RGB").save("store/captura-1.png")

# 2: paleta de comandos
im = fondo()
pegar(im, dock, (W - round(dock.width * sc)) // 2, 40, sc, radius=0)
textos(im, "Paleta de comandos", "Win + Alt + Espacio: abre apps, carpetas, sitios y comandos", 200)
s2 = 1.15
pegar(im, pal, (W - round(pal.width * s2)) // 2, 320, s2)
im.convert("RGB").save("store/captura-2.png")

# 3: calendario + acerca de
im = fondo()
pegar(im, dock, (W - round(dock.width * sc)) // 2, 40, sc, radius=0)
textos(im, "Reloj con calendario", "Y en la barrita del final: «Acerca de» con el contacto del autor", 200)
s3 = 1.05
cw, aw = round(cal.width * s3), round(acd.width * s3)
gap = 80
x0 = (W - (cw + gap + aw)) // 2
pegar(im, cal, x0, 330, s3)
pegar(im, acd.crop((0, 0, acd.width, 640)), x0 + cw + gap, 330, s3)
im.convert("RGB").save("store/captura-3.png")

# 4: póster 2:3 (1440x2160 y 720x1080)
PW, PH = 1440, 2160
im = fondo(PW, PH)
lg = logo(2048).resize((620, 620), Image.LANCZOS)
sh = Image.new("L", (PW, PH), 0)
ImageDraw.Draw(sh).rounded_rectangle([(PW - 600) // 2, 360, (PW + 600) // 2, 980], radius=140, fill=170)
im.paste((0, 0, 0), (0, 0), sh.filter(ImageFilter.GaussianBlur(50)))
im.paste(lg, ((PW - 620) // 2, 330), lg)
d = ImageDraw.Draw(im)
d.text((PW // 2, 1150), "F1Zero Dock", font=ImageFont.truetype(os.path.join(F, "seguisb.ttf"), 150), fill=(255, 255, 255), anchor="mm")
fT = ImageFont.truetype(os.path.join(F, "segoeui.ttf"), 56)
d.text((PW // 2, 1290), "Tus apps, el estado del equipo", font=fT, fill=(210, 214, 235), anchor="mm")
d.text((PW // 2, 1365), "y el reloj en una barra ligera", font=fT, fill=(210, 214, 235), anchor="mm")
sp = (PW - 80) / dock.width
pegar(im, dock, 40, 1560, sp, radius=12)
fP = ImageFont.truetype(os.path.join(F, "segoeui.ttf"), 44)
d = ImageDraw.Draw(im)
d.text((PW // 2, 1900), "Gratis  ·  Sin PowerToys  ·  Menos de 1 MB", font=fP, fill=(235, 236, 248), anchor="mm")
im = im.convert("RGB")
im.save("store/poster-1440x2160.png")
im.resize((720, 1080), Image.LANCZOS).save("store/poster-720x1080.png")

# ---------- English (store/en/): docs/en/ = barra con la interfaz en inglés, paleta y Acerca de
os.makedirs("store/en", exist_ok=True)
dock = Image.open("docs/en/dock.png")
pal = Image.open("docs/en/palette.png")
acd = Image.open("docs/en/about.png")

im = fondo()
pegar(im, dock, (W - round(dock.width * sc)) // 2, 40, sc, radius=0)
textos(im, "F1Zero Dock", "Your apps, your PC's status and the clock in one lightweight bar", 430)
ov = Image.new("RGBA", (W, H), (0, 0, 0, 0))
d = ImageDraw.Draw(ov)
chips = ["Animated logo", "Quick shortcuts", "CPU · RAM · GPU · Network", "Clock & calendar", "Under 1 MB"]
ws = [d.textlength(c, font=fChip) + 56 for c in chips]
x = (W - (sum(ws) + 20 * (len(chips) - 1))) // 2
for c, w in zip(chips, ws):
    d.rounded_rectangle([x, 600, x + w, 660], radius=30, fill=(255, 255, 255, 30), outline=(255, 255, 255, 70), width=2)
    d.text((x + w / 2, 630), c, font=fChip, fill=(240, 240, 250), anchor="mm")
    x += w + 20
im = Image.alpha_composite(im, ov)
lg = logo(1024).resize((150, 150), Image.LANCZOS)
im.paste(lg, ((W - 150) // 2, 230), lg)
im.convert("RGB").save("store/en/screenshot-1.png")

im = fondo()
pegar(im, dock, (W - round(dock.width * sc)) // 2, 40, sc, radius=0)
textos(im, "Command palette", "Win + Alt + Space: open apps, folders, websites and commands", 200)
s2 = 1.2
pegar(im, pal, (W - round(pal.width * s2)) // 2, 340, s2)
im.convert("RGB").save("store/en/screenshot-2.png")

im = fondo()
pegar(im, dock, (W - round(dock.width * sc)) // 2, 40, sc, radius=0)
textos(im, "Light, private and free", "Under 1 MB, about 25–30 MB of RAM, no telemetry. The small bar at the end opens “About”.", 200)
s3 = 1.12
pegar(im, acd, (W - round(acd.width * s3)) // 2, 330, s3)
im.convert("RGB").save("store/en/screenshot-3.png")

im = fondo(PW, PH)
lg = logo(2048).resize((620, 620), Image.LANCZOS)
im.paste((0, 0, 0), (0, 0), sh.filter(ImageFilter.GaussianBlur(50)))
im.paste(lg, ((PW - 620) // 2, 330), lg)
d = ImageDraw.Draw(im)
d.text((PW // 2, 1150), "F1Zero Dock", font=ImageFont.truetype(os.path.join(F, "seguisb.ttf"), 150), fill=(255, 255, 255), anchor="mm")
d.text((PW // 2, 1290), "Your apps, your PC's status", font=fT, fill=(210, 214, 235), anchor="mm")
d.text((PW // 2, 1365), "and the clock in one light bar", font=fT, fill=(210, 214, 235), anchor="mm")
pegar(im, dock, 40, 1560, (PW - 80) / dock.width, radius=12)
d = ImageDraw.Draw(im)
d.text((PW // 2, 1900), "Free  ·  No PowerToys  ·  Under 1 MB", font=fP, fill=(235, 236, 248), anchor="mm")
im = im.convert("RGB")
im.save("store/en/poster-1440x2160.png")
im.resize((720, 1080), Image.LANCZOS).save("store/en/poster-720x1080.png")
print("ok")
