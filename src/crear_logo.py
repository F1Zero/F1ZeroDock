# Genera src/logo_default.gif: emblema original "F1" con lineas de velocidad y destello.
# (Logo libre que se incrusta en el .exe; cada quien puede poner su propio GIF.)
from PIL import Image, ImageDraw, ImageFont, ImageChops
import math, os
W, H, K = 132, 72, 4            # tamano final y sobremuestreo
FONT = r"C:\Windows\Fonts\seguibli.ttf"
if not os.path.exists(FONT): FONT = r"C:\Windows\Fonts\segoeuib.ttf"

def badge_mask():
    m = Image.new("L", (W*K, H*K), 0); d = ImageDraw.Draw(m)
    # paralelogramo con esquinas suaves (forma de cuña de carreras)
    x0, x1, y0, y1, sk = 34*K, 126*K, 10*K, 62*K, 16*K
    d.polygon([(x0+sk, y0), (x1, y0), (x1-sk, y1), (x0, y1)], fill=255)
    return m

def frame(t):
    big = Image.new("RGBA", (W*K, H*K), (0, 0, 0, 0))
    # degradado rojo -> naranja dentro de la cuna
    grad = Image.new("RGBA", (W*K, H*K))
    gd = ImageDraw.Draw(grad)
    for x in range(W*K):
        u = x / (W*K)
        gd.line([(x, 0), (x, H*K)], fill=(int(230 + 25*u), int(40 + 90*u), int(50 - 20*u), 255))
    mask = badge_mask()
    big.paste(grad, (0, 0), mask)
    d = ImageDraw.Draw(big)
    # lineas de velocidad (se desplazan)
    for i, (y, ln) in enumerate([(20, 26), (34, 34), (48, 22)]):
        off = ((t * 3 + i * 7) % 14)
        x1 = (32 - off) * K; x0 = x1 - ln * K
        d.rounded_rectangle([x0, (y-2)*K, x1, (y+2)*K], radius=2*K, fill=(255, 120, 60, 255) if i != 1 else (255, 255, 255, 255))
    # texto F1
    f = ImageFont.truetype(FONT, 40*K)
    d.text((80*K, 35*K), "F1", font=f, fill=(255, 255, 255, 255), anchor="mm")
    # destello diagonal
    sx = (-30 + t * 10) * K
    shine = Image.new("L", (W*K, H*K), 0)
    ImageDraw.Draw(shine).polygon([(sx, 0), (sx + 12*K, 0), (sx - 14*K, H*K), (sx - 26*K, H*K)], fill=150)
    shine = ImageChops.multiply(shine, mask)
    white = Image.new("RGBA", (W*K, H*K), (255, 255, 255, 255))
    big = Image.composite(Image.blend(big, white, 0.55), big, shine)
    return big.resize((W, H), Image.LANCZOS)

frames, durs = [], []
for t in range(18):
    frames.append(frame(t)); durs.append(45)
frames.append(frame(40)); durs.append(1400)   # pausa sin destello
out = []
for im in frames:
    a = im.getchannel("A").point(lambda v: 255 if v > 110 else 0)
    rgb = im.convert("RGB").quantize(colors=255, method=Image.MEDIANCUT)
    p = rgb.copy(); p.putpalette(rgb.getpalette()[:255*3] + [0, 0, 0])
    p.paste(255, mask=Image.eval(a, lambda v: 255 - v))
    out.append(p)
out[0].save("src/logo_default.gif", save_all=True, append_images=out[1:], duration=durs, loop=0, transparency=255, disposal=2)
frames[3].save("src/logo_preview.png")
print("ok", os.path.getsize("src/logo_default.gif"))
