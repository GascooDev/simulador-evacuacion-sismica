#!/usr/bin/env python3
"""
generar_personajes.py — Personajes 3D articulados (hombres y mujeres) para el simulador.

Cada personaje es distinto: estatura, complexión, tono de piel, rostro, peinado, ropa y
accesorios (lentes, barba, mochila, corbata, gorra, bata, chaleco de brigadista...).

Salida (carpeta assets/personajes):
  <nombre>.obj / <nombre>.mtl   un objeto OBJ ("o") por parte articulada:
        cuerpo                  pelvis, torso, cuello y cabeza   (origen: centro de la cadera)
        brazo_i / brazo_d       brazo superior                   (origen: hombro)
        antebrazo_i / _d        antebrazo y mano                 (origen: codo)
        muslo_i / muslo_d       muslo                            (origen: articulación de la cadera)
        pierna_i / pierna_d     pierna                           (origen: rodilla)
        pie_i / pie_d           zapato                           (origen: tobillo)
        falda                   falda, vestido o faldón de bata  (origen: centro de la cadera; opcional)
  personajes.txt          medidas de las articulaciones para animar (caminar / agacharse)

Unidades: metros. El personaje mira hacia +z, +y arriba; su izquierda es +x.
Uso:  python generar_personajes.py [carpeta_destino]
"""
import math
import os
import sys

# =====================================================================
#  Álgebra mínima
# =====================================================================
def add(a, b): return (a[0] + b[0], a[1] + b[1], a[2] + b[2])
def sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def mul(a, s): return (a[0] * s, a[1] * s, a[2] * s)
def dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def unit(a):
    l = math.sqrt(dot(a, a))
    return (a[0] / l, a[1] / l, a[2] / l) if l > 1e-12 else (0.0, 1.0, 0.0)
def rot_x(g):
    c, s = math.cos(math.radians(g)), math.sin(math.radians(g))
    return ((1, 0, 0), (0, c, -s), (0, s, c))
def rot_y(g):
    c, s = math.cos(math.radians(g)), math.sin(math.radians(g))
    return ((c, 0, s), (0, 1, 0), (-s, 0, c))
def rot_z(g):
    c, s = math.cos(math.radians(g)), math.sin(math.radians(g))
    return ((c, -s, 0), (s, c, 0), (0, 0, 1))
def mat_vec(m, v): return tuple(m[i][0] * v[0] + m[i][1] * v[1] + m[i][2] * v[2] for i in range(3))
def mat_mul(a, b): return tuple(tuple(sum(a[i][k] * b[k][j] for k in range(3)) for j in range(3)) for i in range(3))
def tono(c, f): return tuple(min(1.0, max(0.0, x * f)) for x in c)


# =====================================================================
#  Primitivas (cada una con normales suaves y triángulos hacia afuera)
# =====================================================================
class Prim:
    def __init__(self, color):
        self.color = color
        self.p, self.n, self.t = [], [], []

    def mover(self, R=None, T=(0.0, 0.0, 0.0)):
        if R is not None:
            self.p = [mat_vec(R, q) for q in self.p]
            self.n = [mat_vec(R, q) for q in self.n]
        self.p = [add(q, T) for q in self.p]
        return self


def _limpiar_y_orientar(pr, interior):
    """Quita triángulos degenerados y orienta cada uno para que su normal apunte hacia afuera
    (lejos del punto interior que devuelve interior(centroide))."""
    nuevos = []
    for (a, b, c) in pr.t:
        pa, pb, pc = pr.p[a], pr.p[b], pr.p[c]
        fn = cross(sub(pb, pa), sub(pc, pa))
        if dot(fn, fn) < 1e-16:
            continue
        cen = mul(add(add(pa, pb), pc), 1.0 / 3.0)
        if dot(fn, sub(cen, interior(cen))) < 0:
            b, c = c, b
        nuevos.append((a, b, c))
    pr.t = nuevos


def _normales_suaves(pr, desde=0):
    acc = [(0.0, 0.0, 0.0)] * len(pr.p)
    for (a, b, c) in pr.t:
        if a < desde:
            continue
        fn = cross(sub(pr.p[b], pr.p[a]), sub(pr.p[c], pr.p[a]))
        for i in (a, b, c):
            acc[i] = add(acc[i], fn)
    for i in range(desde, len(pr.p)):
        pr.n[i] = unit(acc[i])


def elipsoide(c, r, color, seg=16, anillos=10, v0=0.0, v1=math.pi, u0=0.0, u1=2 * math.pi, R=None):
    """Elipsoide (o una porción: v = ángulo polar desde +y, u = longitud; u = 90° es el frente +z)."""
    pr = Prim(color)
    cerrado = abs((u1 - u0) - 2 * math.pi) < 1e-6
    nu = seg if cerrado else seg + 1
    for k in range(anillos + 1):
        v = v0 + (v1 - v0) * k / anillos
        for j in range(nu):
            u = u0 + (u1 - u0) * j / seg
            d = (math.sin(v) * math.cos(u), math.cos(v), math.sin(v) * math.sin(u))
            pr.p.append((r[0] * d[0], r[1] * d[1], r[2] * d[2]))
            pr.n.append(unit((d[0] / r[0], d[1] / r[1], d[2] / r[2])))
    for k in range(anillos):
        for j in range(seg):
            j2 = (j + 1) % nu if cerrado else j + 1
            a, b = k * nu + j, k * nu + j2
            cc, dd = (k + 1) * nu + j, (k + 1) * nu + j2
            pr.t += [(a, cc, b), (b, cc, dd)]
    _limpiar_y_orientar(pr, lambda q: (0.0, 0.0, 0.0))
    return pr.mover(R, c)


def loft(secs, color, seg=16, tapas=(True, True), R=None, T=(0.0, 0.0, 0.0)):
    """Superficie que une elipses horizontales. secs = [(y, rx, rz[, cx, cz])]."""
    secs = [tuple(s) + (0.0, 0.0)[: 5 - len(s)] for s in secs]
    pr = Prim(color)
    for (y, rx, rz, cx, cz) in secs:
        for j in range(seg):
            a = 2 * math.pi * j / seg
            pr.p.append((cx + rx * math.cos(a), y, cz + rz * math.sin(a)))
            pr.n.append((0.0, 1.0, 0.0))
    for i in range(len(secs) - 1):
        for j in range(seg):
            a, b = i * seg + j, i * seg + (j + 1) % seg
            cc, dd = (i + 1) * seg + j, (i + 1) * seg + (j + 1) % seg
            pr.t += [(a, cc, b), (b, cc, dd)]

    def eje(q):
        # punto del eje (interpolado entre secciones) a la altura del centroide
        for i in range(len(secs) - 1):
            y0, y1 = secs[i][0], secs[i + 1][0]
            if min(y0, y1) - 1e-9 <= q[1] <= max(y0, y1) + 1e-9:
                t = 0.0 if abs(y1 - y0) < 1e-9 else (q[1] - y0) / (y1 - y0)
                return (secs[i][3] + (secs[i + 1][3] - secs[i][3]) * t, q[1],
                        secs[i][4] + (secs[i + 1][4] - secs[i][4]) * t)
        s = secs[0] if abs(q[1] - secs[0][0]) < abs(q[1] - secs[-1][0]) else secs[-1]
        return (s[3], q[1], s[4])

    _limpiar_y_orientar(pr, eje)
    _normales_suaves(pr)
    for extremo, vecino, usar in ((0, 1, tapas[0]), (len(secs) - 1, len(secs) - 2, tapas[1])):
        y, rx, rz, cx, cz = secs[extremo]
        if not usar or rx < 1e-6 or rz < 1e-6:
            continue
        hacia = (0.0, 1.0 if y > secs[vecino][0] else -1.0, 0.0)
        base = len(pr.p)
        pr.p.append((cx, y, cz)); pr.n.append(hacia)
        for j in range(seg):
            a = 2 * math.pi * j / seg
            pr.p.append((cx + rx * math.cos(a), y, cz + rz * math.sin(a))); pr.n.append(hacia)
        for j in range(seg):
            a, b = base + 1 + j, base + 1 + (j + 1) % seg
            fn = cross(sub(pr.p[a], pr.p[base]), sub(pr.p[b], pr.p[base]))
            pr.t.append((base, a, b) if dot(fn, hacia) > 0 else (base, b, a))
    return pr.mover(R, T)


def rot_desde_y(d):
    """Matriz que lleva el eje +y a la dirección d (Rodrigues)."""
    d = unit(d)
    k = cross((0.0, 1.0, 0.0), d)
    s = math.sqrt(dot(k, k))
    c = d[1]
    if s < 1e-9:
        return ((1, 0, 0), (0, 1, 0), (0, 0, 1)) if c > 0 else ((1, 0, 0), (0, -1, 0), (0, 0, -1))
    k = mul(k, 1.0 / s)
    K = ((0, -k[2], k[1]), (k[2], 0, -k[0]), (-k[1], k[0], 0))
    I = ((1, 0, 0), (0, 1, 0), (0, 0, 1))
    KK = mat_mul(K, K)
    return tuple(tuple(I[i][j] + s * K[i][j] + (1 - c) * KK[i][j] for j in range(3)) for i in range(3))


def barra(p0, p1, g, color):
    """Barra delgada de sección cuadrada entre dos puntos."""
    d = sub(p1, p0)
    L = math.sqrt(dot(d, d))
    return caja(mul(add(p0, p1), 0.5), (g, L / 2 + g, g), color, R=rot_desde_y(d))


def caja(c, m, color, R=None):
    """Caja de semiejes m (normales planas por cara)."""
    pr = Prim(color)
    caras = [((1, 0, 0), (1, 3, 7, 5)), ((-1, 0, 0), (0, 4, 6, 2)), ((0, 1, 0), (2, 6, 7, 3)),
             ((0, -1, 0), (0, 1, 5, 4)), ((0, 0, 1), (4, 5, 7, 6)), ((0, 0, -1), (0, 2, 3, 1))]
    esq = [((m[0] if i & 1 else -m[0]), (m[1] if i & 2 else -m[1]), (m[2] if i & 4 else -m[2])) for i in range(8)]
    for (n, idx) in caras:
        b = len(pr.p)
        for i in idx:
            pr.p.append(esq[i]); pr.n.append(n)
        pr.t += [(b, b + 1, b + 2), (b, b + 2, b + 3)]
    _limpiar_y_orientar(pr, lambda q: (0.0, 0.0, 0.0))
    return pr.mover(R, c)


# =====================================================================
#  Paletas
# =====================================================================
PIEL = {
    "clara":        (0.93, 0.77, 0.65),
    "trigueña":     (0.82, 0.62, 0.47),
    "morena_clara": (0.74, 0.54, 0.40),
    "morena":       (0.64, 0.45, 0.32),
    "oscura":       (0.46, 0.31, 0.22),
}
PELO = {
    "negro":    (0.07, 0.06, 0.06),
    "castaño":  (0.30, 0.18, 0.10),
    "castaño_oscuro": (0.17, 0.11, 0.07),
    "canoso":   (0.72, 0.72, 0.70),
    "gris":     (0.45, 0.44, 0.43),
    "rojizo":   (0.45, 0.20, 0.10),
}
C = {
    "blanco": (0.94, 0.94, 0.92), "negro": (0.08, 0.08, 0.09), "gris": (0.50, 0.50, 0.52),
    "gris_osc": (0.26, 0.27, 0.29), "jean": (0.20, 0.30, 0.50), "jean_osc": (0.13, 0.17, 0.28),
    "marron": (0.38, 0.25, 0.15), "beige": (0.78, 0.70, 0.56), "naranja": (1.0, 0.45, 0.05),
    "plata": (0.86, 0.88, 0.86), "celeste": (0.62, 0.78, 0.92), "azul_marino": (0.12, 0.16, 0.32),
    "azul": (0.18, 0.34, 0.68), "rojo": (0.75, 0.14, 0.12), "verde": (0.18, 0.48, 0.28),
    "oliva": (0.40, 0.42, 0.22), "lila": (0.64, 0.52, 0.78), "rosa": (0.88, 0.48, 0.60),
    "granate": (0.45, 0.10, 0.14), "mostaza": (0.82, 0.62, 0.16), "turquesa": (0.12, 0.52, 0.55),
    "cafe": (0.30, 0.20, 0.13),
}
LABIOS_H = (0.62, 0.38, 0.33)
LABIOS_M = (0.72, 0.28, 0.32)
IRIS = (0.18, 0.11, 0.07)


# =====================================================================
#  Esqueleto y proporciones
# =====================================================================
# (fracción de la estatura, rx, rz) — anchos para la estatura base de cada sexo
TORSO = {
    "H": [(0.505, 0.135, 0.092), (0.53, 0.150, 0.100), (0.575, 0.158, 0.104), (0.62, 0.145, 0.097),
          (0.68, 0.148, 0.104), (0.74, 0.150, 0.110), (0.79, 0.160, 0.106), (0.815, 0.165, 0.098),
          (0.84, 0.140, 0.084), (0.86, 0.072, 0.058)],
    "M": [(0.505, 0.140, 0.095), (0.53, 0.160, 0.104), (0.575, 0.168, 0.108), (0.625, 0.126, 0.088),
          (0.68, 0.133, 0.094), (0.735, 0.138, 0.100), (0.785, 0.144, 0.095), (0.81, 0.148, 0.088),
          (0.835, 0.126, 0.076), (0.856, 0.064, 0.052)],
}
BASE = {"H": 1.72, "M": 1.62}

# Pose de protección (agachado = 1). DEBE coincidir con src/Personajes.cpp:
# se usa para modelar la falda ya acomodada sobre los muslos.
POSE_MUSLO, POSE_RODILLA, POSE_INCLINACION = 78.0, 138.0, 32.0


class Personaje:
    def __init__(self, d):
        self.d = d
        self.partes = {k: [] for k in ("cuerpo", "brazo_i", "antebrazo_i", "brazo_d", "antebrazo_d",
                                       "muslo_i", "pierna_i", "pie_i", "muslo_d", "pierna_d", "pie_d", "falda",
                                       "falda_agachada")}
        sx = d["sexo"]
        H = d["altura"]
        self.H = H
        self.k = H / BASE[sx]                           # escala de longitudes
        self.w = self.k * d.get("complexion", 1.0)       # escala de grosores
        self.cadera_y = 0.53 * H
        self.cadera_x = (0.083 if sx == "H" else 0.088) * self.w
        self.rodilla_y = 0.285 * H
        self.tobillo_y = 0.045 * H
        self.hombro_y = (0.815 if sx == "H" else 0.81) * H
        self.hombro_x = (0.170 if sx == "H" else 0.150) * self.w
        self.brazo_l = 0.186 * H
        self.antebrazo_l = 0.146 * H
        self.r_brazo = (0.044 if sx == "H" else 0.037) * self.w
        # cabeza (crece menos que el cuerpo)
        kc = 1.06 * (H / BASE[sx]) ** 0.35
        self.rc = tuple(x * kc for x in ((0.078, 0.112, 0.098) if sx == "H" else (0.073, 0.106, 0.093)))
        self.hc = H - self.rc[1]
        self.torso = [(f * H, rx * self.w, rz * self.w) for (f, rx, rz) in TORSO[sx]]
        self.abduccion = self._abduccion()

    # -------- utilidades --------
    def agregar(self, parte, prim):
        self.partes[parte].append(prim)

    def torso_rx(self, y):
        t = self.torso
        for i in range(len(t) - 1):
            if t[i][0] <= y <= t[i + 1][0]:
                f = (y - t[i][0]) / (t[i + 1][0] - t[i][0])
                return t[i][1] + (t[i + 1][1] - t[i][1]) * f, t[i][2] + (t[i + 1][2] - t[i][2]) * f
        return t[-1][1], t[-1][2]

    def _abduccion(self):
        """Ángulo mínimo (grados) que separa los brazos del torso y la cadera."""
        req = 3.0
        for caida in (0.17, 0.24, 0.31, 0.38, 0.45, 0.52):
            y = self.hombro_y - caida
            if y < self.torso[0][0]:
                continue
            rx, _ = self.torso_rx(y)
            if self.d.get("abrigo") in ("bata", "blazer", "cardigan", "chaleco"):
                rx += 0.014
            if self.d.get("abrigo") == "bata" and y < 0.60 * self.H:
                rx += 0.04
            r = self.r_brazo * (1.05 if caida < self.brazo_l else 0.85)
            necesario = (rx + r - self.hombro_x) / caida
            if necesario > 0:
                req = max(req, math.degrees(math.asin(min(0.9, necesario))))
        return min(req, 7.5)

    def frente(self, y, x, capa=0.0):
        """z de la superficie delantera de la camisa (capa = grosor extra de una prenda exterior)."""
        rx, rz = self.torso_rx(y)
        b = self.busto(y)
        rxe, rze = rx + 0.004 + capa, rz + 0.004 + b + capa
        return b * 0.6 + rze * math.sqrt(max(0.0, 1 - (x / rxe) ** 2))

    def tira(self, filas, color, off=0.003, capa=0.0, parte="cuerpo"):
        """Banda pegada al pecho: filas = [(y, x_centro, medio_ancho)] de arriba hacia abajo.
        Cada vértice se apoya sobre la superficie, así la prenda sigue al cuerpo en cualquier pose."""
        pr = Prim(color)
        cols = (-1.0, -0.5, 0.0, 0.5, 1.0)
        finas = [filas[0]]                     # subdivide para seguir bien las curvas (busto)
        for (a, b) in zip(filas, filas[1:]):
            n = max(1, int(math.ceil(abs(a[0] - b[0]) / 0.012)))
            for k in range(1, n + 1):
                f = k / n
                finas.append(tuple(a[i] + (b[i] - a[i]) * f for i in range(3)))
        filas = finas
        for (y, xc, hw) in filas:
            for k in cols:
                x = xc + k * hw
                pr.p.append((x, y, self.frente(y, x, capa) + off))
                pr.n.append((0.0, 0.0, 1.0))
        n = len(cols)
        for i in range(len(filas) - 1):
            for j in range(n - 1):
                a, b, c, e = i * n + j, i * n + j + 1, (i + 1) * n + j, (i + 1) * n + j + 1
                pr.t += [(a, c, b), (b, c, e)]
        _limpiar_y_orientar(pr, lambda q: (q[0], q[1], q[2] - 1.0))
        _normales_suaves(pr)
        self.agregar(parte, pr)

    def busto(self, y):
        """Volumen adicional del pecho en mujeres (se suma a la profundidad del torso)."""
        if self.d["sexo"] != "M":
            return 0.0
        return 0.027 * self.w * math.exp(-((y - 0.735 * self.H) / (0.042 * self.H)) ** 2)

    def secciones_cabeza(self):
        """Cabeza de una sola superficie: cráneo redondo, pómulos, mandíbula y mentón."""
        rx, ry, rz = self.rc
        hc = self.hc
        hombre = self.d["sexo"] == "H"
        s = []
        for phi in (4, 18, 34, 50, 64, 77, 88):
            f = math.radians(phi)
            s.append((hc + ry * math.cos(f), rx * math.sin(f), rz * math.sin(f), 0.0, -0.006 * math.sin(f)))
        cara = [(0.22, 0.99, 0.99, 0.000), (0.42, 0.95, 0.965, 0.006), (0.60, 0.86 if hombre else 0.81, 0.91, 0.012),
                (0.76, 0.72 if hombre else 0.64, 0.82, 0.018), (0.88, 0.52 if hombre else 0.44, 0.66, 0.026),
                (0.96, 0.28 if hombre else 0.22, 0.42, 0.035), (1.0, 0.07, 0.10, 0.040)]
        for (f, kx, kz, cz) in cara:
            s.append((hc - ry * f, rx * kx, rz * kz, 0.0, cz))
        return s

    def superficie_cabeza(self, x, y, extra=0.0):
        """z del frente de la cabeza en (x, y absolutos)."""
        s = self.cabeza_secs
        for i in range(len(s) - 1):
            if s[i + 1][0] <= y <= s[i][0]:
                t = (y - s[i][0]) / (s[i + 1][0] - s[i][0])
                rx = s[i][1] + (s[i + 1][1] - s[i][1]) * t
                rz = s[i][2] + (s[i + 1][2] - s[i][2]) * t
                cz = s[i][4] + (s[i + 1][4] - s[i][4]) * t
                return cz + rz * math.sqrt(max(0.0, 1 - (x / rx) ** 2)) + extra
        return extra

    # =================================================================
    def construir(self):
        d = self.d
        self._piernas()
        self._torso()
        self._brazos()
        self._cabeza()
        self._peinado()
        if d.get("lentes"):
            self._lentes()
        if d.get("mochila"):
            self._mochila()
        # el cuerpo y la falda se expresan respecto al centro de la cadera
        for pr in self.partes["cuerpo"] + self.partes["falda"]:
            pr.mover(None, (0.0, -self.cadera_y, 0.0))

    # -------------------------- piernas --------------------------
    def _piernas(self):
        d, w, k = self.d, self.w, self.k
        inferior = d.get("inferior", "pantalon")
        piel = PIEL[d["piel"]]
        c_inf = C[d.get("color_inf", "jean")]
        c_muslo = c_inf if inferior == "pantalon" else (C[d["medias"]] if d.get("medias") else piel)
        c_pierna = c_muslo
        Lt = self.cadera_y - self.rodilla_y
        r0 = (0.086 if d["sexo"] == "H" else 0.090) * w
        muslo = [(0.07, r0 * 0.9, r0 * 0.95), (0.0, r0, r0 * 1.02), (-0.30 * Lt, r0 * 0.93, r0 * 0.96),
                 (-0.70 * Lt, r0 * 0.74, r0 * 0.76), (-Lt, 0.054 * w, 0.056 * w), (-Lt - 0.035, 0.050 * w, 0.052 * w)]
        L2 = self.rodilla_y
        pierna = [(0.035, 0.052 * w, 0.054 * w), (0.0, 0.054 * w, 0.056 * w), (-0.14 * L2, 0.058 * w, 0.062 * w, 0, -0.006),
                  (-0.45 * L2, 0.047 * w, 0.050 * w, 0, -0.004), (-0.78 * L2, 0.034 * w, 0.036 * w), (-L2 + 0.075, 0.032 * w, 0.034 * w)]
        if inferior == "pantalon":           # bota del pantalón algo más ancha
            pierna[-1] = (-L2 + 0.075, 0.044 * w, 0.046 * w)
            pierna.append((-L2 + 0.06, 0.044 * w, 0.046 * w))
        zap = C[d.get("zapatos", "negro")]
        suela = C["blanco"] if d.get("zapatillas") else tono(zap, 0.55)
        for lado in ("i", "d"):
            self.agregar("muslo_" + lado, loft(muslo, c_muslo, seg=14))
            self.agregar("pierna_" + lado, loft(pierna, c_pierna, seg=14))
            if inferior != "pantalon":       # tobillo visible
                self.agregar("pierna_" + lado, loft([(-L2 + 0.09, 0.032 * w, 0.034 * w), (-L2 + 0.045, 0.030 * w, 0.032 * w)],
                                                    c_pierna, seg=12))
            # zapato (parte "pie": origen en el tobillo, para mantenerlo plano al agacharse)
            alto = 0.040 * k
            a_tob = (0.0, L2 - self.tobillo_y, 0.0)
            pie = [elipsoide((0.0, -L2 + 0.030 * k + 0.012, 0.035 * k), (0.047 * k, alto, 0.118 * k), zap, seg=16, anillos=8,
                             v0=0.0, v1=math.pi * 0.62),
                   caja((0.0, -L2 + 0.011, 0.035 * k), (0.048 * k, 0.011, 0.122 * k), suela)]
            if d.get("zapatillas"):          # franja lateral
                pie.append(elipsoide((0.0, -L2 + 0.032 * k, 0.02 * k), (0.049 * k, 0.012, 0.08 * k), C["blanco"], seg=12, anillos=4))
            for pr in pie:
                self.agregar("pie_" + lado, pr.mover(None, a_tob))

    # -------------------------- torso y ropa --------------------------
    def _torso(self):
        d, H, w = self.d, self.H, self.w
        sx = d["sexo"]
        inferior = d.get("inferior", "pantalon")
        c_sup = C[d["torso"]]
        c_inf = C[d.get("color_inf", "jean")]
        abrigo = d.get("abrigo")
        c_abr = C[d.get("color_abrigo", "blanco")] if abrigo else None
        t = self.torso
        y_cintura = t[3][0]
        suelta = d.get("suelta", False)       # camisa/polo por fuera del pantalón

        # pelvis (pantalón o falda/vestido)
        pelvis = [s for s in t if s[0] <= y_cintura + 1e-6]
        c_pelvis = c_inf if inferior != "vestido" else c_sup
        self.agregar("cuerpo", loft(pelvis + [(y_cintura + 0.03, t[3][1] * 0.98, t[3][2] * 0.98)], c_pelvis, seg=18))

        # parte superior (camisa, polo, blusa, chompa...)
        if suelta and inferior != "pantalon":
            y0 = y_cintura + 0.004             # la blusa/chompa cae sobre la pretina de la falda
        else:
            y0 = (t[2][0] if suelta else y_cintura - 0.01)
        ys = sorted(set([y0] + [s[0] for s in t if s[0] > y0] +
                        ([f * H for f in (0.70, 0.72, 0.75, 0.77)] if sx == "M" else [])))
        sup = []
        for y in ys:
            rx, rz = self.torso_rx(y)
            b = self.busto(y)                  # el busto se integra a la misma superficie
            sup.append((y, rx + 0.004, rz + 0.004 + b, 0.0, b * 0.6))
        sup[-1] = (sup[-1][0], sup[-1][1] - 0.004, sup[-1][2] - 0.004)
        self.agregar("cuerpo", loft(sup, c_sup, seg=22))
        if not suelta and inferior == "pantalon" and d.get("cinturon", True):
            rx, rz = self.torso_rx(y_cintura)
            self.agregar("cuerpo", loft([(y_cintura - 0.012, rx + 0.008, rz + 0.008), (y_cintura + 0.012, rx + 0.008, rz + 0.008)],
                                        C["cafe"] if d.get("cinturon") == "cafe" else C["negro"], seg=20))
            self.agregar("cuerpo", caja((0.0, y_cintura, rz + 0.009), (0.018, 0.012, 0.003), C["plata"]))
        if suelta:                             # dobladillo
            yh = y0
            rx, rz = self.torso_rx(yh)
            e = 0.009 if inferior == "pantalon" else 0.016
            self.agregar("cuerpo", loft([(yh - 0.004, rx + e, rz + e), (yh + 0.02, rx + e, rz + e)],
                                        tono(c_sup, 0.88), seg=20))

        # falda / vestido
        if inferior in ("falda", "vestido", "falda_larga"):
            largo = {"falda": 0.335, "vestido": 0.33, "falda_larga": 0.20}[inferior]
            rx, rz = self.torso_rx(y_cintura)
            yl = largo * H
            vuelo = 1.0 if inferior != "falda_larga" else 1.12
            falda = [(y_cintura + 0.01, rx + 0.006, rz + 0.006), (t[2][0], t[2][1] + 0.012, t[2][2] + 0.012),
                     (0.47 * H, (t[2][1] + 0.035) * vuelo, (t[2][2] + 0.035) * vuelo),
                     (yl, (t[2][1] + 0.072) * vuelo, (t[2][2] + 0.065) * vuelo)]
            self.agregar("falda", loft(falda, c_inf if inferior != "vestido" else c_sup, seg=24, tapas=(False, False)))
            self.agregar("falda", loft([(yl, falda[-1][1] + 0.002, falda[-1][2] + 0.002), (yl + 0.018, falda[-1][1], falda[-1][2])],
                                       tono(c_inf if inferior != "vestido" else c_sup, 0.8), seg=24, tapas=(False, False)))
            self._falda_agachada(c_inf if inferior != "vestido" else c_sup, yl)

        # cuello de camisa / polo
        if d.get("cuello_camisa"):
            yb = t[-2][0]
            for s in (-1, 1):
                R = mat_mul(rot_y(s * 28), rot_x(-35))
                self.agregar("cuerpo", caja((s * 0.045 * w, yb + 0.006, 0.055 * w), (0.035 * w, 0.022, 0.004), c_sup, R=R))
            self.agregar("cuerpo", loft([(yb - 0.01, 0.068 * w, 0.06 * w), (yb + 0.03, 0.058 * w, 0.052 * w)], c_sup, seg=16,
                                        tapas=(False, False)))
        if d.get("corbata"):                   # corbata apoyada sobre la camisa (nudo + pala en punta)
            yb = t[-2][0]
            ct = C[d["corbata"]]
            yk = yb - 0.022
            self.agregar("cuerpo", elipsoide((0.0, yk, self.frente(yk, 0.0) + 0.004), (0.015, 0.014, 0.009), tono(ct, 0.85),
                                             seg=10, anillos=6))
            self.tira([(yk - 0.006, 0.0, 0.009), (0.80 * H, 0.0, 0.014), (0.72 * H, 0.0, 0.022), (0.655 * H, 0.0, 0.027),
                       (0.635 * H, 0.0, 0.0)], ct, off=0.004)
            self.tira([(0.79 * H, 0.0, 0.002), (0.66 * H, 0.0, 0.002)], tono(ct, 0.7), off=0.0045)   # costura central
        if d.get("chompa"):                    # cuello alto tejido
            yb = t[-2][0]
            self.agregar("cuerpo", loft([(yb - 0.01, 0.07 * w, 0.064 * w), (yb + 0.028, 0.062 * w, 0.056 * w)], tono(c_sup, 0.9),
                                        seg=16, tapas=(False, False)))
        if d.get("capucha"):                   # polera con capucha (caída en la espalda)
            yb = t[-1][0]
            self.agregar("cuerpo", elipsoide((0.0, yb - 0.01, -0.07 * w), (0.12 * w, 0.075, 0.075 * w), tono(c_sup, 0.92),
                                             seg=14, anillos=8))
            for s in (-1, 1):                  # cordones
                self.tira([(0.80 * H, s * 0.035, 0.004), (0.73 * H, s * 0.033, 0.004)], C["blanco"], off=0.004)
            self.tira([(0.635 * H, 0.0, 0.075 * w), (0.585 * H, 0.0, 0.09 * w)], tono(c_sup, 0.88), off=0.005)   # bolsillo
        if d.get("estampado"):                 # logo en el polo
            self.tira([(0.75 * H, 0.0, 0.05 * w), (0.72 * H, 0.0, 0.05 * w)], C[d["estampado"]], off=0.003)

        # prendas exteriores
        if abrigo:
            self._abrigo(abrigo, c_abr, c_sup)

    def _abrigo(self, tipo, col, c_sup):
        H, w, sx = self.H, self.w, self.d["sexo"]
        t = self.torso
        extra = 0.014
        y_ini = {"chaleco": 0.56, "blazer": 0.545, "cardigan": 0.55, "bata": 0.60}[tipo] * H
        y_fin = t[-2][0]
        ys = sorted(set([y_ini] + [s[0] for s in t if y_ini < s[0] <= y_fin] +
                        ([f * H for f in (0.70, 0.72, 0.75, 0.77)] if sx == "M" else [])))
        concha = []
        for i, y in enumerate(ys):
            rx, rz = self.torso_rx(y)
            bust = self.busto(y)
            vuelo = 0.02 if i == 0 else 0.0    # el borde inferior se abre un poco (no se cruza con la falda)
            concha.append((y, rx + extra + vuelo, rz + extra + bust + vuelo, 0.0, bust * 0.6))
        top = concha[-1]
        concha.append((top[0] + 0.012, top[1] * 0.8, top[2] * 0.8))
        self.agregar("cuerpo", loft(concha, col, seg=22, tapas=(False, True)))
        if tipo in ("blazer", "cardigan", "bata"):
            # abertura delantera en "V" con la camisa/blusa visible, pintada sobre la prenda
            y_top = t[-2][0] - 0.012
            ancho = 0.05 if tipo != "cardigan" else 0.042
            self.tira([(y_top, 0.0, ancho * w), (0.79 * H, 0.0, ancho * 0.8 * w), (0.75 * H, 0.0, ancho * 0.55 * w),
                       (0.71 * H, 0.0, ancho * 0.22 * w), (0.69 * H, 0.0, 0.0)], c_sup, off=0.0015, capa=extra)
            if tipo != "cardigan":             # solapas a lo largo de la V
                for s in (-1, 1):
                    self.tira([(y_top, s * (ancho + 0.010) * w, 0.011), (0.79 * H, s * (ancho * 0.8 + 0.010) * w, 0.011),
                               (0.75 * H, s * (ancho * 0.55 + 0.009) * w, 0.010), (0.71 * H, s * (ancho * 0.22 + 0.007) * w, 0.008),
                               (0.69 * H, s * 0.004, 0.003)], tono(col, 0.8), off=0.003, capa=extra)
            for y in ((0.665, 0.625) if tipo != "cardigan" else (0.68, 0.645, 0.61)):   # botones
                self.agregar("cuerpo", elipsoide((0.0, y * H, self.frente(y * H, 0.0, extra) + 0.002), (0.008, 0.008, 0.004),
                                                 tono(col, 0.6), seg=8, anillos=4))
        if tipo == "bata":                     # faldón de la bata de laboratorio (abierto adelante)
            rx, rz = self.torso_rx(0.60 * H)
            faldon = [(0.605 * H, rx + extra + 0.004, rz + extra + 0.004), (0.53 * H, t[1][1] + 0.03, t[1][2] + 0.03),
                      (0.44 * H, t[1][1] + 0.05, t[1][2] + 0.045), (0.34 * H, t[1][1] + 0.065, t[1][2] + 0.055)]
            self.agregar("falda", loft(faldon, col, seg=22, tapas=(False, False)))
            self.agregar("falda", caja((0.0, 0.47 * H, faldon[2][2] + 0.002), (0.004, 0.13 * H, 0.003), tono(col, 0.75)))
            self._falda_agachada(col, 0.34 * H)
            for s in (-1, 1):                  # bolsillos
                self.agregar("falda", caja((s * 0.11 * w, 0.50 * H, faldon[1][2] - 0.005), (0.045 * w, 0.04, 0.004),
                                            tono(col, 0.92), R=rot_y(s * 25)))
        if tipo == "chaleco":                  # franjas reflectivas
            for y in (0.645, 0.715):
                rx, rz = self.torso_rx(y * H)
                b0, b1 = self.busto(y * H - 0.014), self.busto(y * H + 0.014)
                rx0, rz0 = self.torso_rx(y * H - 0.014)
                rx1, rz1 = self.torso_rx(y * H + 0.014)
                self.agregar("cuerpo", loft([(y * H - 0.014, rx0 + extra + 0.004, rz0 + extra + b0 + 0.004, 0, b0 * 0.6),
                                             (y * H + 0.014, rx1 + extra + 0.004, rz1 + extra + b1 + 0.004, 0, b1 * 0.6)],
                                            C["plata"], seg=22, tapas=(False, False)))
            for s in (-1, 1):                  # tirantes reflectivos
                self.tira([(0.80 * H, s * 0.075 * w, 0.014), (0.73 * H, s * 0.075 * w, 0.014)], C["plata"],
                          off=0.004, capa=extra)
            # cruz verde del brigadista
            xc = -0.035 * w
            self.tira([(0.70 * H, xc, 0.006), (0.675 * H, xc, 0.006)], C["verde"], off=0.005, capa=extra)
            self.tira([(0.6915 * H, xc, 0.018), (0.6835 * H, xc, 0.018)], C["verde"], off=0.0055, capa=extra)

    def _falda_agachada(self, color, y_ruedo):
        """Falda ya acomodada para la pose de protección: cubre el regazo (los muslos casi
        horizontales hacia adelante) y cae por detrás. Origen: centro de la cadera en esa pose."""
        t, w = self.torso, self.w
        Lt = self.cadera_y - self.rodilla_y
        Ls = self.rodilla_y - self.tobillo_y
        a1, a2 = math.radians(POSE_MUSLO), math.radians(POSE_MUSLO - POSE_RODILLA)
        inc = math.radians(POSE_INCLINACION)
        yC = Lt * math.cos(a1) + Ls * math.cos(a2) + self.tobillo_y      # altura de la cadera agachado
        yk, zk = -Lt * math.cos(a1), Lt * math.sin(a1)                    # rodilla
        r0 = 0.09 * w
        yw = t[3][0] - self.cadera_y
        rxw, rzw = self.torso_rx(t[3][0])
        rxh, rzh = t[2][1], t[2][2]
        ancho = max(rxh + 0.04, self.cadera_x + r0 + 0.03)
        tela = self.cadera_y - y_ruedo                                     # largo de la falda bajo la cadera
        alcance = min(1.0, tela / (0.95 * Lt))                              # fracción del muslo que cubre

        def sec(y, rx, zb, zf):
            return (y, rx, (zf - zb) / 2, 0.0, (zf + zb) / 2)

        piso = -yC + 0.03
        # 1) cadera y glúteos: de la cintura (inclinada con el tronco) hacia abajo; atrás cae por gravedad
        cadera = [(yw * math.cos(inc) + 0.004, rxw + 0.014, rzw + 0.014, 0.0, yw * math.sin(inc)),
                  sec(0.10, rxh + 0.03, -(rzh + 0.03), 0.15),
                  sec(-0.015, rxh + 0.035, -(rzh + 0.04), 0.10)]
        pr = loft(cadera, color, seg=26, tapas=(False, False))
        pr.p = [(x, max(piso, y - min(0.05, 0.3 * max(0.0, -z))) if y < 0.07 else y, z) for (x, y, z) in pr.p]
        _normales_suaves(pr)
        self.agregar("falda_agachada", pr)
        # 2) regazo: tubo que sigue la dirección de los muslos y los cubre desde arriba
        largo = Lt * alcance + (0.03 if alcance >= 1.0 else 0.0)
        regazo = [(0.08, ancho * 0.92, r0 + 0.018, 0.0, 0.012), (-0.10, ancho, r0 + 0.024, 0.0, 0.014),
                  (-largo, ancho, r0 + 0.022, 0.0, 0.012)]
        self.agregar("falda_agachada", loft(regazo, color, seg=24, tapas=(False, False), R=rot_x(-POSE_MUSLO)))
        if alcance < 1.0:
            # ruedo sobre los muslos
            self.agregar("falda_agachada", loft([(-largo + 0.016, ancho + 0.002, r0 + 0.026, 0.0, 0.013),
                                                 (-largo, ancho + 0.002, r0 + 0.026, 0.0, 0.013)],
                                                tono(color, 0.8), seg=24, tapas=(False, False), R=rot_x(-POSE_MUSLO)))
        else:
            # 3) falda larga: sobrepasa las rodillas y cae como una carpa hasta cerca del piso
            resto = tela - 0.95 * Lt
            y_ruedo_ag = max(yk - 0.02 - 0.9 * resto, piso + 0.02)
            carpa = [sec(yk + 0.03, ancho + 0.01, -(rzh + 0.06), zk + 0.07),
                     sec(y_ruedo_ag, ancho + 0.035, -(rzh + 0.09), zk + 0.10)]
            self.agregar("falda_agachada", loft(carpa, color, seg=26, tapas=(False, False)))
            self.agregar("falda_agachada", loft([sec(y_ruedo_ag + 0.018, ancho + 0.037, -(rzh + 0.092), zk + 0.102),
                                                 sec(y_ruedo_ag, ancho + 0.037, -(rzh + 0.092), zk + 0.102)],
                                                tono(color, 0.8), seg=26, tapas=(False, False)))

    # -------------------------- brazos --------------------------
    def _brazos(self):
        d, w, H = self.d, self.w, self.H
        piel = PIEL[d["piel"]]
        abrigo = d.get("abrigo")
        largas = d.get("mangas", "cortas") == "largas" or abrigo in ("blazer", "cardigan", "bata")
        c_manga = C[d["color_abrigo"]] if abrigo in ("blazer", "cardigan", "bata") else C[d["torso"]]
        r = self.r_brazo
        Lu, Lf = self.brazo_l, self.antebrazo_l
        for lado in ("i", "d"):
            # brazo superior (origen: hombro)
            self.agregar("brazo_" + lado, elipsoide((-0.006 if lado == "i" else 0.006, -0.016, 0.0), (r * 1.1, r * 1.18, r * 1.1),
                                                    c_manga, seg=14, anillos=8))
            if largas:
                self.agregar("brazo_" + lado, loft([(0.0, r * 1.12, r * 1.12), (-0.5 * Lu, r * 1.02, r * 1.05), (-Lu, r * 0.9, r * 0.92),
                                                    (-Lu - 0.03, r * 0.88, r * 0.9)], c_manga, seg=14))
            else:
                ym = -0.42 * Lu
                self.agregar("brazo_" + lado, loft([(0.0, r * 1.16, r * 1.16), (ym, r * 1.12, r * 1.12)], c_manga, seg=14,
                                                   tapas=(False, False)))
                self.agregar("brazo_" + lado, loft([(ym - 0.005, r * 1.17, r * 1.17), (ym + 0.012, r * 1.17, r * 1.17)],
                                                   tono(c_manga, 0.85), seg=14, tapas=(False, False)))
                self.agregar("brazo_" + lado, loft([(ym + 0.02, r * 0.98, r * 1.0), (-0.6 * Lu, r * 0.95, r * 0.98),
                                                    (-Lu, r * 0.78, r * 0.8), (-Lu - 0.03, r * 0.76, r * 0.78)], piel, seg=14))
            # antebrazo y mano (origen: codo)
            ca = c_manga if largas else piel
            self.agregar("antebrazo_" + lado, elipsoide((0.0, 0.0, 0.0), (r * 0.86, r * 0.9, r * 0.88), ca, seg=12, anillos=6))
            if largas:
                self.agregar("antebrazo_" + lado, loft([(0.0, r * 0.86, r * 0.88), (-0.35 * Lf, r * 0.85, r * 0.86),
                                                        (-Lf + 0.02, r * 0.72, r * 0.74)], c_manga, seg=14))
                self.agregar("antebrazo_" + lado, loft([(-Lf + 0.03, r * 0.76, r * 0.78), (-Lf - 0.004, r * 0.76, r * 0.78)],
                                                       tono(c_manga, 0.85), seg=14))
                self.agregar("antebrazo_" + lado, loft([(-Lf + 0.01, r * 0.6, r * 0.62), (-Lf - 0.02, r * 0.56, r * 0.6)], piel, seg=12))
            else:
                self.agregar("antebrazo_" + lado, loft([(0.0, r * 0.8, r * 0.82), (-0.3 * Lf, r * 0.84, r * 0.86),
                                                        (-Lf, r * 0.6, r * 0.62), (-Lf - 0.02, r * 0.56, r * 0.6)], piel, seg=14))
            # mano: palma, dedos y pulgar (la palma mira hacia el muslo)
            kh = H / 1.72
            yp = -Lf - 0.045 * kh
            self.agregar("antebrazo_" + lado, elipsoide((0.0, yp, 0.0), (0.020 * kh, 0.048 * kh, 0.040 * kh), piel, seg=12, anillos=8))
            self.agregar("antebrazo_" + lado, elipsoide((0.0, yp - 0.055 * kh, 0.004), (0.016 * kh, 0.042 * kh, 0.034 * kh),
                                                        tono(piel, 0.97), seg=12, anillos=8))
            self.agregar("antebrazo_" + lado, elipsoide((0.0, yp + 0.005, 0.038 * kh), (0.013 * kh, 0.032 * kh, 0.013 * kh), piel,
                                                        seg=10, anillos=6, R=rot_x(25)))
            if d.get("reloj") and lado == "i":
                self.agregar("antebrazo_" + lado, loft([(-Lf + 0.012, r * 0.66, r * 0.68), (-Lf - 0.008, r * 0.66, r * 0.68)],
                                                       C["negro"], seg=12, tapas=(False, False)))

    # -------------------------- cabeza y rostro --------------------------
    def _cabeza(self):
        d, H = self.d, self.H
        sx = d["sexo"]
        piel = PIEL[d["piel"]]
        rx, ry, rz = self.rc
        hc = self.hc
        # cuello
        rn = (0.050 if sx == "H" else 0.043) * self.w ** 0.5
        self.agregar("cuerpo", loft([(self.torso[-2][0] - 0.01, rn * 1.1, rn * 1.05), (hc - ry * 0.55, rn, rn * 0.95, 0, -0.01)],
                                    piel, seg=14, tapas=(False, False)))
        # cabeza: una sola superficie (sin costuras entre cráneo y mandíbula)
        self.cabeza_secs = self.secciones_cabeza()
        self.agregar("cuerpo", loft(self.cabeza_secs, piel, seg=24))
        # orejas
        for s in (-1, 1):
            self.agregar("cuerpo", elipsoide((s * rx * 0.97, hc - 0.006, -0.008), (0.012, 0.030 * ry / 0.112, 0.020), tono(piel, 0.93),
                                             seg=10, anillos=6))
        # ojos
        ye = hc + 0.008 * ry / 0.112
        for s in (-1, 1):
            xe = s * 0.031 * rx / 0.078
            ze = self.superficie_cabeza(xe, ye) - 0.005
            self.agregar("cuerpo", elipsoide((xe, ye, ze), (0.0155, 0.0095, 0.008), C["blanco"], seg=10, anillos=6))
            self.agregar("cuerpo", elipsoide((xe, ye, ze + 0.0065), (0.0072, 0.0082, 0.0035), d.get("iris", IRIS), seg=10, anillos=6))
            self.agregar("cuerpo", elipsoide((xe + 0.002, ye + 0.002, ze + 0.0098), (0.0022, 0.0022, 0.001), C["blanco"], seg=6, anillos=4))
            # párpado superior (en mujeres, con pestañas)
            self.agregar("cuerpo", elipsoide((xe, ye + 0.0078, ze + 0.002), (0.0165, 0.0028, 0.0068),
                                             tono(piel, 0.82) if sx == "H" else C["negro"], seg=10, anillos=4))
            # cejas (el extremo exterior un poco más alto)
            cb = PELO[d.get("pelo_color", "negro")]
            yb = ye + 0.022
            self.agregar("cuerpo", elipsoide((xe + s * 0.002, yb, self.superficie_cabeza(xe, yb) + 0.001),
                                             (0.017, 0.0036 if sx == "H" else 0.0026, 0.005),
                                             tono(cb, 0.9), seg=10, anillos=4, R=rot_z(s * 7)))
        # nariz
        yn = hc - 0.022 * ry / 0.112
        zn = self.superficie_cabeza(0.0, yn)
        self.agregar("cuerpo", elipsoide((0.0, yn + 0.004, zn), (0.0085, 0.020, 0.011), tono(piel, 0.98), seg=10, anillos=8,
                                         R=rot_x(-14)))
        self.agregar("cuerpo", elipsoide((0.0, yn - 0.010, zn + 0.004), (0.0098, 0.0075, 0.0082), tono(piel, 0.98), seg=10, anillos=6))
        for s in (-1, 1):
            self.agregar("cuerpo", elipsoide((s * 0.0095, yn - 0.012, zn + 0.0005), (0.0058, 0.005, 0.0062), tono(piel, 0.95), seg=8, anillos=5))
        # barba (antes que la boca para apoyarla encima)
        cb = PELO[d.get("pelo_color", "negro")]
        if d.get("barba"):
            barba = [(y, rxs + 0.006, rzs + 0.007, cx, cz) for (y, rxs, rzs, cx, cz) in self.cabeza_secs if y <= hc - ry * 0.30]
            self.agregar("cuerpo", loft(barba, tono(cb, 0.95), seg=24, tapas=(False, True)))
        # boca
        ym = hc - 0.056 * ry / 0.112
        zm = self.superficie_cabeza(0.0, ym, 0.007 if d.get("barba") else 0.0)
        if sx == "M":
            self.agregar("cuerpo", elipsoide((0.0, ym + 0.003, zm), (0.019, 0.0038, 0.006), LABIOS_M, seg=10, anillos=5))
            self.agregar("cuerpo", elipsoide((0.0, ym - 0.004, zm - 0.0005), (0.017, 0.0045, 0.006), tono(LABIOS_M, 1.08), seg=10, anillos=5))
        else:                                  # labios masculinos: un solo trazo, del tono de la piel
            self.agregar("cuerpo", elipsoide((0.0, ym, zm - 0.001), (0.019, 0.0045, 0.0055), tono(piel, 0.72), seg=10, anillos=5))
        if d.get("bigote") or d.get("barba"):
            self.agregar("cuerpo", elipsoide((0.0, ym + 0.013, zm + 0.002), (0.026, 0.007, 0.008), tono(cb, 0.95), seg=10, anillos=5))
        if sx == "M" and d.get("aretes", True):
            for s in (-1, 1):
                self.agregar("cuerpo", elipsoide((s * rx * 0.98, hc - 0.034, -0.004), (0.004, 0.004, 0.004),
                                                 (0.85, 0.72, 0.30), seg=6, anillos=4))

    def _peinado(self):
        d = self.d
        tipo = d.get("peinado", "corto")
        col = PELO[d.get("pelo_color", "negro")]
        rx, ry, rz = self.rc
        hc = self.hc
        cab = lambda v1, inc, e=0.010, ex=None: elipsoide((0.0, hc + 0.004, -0.006), (rx + (ex if ex is not None else e), ry + e, rz + e),
                                                          col, seg=20, anillos=10, v0=0.0, v1=math.radians(v1), R=rot_x(-inc))
        if tipo == "corto" and d.get("gorra"):
            # bajo la gorra solo asoma el pelo de los lados y la nuca
            self.agregar("cuerpo", elipsoide((0.0, hc + 0.004, -0.006), (rx + 0.008, ry + 0.008, rz + 0.008), col, seg=20, anillos=5,
                                             v0=math.radians(70), v1=math.radians(100), u0=math.radians(90 + 55),
                                             u1=math.radians(90 + 360 - 55), R=rot_x(-14)))
        elif tipo == "corto":
            self.agregar("cuerpo", cab(86, 24))
            # copete con raya lateral
            self.agregar("cuerpo", elipsoide((0.012, hc + ry * 0.74, rz * 0.40), (0.062, 0.022, 0.05), tono(col, 1.06), seg=14, anillos=6,
                                             R=rot_z(-10)))
        elif tipo == "rizado":
            self.agregar("cuerpo", cab(88, 22, e=0.016))
            k = 0
            for v in (20, 45, 70):
                n = {20: 5, 45: 9, 70: 11}[v]
                for j in range(n):
                    u = 2 * math.pi * j / n + v * 0.05
                    dv = math.radians(v)
                    p = (math.sin(dv) * math.cos(u) * (rx + 0.018), math.cos(dv) * (ry + 0.018) + hc, math.sin(dv) * math.sin(u) * (rz + 0.018) - 0.01)
                    if p[2] > rz * 0.55 and p[1] < hc + ry * 0.55:
                        continue
                    rr = 0.024 + 0.006 * ((k * 7) % 3) / 2
                    self.agregar("cuerpo", elipsoide(p, (rr, rr, rr), tono(col, 0.9 + 0.12 * ((k * 5) % 3) / 2), seg=10, anillos=6))
                    k += 1
        elif tipo == "calvo":
            band = elipsoide((0.0, hc + 0.002, -0.004), (rx + 0.008, ry + 0.008, rz + 0.008), col, seg=20, anillos=6,
                             v0=math.radians(62), v1=math.radians(102), u0=math.radians(90 + 62), u1=math.radians(90 + 360 - 62),
                             R=rot_x(-10))
            self.agregar("cuerpo", band)
        elif tipo in ("largo", "cola", "moño", "bob"):
            # casquete con más volumen: baja por los lados (sobre las orejas) y la nuca
            self.agregar("cuerpo", cab(97, 30, e=0.014))
            # volumen sobre las sienes, peinado hacia atrás
            for s in (-1, 1):
                self.agregar("cuerpo", elipsoide((s * (rx * 0.62), hc + ry * 0.42, rz * 0.18), (rx * 0.5, ry * 0.42, rz * 0.62),
                                                 tono(col, 1.03), seg=14, anillos=8, R=rot_z(s * 30)))
            if d.get("flequillo"):             # flequillo de lado
                self.agregar("cuerpo", elipsoide((rx * 0.12, hc + ry * 0.58, rz * 0.66), (rx * 0.78, ry * 0.2, rz * 0.32),
                                                 tono(col, 1.05), seg=16, anillos=8, R=mat_mul(rot_z(-14), rot_x(-30))))
            if tipo == "largo":
                # melena sobre la espalda y mechones a los lados de la cara
                self.agregar("cuerpo", elipsoide((0.0, hc - 0.07, -0.05), (rx + 0.022, ry + 0.09, rz * 0.65), col, seg=18, anillos=10))
                self.agregar("cuerpo", loft([(hc - 0.03, rx + 0.02, 0.05, 0, -0.07), (hc - 0.18, rx + 0.035, 0.045, 0, -0.085),
                                             (hc - 0.30, rx + 0.02, 0.03, 0, -0.095), (hc - 0.32, 0.03, 0.012, 0, -0.095)],
                                            col, seg=16))
                for s in (-1, 1):
                    self.agregar("cuerpo", elipsoide((s * (rx + 0.004), hc - 0.06, 0.012), (0.018, 0.10, 0.045), col, seg=10, anillos=8))
            elif tipo == "bob":                # melena corta hasta la mandíbula
                self.agregar("cuerpo", elipsoide((0.0, hc - 0.02, -0.03), (rx + 0.024, ry * 0.92, rz * 0.82), col, seg=20, anillos=10))
                for s in (-1, 1):
                    self.agregar("cuerpo", elipsoide((s * (rx + 0.006), hc - 0.035, 0.018), (0.022, 0.07, 0.06), col, seg=12, anillos=8))
            elif tipo == "cola":
                self.agregar("cuerpo", elipsoide((0.0, hc + 0.02, -rz - 0.008), (0.022, 0.022, 0.02), tono(col, 0.8), seg=10, anillos=6))
                self.agregar("cuerpo", loft([(hc + 0.025, 0.028, 0.026, 0, -rz - 0.025), (hc - 0.03, 0.036, 0.032, 0, -rz - 0.045),
                                             (hc - 0.12, 0.03, 0.026, 0, -rz - 0.05), (hc - 0.20, 0.012, 0.01, 0, -rz - 0.04)],
                                            col, seg=12))
            elif tipo == "moño":
                self.agregar("cuerpo", elipsoide((0.0, hc + 0.04, -rz - 0.012), (0.048, 0.045, 0.042), tono(col, 0.95), seg=14, anillos=8))
                self.agregar("cuerpo", loft([(hc + 0.05, 0.05, 0.012, 0, -rz - 0.04), (hc + 0.03, 0.05, 0.012, 0, -rz - 0.04)],
                                            tono(col, 0.75), seg=12))
        if d.get("gorra"):
            cg = C[d["gorra"]]
            self.agregar("cuerpo", elipsoide((0.0, hc + 0.012, -0.004), (rx + 0.016, ry * 0.92 + 0.004, rz + 0.016), cg, seg=20, anillos=8,
                                             v0=0.0, v1=math.radians(90), R=rot_x(-8)))
            self.agregar("cuerpo", elipsoide((0.0, hc + 0.028, rz + 0.038), (rx * 0.92, 0.006, 0.072), tono(cg, 0.85), seg=16, anillos=4,
                                             R=rot_x(8)))
            self.agregar("cuerpo", elipsoide((0.0, hc + ry * 0.92 + 0.014, 0.0), (0.009, 0.006, 0.009), tono(cg, 0.8), seg=8, anillos=4))
            if d.get("insignia"):
                self.agregar("cuerpo", caja((0.0, hc + 0.06, rz + 0.012), (0.018, 0.014, 0.003), C[d["insignia"]], R=rot_x(-20)))

    def _lentes(self):
        rx, ry, rz = self.rc
        hc = self.hc
        col = C[self.d.get("color_lentes", "negro")]
        ye = hc + 0.008 * ry / 0.112
        z = self.superficie_cabeza(0.031 * rx / 0.078, ye) + 0.012
        g = 0.0022
        for s in (-1, 1):
            xe = s * 0.032 * rx / 0.078
            self.agregar("cuerpo", caja((xe, ye + 0.014, z), (0.020, g, g), col))
            self.agregar("cuerpo", caja((xe, ye - 0.013, z), (0.020, g, g), col))
            self.agregar("cuerpo", caja((xe - 0.020, ye, z), (g, 0.0155, g), col))
            self.agregar("cuerpo", caja((xe + 0.020, ye, z), (g, 0.0155, g), col))
            # varilla: del borde exterior del marco hasta la oreja, pegada a la sien
            p0 = (xe + s * 0.020, ye + 0.012, z)
            p1 = (s * (rx + 0.002), ye + 0.010, 0.02)
            p2 = (s * (rx + 0.002), ye + 0.004, -0.012)
            self.agregar("cuerpo", barra(p0, p1, g, col))
            self.agregar("cuerpo", barra(p1, p2, g, col))
        self.agregar("cuerpo", caja((0.0, ye + 0.006, z), (0.008, g, g), col))

    def _mochila(self):
        H, w = self.H, self.w
        col = C[self.d["mochila"]]
        _, rz = self.torso_rx(0.70 * H)
        zc = -rz - 0.07 * w
        self.agregar("cuerpo", loft([(0.56 * H, 0.11 * w, 0.045, 0, zc + 0.01), (0.60 * H, 0.13 * w, 0.065, 0, zc),
                                     (0.76 * H, 0.13 * w, 0.065, 0, zc), (0.80 * H, 0.10 * w, 0.045, 0, zc + 0.01)], col, seg=16))
        self.agregar("cuerpo", elipsoide((0.0, 0.625 * H, zc - 0.06), (0.09 * w, 0.06, 0.03), tono(col, 0.85), seg=14, anillos=8))
        for s in (-1, 1):                      # tirantes (siguen el pecho)
            self.tira([(0.818 * H, s * 0.09 * w, 0.016), (0.77 * H, s * 0.088 * w, 0.016), (0.66 * H, s * 0.085 * w, 0.016)],
                      tono(col, 0.7), off=0.006)
            self.agregar("cuerpo", caja((s * 0.095 * w, 0.812 * H, 0.0), (0.016, 0.006, rz + 0.02), tono(col, 0.7)))

    # =================================================================
    def triangulos(self):
        return sum(len(p.t) for ps in self.partes.values() for p in ps)

    def escribir(self, destino):
        nombre = self.d["nombre"]
        colores = {}
        for ps in self.partes.values():
            for p in ps:
                colores.setdefault(tuple(round(c, 3) for c in p.color), None)
        nom_mat = {c: "m%02x%02x%02x" % tuple(int(round(x * 255)) for x in c) for c in colores}
        with open(os.path.join(destino, nombre + ".mtl"), "w", encoding="utf-8") as m:
            for c, n in nom_mat.items():
                m.write(f"newmtl {n}\nKa 0 0 0\nKd {c[0]:.3f} {c[1]:.3f} {c[2]:.3f}\nKs 0.05 0.05 0.05\nNs 16\nd 1\n\n")
        with open(os.path.join(destino, nombre + ".obj"), "w", encoding="utf-8") as f:
            f.write(f"# Personaje '{nombre}' generado por generar_personajes.py (metros, mira hacia +z)\n")
            f.write(f"mtllib {nombre}.mtl\n")
            base = 1
            for parte, ps in self.partes.items():
                if not ps:
                    continue
                f.write(f"o {parte}\n")
                for p in ps:
                    for q in p.p:
                        f.write(f"v {q[0]:.4f} {q[1]:.4f} {q[2]:.4f}\n")
                    for n in p.n:
                        f.write(f"vn {n[0]:.3f} {n[1]:.3f} {n[2]:.3f}\n")
                    f.write(f"usemtl {nom_mat[tuple(round(c, 3) for c in p.color)]}\n")
                    for (a, b, c) in p.t:
                        f.write(f"f {a + base}//{a + base} {b + base}//{b + base} {c + base}//{c + base}\n")
                    base += len(p.p)

    def fila_medidas(self):
        d = self.d
        return (f"{d['nombre']} {d['sexo']} {self.H:.3f} {self.cadera_x:.4f} {self.cadera_y:.4f} {self.rodilla_y:.4f} "
                f"{self.tobillo_y:.4f} {self.hombro_x:.4f} {self.hombro_y:.4f} {self.brazo_l:.4f} {self.abduccion:.2f} "
                f"\"{d['descripcion']}\"")


# =====================================================================
#  Reparto: 6 hombres y 6 mujeres, todos distintos
# =====================================================================
PERSONAJES = [
    dict(nombre="lucia", sexo="M", altura=1.58, piel="trigueña", peinado="cola", pelo_color="negro", flequillo=True,
         torso="lila", mangas="cortas", suelta=True, inferior="pantalon", color_inf="jean", zapatos="blanco", zapatillas=True,
         mochila="rosa", descripcion="Lucía, estudiante (blusa lila, jean, mochila)"),
    dict(nombre="diego", sexo="H", altura=1.74, piel="morena", peinado="rizado", pelo_color="negro",
         torso="rojo", mangas="cortas", suelta=True, estampado="blanco", inferior="pantalon", color_inf="jean",
         zapatos="gris_osc", zapatillas=True, descripcion="Diego, estudiante (polo rojo, jean)"),
    dict(nombre="maria", sexo="M", altura=1.64, piel="clara", peinado="moño", pelo_color="castaño",
         torso="blanco", abrigo="blazer", color_abrigo="azul_marino", inferior="falda", color_inf="gris",
         zapatos="negro", lentes=True, color_lentes="granate", descripcion="María, docente (blazer azul, falda gris)"),
    dict(nombre="jorge", sexo="H", altura=1.69, complexion=1.12, piel="trigueña", peinado="calvo", pelo_color="canoso",
         barba=True, lentes=True, torso="oliva", mangas="largas", chompa=True, suelta=True, inferior="pantalon",
         color_inf="marron", zapatos="cafe", descripcion="Jorge, docente mayor (chompa, barba canosa)"),
    dict(nombre="rosa", sexo="M", altura=1.60, piel="morena_clara", peinado="largo", pelo_color="negro",
         torso="celeste", abrigo="bata", color_abrigo="blanco", inferior="pantalon", color_inf="azul_marino",
         zapatos="negro", descripcion="Rosa, laboratorista (bata blanca)"),
    dict(nombre="kevin", sexo="H", altura=1.79, complexion=0.92, piel="morena_clara", peinado="corto", pelo_color="negro",
         gorra="rojo", torso="verde", mangas="largas", capucha=True, suelta=True, inferior="pantalon", color_inf="negro",
         zapatos="blanco", zapatillas=True, mochila="negro", descripcion="Kevin, estudiante (polera verde, gorra)"),
    dict(nombre="ana", sexo="M", altura=1.67, piel="clara", peinado="bob", pelo_color="castaño_oscuro", lentes=True,
         torso="turquesa", abrigo="cardigan", color_abrigo="mostaza", inferior="vestido", zapatos="marron",
         descripcion="Ana, bibliotecaria (vestido turquesa, cárdigan)"),
    dict(nombre="carmen", sexo="M", altura=1.54, complexion=1.15, piel="morena", peinado="moño", pelo_color="canoso",
         torso="granate", mangas="largas", chompa=True, suelta=True, inferior="falda_larga", color_inf="cafe",
         medias="beige", zapatos="negro", descripcion="Carmen, señora mayor (chompa granate, falda larga)"),
    dict(nombre="luis", sexo="H", altura=1.71, piel="morena_clara", peinado="corto", pelo_color="negro", bigote=True,
         torso="celeste", mangas="largas", cuello_camisa=True, corbata="azul", inferior="pantalon", color_inf="gris_osc",
         zapatos="negro", reloj=True, descripcion="Luis, administrativo (camisa celeste, corbata)"),
    dict(nombre="pedro", sexo="H", altura=1.76, complexion=1.14, piel="oscura", peinado="corto", pelo_color="negro",
         gorra="azul_marino", insignia="mostaza", torso="azul", mangas="cortas", cuello_camisa=True, inferior="pantalon",
         color_inf="azul_marino", zapatos="negro", descripcion="Pedro, vigilante (uniforme azul, gorra)"),
    dict(nombre="brigadista_h", sexo="H", altura=1.73, piel="trigueña", peinado="corto", pelo_color="castaño_oscuro",
         torso="gris", mangas="largas", abrigo="chaleco", color_abrigo="naranja", inferior="pantalon", color_inf="jean_osc",
         zapatos="negro", reloj=True, descripcion="Brigadista, usuario (chaleco naranja)"),
    dict(nombre="brigadista_m", sexo="M", altura=1.62, piel="morena_clara", peinado="cola", pelo_color="castaño_oscuro", flequillo=True,
         torso="blanco", mangas="largas", abrigo="chaleco", color_abrigo="naranja", inferior="pantalon", color_inf="jean_osc",
         zapatos="negro", zapatillas=True, descripcion="Brigadista, usuaria (chaleco naranja)"),
]


def main():
    destino = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "personajes")
    os.makedirs(destino, exist_ok=True)
    filas = ["# nombre sexo altura cadera_x cadera_y rodilla_y tobillo_y hombro_x hombro_y brazo_l abduccion_grados \"descripción\""]
    for d in PERSONAJES:
        p = Personaje(d)
        p.construir()
        p.escribir(destino)
        filas.append(p.fila_medidas())
        print(f"generado {d['nombre']:<13} {d['sexo']}  {d['altura']:.2f} m  {p.triangulos():5d} triángulos  abducción {p.abduccion:.1f}°")
    with open(os.path.join(destino, "personajes.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(filas) + "\n")


if __name__ == "__main__":
    main()
