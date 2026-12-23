"""Convierte BMP de 24 bits (de abajo hacia arriba) a PNG usando solo la biblioteca estándar."""
import struct, sys, zlib

def convertir(ruta_bmp, ruta_png):
    with open(ruta_bmp, "rb") as f:
        d = f.read()
    off = struct.unpack_from("<I", d, 10)[0]
    w, h = struct.unpack_from("<ii", d, 18)
    fila = (w * 3 + 3) & ~3
    filas = []
    for y in range(abs(h) - 1, -1, -1):
        r = d[off + y * fila: off + y * fila + w * 3]
        px = bytearray(w * 3)
        px[0::3], px[1::3], px[2::3] = r[2::3], r[1::3], r[0::3]
        filas.append(b"\x00" + bytes(px))
    def chunk(t, c):
        return struct.pack(">I", len(c)) + t + c + struct.pack(">I", zlib.crc32(t + c) & 0xFFFFFFFF)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, abs(h), 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(b"".join(filas), 9)) + chunk(b"IEND", b"")
    with open(ruta_png, "wb") as f:
        f.write(png)

if __name__ == "__main__":
    for r in sys.argv[1:]:
        convertir(r, r[:-4] + ".png")
