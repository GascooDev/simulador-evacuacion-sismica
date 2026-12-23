#!/usr/bin/env python3
"""
Genera los modelos 3D (.obj + .mtl) del mobiliario que carga el simulador con Assimp.
Cada modelo se arma con cajas (en metros) y cada caja tiene un material con color difuso (Kd).
Uso:  python generar_modelos.py  [carpeta_destino]
"""
import os, sys

MATERIALES = {
    "madera":       (0.55, 0.36, 0.20),
    "madera_clara": (0.78, 0.62, 0.42),
    "melamina":     (0.86, 0.84, 0.78),
    "metal":        (0.36, 0.38, 0.42),
    "metal_claro":  (0.62, 0.64, 0.68),
    "negro":        (0.07, 0.07, 0.08),
    "pantalla":     (0.10, 0.16, 0.28),
    "azul":         (0.15, 0.30, 0.62),
    "rojo":         (0.68, 0.14, 0.12),
    "verde":        (0.16, 0.50, 0.24),
    "amarillo":     (0.85, 0.70, 0.18),
    "blanco":       (0.95, 0.95, 0.92),
    "terracota":    (0.70, 0.36, 0.22),
    "hoja":         (0.20, 0.55, 0.18),
    "gris":         (0.55, 0.55, 0.55),
}

def caja(x0, y0, z0, x1, y1, z1, mat):
    return (min(x0, x1), min(y0, y1), min(z0, z1), max(x0, x1), max(y0, y1), max(z0, z1), mat)

def pupitre():
    c = []
    c.append(caja(-0.35, 0.72, -0.40, 0.35, 0.76, 0.00, "madera_clara"))  # tablero
    c.append(caja(-0.30, 0.54, -0.38, 0.30, 0.56, -0.05, "metal"))        # rejilla de libros
    for x in (-0.31, 0.29):
        for z in (-0.39, -0.03):
            c.append(caja(x, 0.0, z, x + 0.02, 0.72, z + 0.02, "metal"))  # patas mesa
    c.append(caja(-0.25, 0.42, 0.04, 0.25, 0.46, 0.40, "madera_clara"))  # asiento
    c.append(caja(-0.25, 0.46, 0.36, 0.25, 0.80, 0.40, "madera_clara"))  # respaldo
    for x in (-0.23, 0.21):
        for z in (0.06, 0.36):
            c.append(caja(x, 0.0, z, x + 0.02, 0.42, z + 0.02, "metal"))  # patas silla
    return c

def mesa():
    c = [caja(-0.60, 0.72, -0.35, 0.60, 0.76, 0.35, "madera")]
    for x in (-0.57, 0.54):
        for z in (-0.32, 0.29):
            c.append(caja(x, 0.0, z, x + 0.03, 0.72, z + 0.03, "madera"))
    c.append(caja(-0.57, 0.35, -0.33, 0.57, 0.70, -0.31, "madera"))  # faldón frontal
    return c

def estante():
    c = []
    c.append(caja(-0.45, 0.0, -0.18, -0.43, 2.0, 0.18, "madera"))   # lado izq
    c.append(caja(0.43, 0.0, -0.18, 0.45, 2.0, 0.18, "madera"))     # lado der
    c.append(caja(-0.45, 0.0, -0.18, 0.45, 2.0, -0.16, "madera"))   # fondo
    colores = ["rojo", "azul", "verde", "amarillo", "blanco", "negro"]
    k = 0
    for i, y in enumerate((0.0, 0.45, 0.90, 1.35, 1.80, 1.98)):
        c.append(caja(-0.43, y, -0.16, 0.43, y + 0.02, 0.18, "madera"))
        if y < 1.9:  # libros sobre la repisa
            x = -0.41
            while x < 0.36:
                ancho = 0.04 + 0.03 * ((k * 7) % 3)
                alto = 0.24 + 0.05 * ((k * 5) % 4)
                c.append(caja(x, y + 0.02, -0.14, x + ancho, y + 0.02 + alto, 0.12, colores[k % len(colores)]))
                x += ancho + 0.006
                k += 1
    return c

def monitor():
    return [
        caja(-0.12, 0.00, -0.08, 0.12, 0.02, 0.08, "negro"),   # base
        caja(-0.02, 0.02, -0.03, 0.02, 0.14, 0.01, "negro"),   # cuello
        caja(-0.25, 0.12, -0.04, 0.25, 0.45, 0.00, "negro"),   # marco
        caja(-0.23, 0.14, 0.00, 0.23, 0.43, 0.01, "pantalla"), # pantalla (frente +z)
    ]

def archivador():
    c = [caja(-0.25, 0.0, -0.30, 0.25, 1.30, 0.30, "metal_claro")]
    for i in range(4):
        y = 0.05 + i * 0.31
        c.append(caja(-0.23, y + 0.27, 0.30, 0.23, y + 0.285, 0.305, "metal"))  # junta cajón
        c.append(caja(-0.08, y + 0.18, 0.30, 0.08, y + 0.20, 0.33, "negro"))    # tirador
    return c

def lampara():
    return [
        caja(-0.05, 0.13, -0.05, 0.05, 0.15, 0.05, "metal"),    # soporte
        caja(-0.20, 0.09, -0.20, 0.20, 0.13, 0.20, "metal_claro"),
        caja(-0.30, 0.03, -0.30, 0.30, 0.09, 0.30, "metal_claro"),
        caja(-0.28, 0.00, -0.28, 0.28, 0.03, 0.28, "blanco"),   # difusor
    ]

def banca():
    c = [caja(-0.80, 0.40, -0.20, 0.80, 0.45, 0.20, "madera")]
    for x in (-0.70, 0.66):
        c.append(caja(x, 0.0, -0.18, x + 0.04, 0.40, 0.18, "metal"))
    return c

def maceta():
    c = [caja(-0.22, 0.0, -0.22, 0.22, 0.40, 0.22, "terracota"),
         caja(-0.04, 0.40, -0.04, 0.04, 0.80, 0.04, "madera")]
    for (x, y, z, s) in ((0, 0.75, 0, 0.25), (-0.12, 0.95, 0.05, 0.18), (0.10, 1.05, -0.06, 0.16), (0.0, 1.15, 0.08, 0.12)):
        c.append(caja(x - s, y, z - s, x + s, y + 0.12, z + s, "hoja"))
    return c

def mostrador():
    c = [caja(-1.0, 0.0, -0.30, 1.0, 1.0, 0.30, "melamina"),
         caja(-1.05, 1.0, -0.35, 1.05, 1.05, 0.35, "madera"),
         caja(-1.0, 0.1, 0.30, 1.0, 0.9, 0.31, "azul")]
    return c

MODELOS = {
    "pupitre": pupitre, "mesa": mesa, "estante": estante, "monitor": monitor,
    "archivador": archivador, "lampara": lampara, "banca": banca,
    "maceta": maceta, "mostrador": mostrador,
}

CARAS = [  # (normal, indices de vértices de la caja en orden antihorario visto desde fuera)
    ((1, 0, 0), (1, 3, 7, 5)), ((-1, 0, 0), (0, 4, 6, 2)),
    ((0, 1, 0), (2, 6, 7, 3)), ((0, -1, 0), (0, 1, 5, 4)),
    ((0, 0, 1), (4, 5, 7, 6)), ((0, 0, -1), (0, 2, 3, 1)),
]

def escribir(nombre, cajas, destino):
    usados = sorted(set(b[6] for b in cajas))
    with open(os.path.join(destino, nombre + ".mtl"), "w") as m:
        for mat in usados:
            r, g, b = MATERIALES[mat]
            m.write(f"newmtl {mat}\nKa 0 0 0\nKd {r:.3f} {g:.3f} {b:.3f}\nKs 0.1 0.1 0.1\nNs 20\nd 1\n\n")
    with open(os.path.join(destino, nombre + ".obj"), "w") as f:
        f.write(f"# Modelo '{nombre}' generado por generar_modelos.py (unidades: metros)\n")
        f.write(f"mtllib {nombre}.mtl\n")
        for n, _ in CARAS:
            f.write("vn %d %d %d\n" % n)
        base = 0
        for (x0, y0, z0, x1, y1, z1, mat) in cajas:
            f.write(f"usemtl {mat}\n")
            for i in range(8):
                x = x1 if i & 1 else x0
                y = y1 if i & 2 else y0
                z = z1 if i & 4 else z0
                f.write(f"v {x:.4f} {y:.4f} {z:.4f}\n")
            for k, (_, idx) in enumerate(CARAS):
                f.write("f " + " ".join(f"{base + i + 1}//{k + 1}" for i in idx) + "\n")
            base += 8

if __name__ == "__main__":
    destino = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "assets", "modelos")
    os.makedirs(destino, exist_ok=True)
    for nombre, fn in MODELOS.items():
        escribir(nombre, fn(), destino)
        print("generado", nombre)
