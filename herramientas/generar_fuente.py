# =====================================================================
#  generar_fuente.py — Atlas de la tipografía del HUD
#
#  Usa Aileron Regular (Sora Sagano / dotcolon.net, licencia CC0), la que
#  Pillow trae incrustada. Esa versión solo tiene ASCII: las vocales con
#  tilde, la ñ, la ü y los signos ¡ ¿ se componen aquí sobre la letra base
#  (dibujadas a 4× y reducidas, para que queden suavizadas).
#
#  Uso:  python herramientas/generar_fuente.py [carpeta_salida]
#  Sale: aileron_64.png (blanco con alfa) y aileron_64.txt (métricas):
#        "linea alto ascenso" y luego "codigo x y ancho alto dx dy avance"
#        (dx, dy: desde el origen de la letra en la línea base, y hacia arriba)
# =====================================================================
import base64, inspect, io, os, re, sys
from PIL import Image, ImageDraw, ImageFont
import PIL.ImageFont as F

salida = sys.argv[1] if len(sys.argv) > 1 else "assets/fuentes"
os.makedirs(salida, exist_ok=True)
TAM, SS = 64, 4                                   # tamaño en px y sobremuestreo para las marcas

src = inspect.getsource(F.load_default)
ttf = base64.b64decode(re.search(r'b64decode\(b"""(.*?)"""', src, re.S).group(1).replace("\n", ""))
fuente = ImageFont.truetype(io.BytesIO(ttf), TAM)
grande = ImageFont.truetype(io.BytesIO(ttf), TAM * SS)
ascenso, descenso = fuente.getmetrics()

# letra base y marca de cada carácter compuesto
COMPUESTOS = {
    "Á": ("A", "aguda"), "É": ("E", "aguda"), "Í": ("I", "aguda"), "Ó": ("O", "aguda"), "Ú": ("U", "aguda"),
    "á": ("a", "aguda"), "é": ("e", "aguda"), "í": ("ı", "aguda"), "ó": ("o", "aguda"), "ú": ("u", "aguda"),
    "Ñ": ("N", "tilde"), "ñ": ("n", "tilde"), "Ü": ("U", "dieresis"), "ü": ("u", "dieresis"),
    "¡": ("!", "invertido"), "¿": ("?", "invertido"), "—": ("-", "raya"), "°": ("o", "grado"),
}

def glifo(ch):
    """Imagen (modo L, tamaño TAM) del carácter, su desplazamiento y su avance."""
    base, marca = COMPUESTOS.get(ch, (ch, None))
    if base == "ı": base = "i"; marca = "aguda_sin_punto"
    avance = fuente.getlength(base) if marca != "raya" else fuente.getlength("-") * 2.2
    W, H = int(avance * SS) + 8 * SS, (ascenso + descenso + 24) * SS
    im = Image.new("L", (W, H), 0)
    d = ImageDraw.Draw(im)
    oy = 22 * SS                                      # margen arriba para las marcas
    if marca == "invertido":
        tmp = Image.new("L", (W, H), 0)
        ImageDraw.Draw(tmp).text((4 * SS, oy), base, font=grande, fill=255)
        bb = tmp.getbbox()
        if bb:
            pieza = tmp.crop(bb).rotate(180)
            # el signo invertido baja por debajo de la línea base, como en la tipografía real
            y0 = oy + int(ascenso * SS * 0.30)
            im.paste(pieza, (bb[0], y0))
    elif marca == "raya":
        y = oy + int(ascenso * SS * 0.62)
        d.rectangle([2 * SS, y, W - 6 * SS, y + int(TAM * 0.07 * SS)], fill=255)
    else:
        if marca == "aguda_sin_punto":                # í: la i sin su punto
            tmp = Image.new("L", (W, H), 0)
            ImageDraw.Draw(tmp).text((4 * SS, oy), "l", font=grande, fill=255)   # el trazo de la l, a la altura de la x
            bb = tmp.getbbox()
            alto_x = int(fuente.getbbox("x")[3] - fuente.getbbox("x")[1]) * SS
            if bb: im.paste(tmp.crop((bb[0], bb[3] - alto_x, bb[2], bb[3])), (bb[0], bb[3] - alto_x))
        else:
            d.text((4 * SS, oy), base, font=grande, fill=255)
        bb = im.getbbox() or (0, oy, W, oy + 10)
        cx = (bb[0] + bb[2]) / 2
        arriba = bb[1]
        g = TAM * 0.075 * SS                          # grosor del trazo de la marca
        if marca in ("aguda", "aguda_sin_punto"):
            y1 = arriba - 3 * SS
            d.polygon([(cx - 3 * SS, y1), (cx + 1 * SS, y1), (cx + 9 * SS, y1 - 13 * SS), (cx + 9 * SS - g * 1.4, y1 - 13 * SS - g * 0.4)], fill=255)
        elif marca == "tilde":
            y1 = arriba - 6 * SS
            pts = [(cx - 11 * SS + i * SS, y1 - 4 * SS * __import__("math").sin((i / 22.0) * 2 * 3.14159)) for i in range(23)]
            d.line(pts, fill=255, width=int(g))
        elif marca == "dieresis":
            y1 = arriba - 8 * SS
            r = g * 0.75
            for dx in (-6 * SS, 6 * SS): d.ellipse([cx + dx - r, y1 - r, cx + dx + r, y1 + r], fill=255)
        elif marca == "grado":
            im = Image.new("L", (W, H), 0); d = ImageDraw.Draw(im)
            r = TAM * 0.16 * SS; c = (W / 2, oy + ascenso * SS * 0.25)
            d.ellipse([c[0] - r, c[1] - r, c[0] + r, c[1] + r], outline=255, width=int(g))
            avance = fuente.getlength("o") * 0.7
    im = im.resize((W // SS, H // SS), Image.LANCZOS)
    return im, 22, avance                             # 22 px de margen superior

caracteres = [chr(c) for c in range(32, 127)] + list(COMPUESTOS) + ["·"]
piezas = []
for ch in caracteres:
    im, margen, avance = glifo(ch)
    bb = im.getbbox()
    if not bb: piezas.append((ch, None, 0, 0, avance)); continue
    recorte = im.crop(bb)
    # dx desde el origen (4 px de margen izquierdo), dy = altura del borde superior sobre la línea base
    dx = bb[0] - 4
    dy = (margen + ascenso) - bb[1]
    piezas.append((ch, recorte, dx, dy, avance))

# empaquetado por filas en un atlas de 1024 de ancho
ANCHO, x, y, alto_fila = 1024, 2, 2, 0
pos = []
for ch, im, dx, dy, av in piezas:
    if im is None: pos.append((0, 0)); continue
    if x + im.width + 2 > ANCHO: x, y, alto_fila = 2, y + alto_fila + 3, 0
    pos.append((x, y)); x += im.width + 3; alto_fila = max(alto_fila, im.height)
ALTO = 1 << (y + alto_fila + 4 - 1).bit_length()
atlas = Image.new("LA", (ANCHO, ALTO), (255, 0))
with open(os.path.join(salida, "aileron_64.txt"), "w", encoding="utf-8") as f:
    f.write("%d %d %d\n" % (TAM, ascenso + descenso, ascenso))
    for (ch, im, dx, dy, av), (px, py) in zip(piezas, pos):
        if im is not None:
            atlas.paste(Image.merge("LA", (Image.new("L", im.size, 255), im)), (px, py))
            f.write("%d %d %d %d %d %d %d %.2f\n" % (ord(ch), px, py, im.width, im.height, dx, dy, av))
        else:
            f.write("%d 0 0 0 0 0 0 %.2f\n" % (ord(ch), av))
atlas.save(os.path.join(salida, "aileron_64.png"))
print("ATLAS", ANCHO, "x", ALTO, "glifos", len(piezas))
