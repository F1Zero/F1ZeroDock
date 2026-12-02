# Genera src/app.ico (F1Zero Dock): cuadro redondeado oscuro, barra de dock y franja de velocidad
from PIL import Image, ImageDraw
S = 256
def make(s):
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    # fondo con degradado vertical
    bg = Image.new("RGBA", (S, S))
    for y in range(S):
        t = y / S
        c = (int(28 + 10 * t), int(30 + 6 * t), int(48 + 20 * t), 255)
        ImageDraw.Draw(bg).line([(0, y), (S, y)], fill=c)
    mask = Image.new("L", (S, S), 0)
    ImageDraw.Draw(mask).rounded_rectangle([8, 8, S - 8, S - 8], radius=56, fill=255)
    im.paste(bg, (0, 0), mask)
    # franjas de velocidad (rojo F1)
    for i, (y, w) in enumerate([(70, 150), (100, 110), (130, 70)]):
        d.rounded_rectangle([40, y, 40 + w, y + 16], radius=8, fill=(255, 64, 64, 255) if i == 0 else (255, 110, 80, 220 - i * 40))
    # barra del dock
    d.rounded_rectangle([34, 168, S - 34, 214], radius=16, fill=(255, 255, 255, 40))
    cols = [(96, 205, 255), (130, 230, 140), (255, 200, 61), (255, 107, 107)]
    for i, c in enumerate(cols):
        x = 52 + i * 42
        d.rounded_rectangle([x, 178, x + 28, 204], radius=7, fill=c + (255,))
    return im
img = make(S)
img.save("src/app.ico", sizes=[(16, 16), (20, 20), (24, 24), (32, 32), (40, 40), (48, 48), (64, 64), (256, 256)])
img.save("src/app_preview.png")
print("ok")
