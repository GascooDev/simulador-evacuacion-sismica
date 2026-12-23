"""Reduce las texturas de una carpeta a un lado máximo (por defecto 1024 px).

Uso: python reducir_texturas.py <carpeta_origen> <carpeta_destino> [lado_max]
Mantiene el nombre de archivo; las texturas pesadas de los paquetes de modelos
(4096 px, 20 MB) quedan en ~200-400 KB, suficiente para tiempo real.
"""
import os
import sys
from PIL import Image

Image.MAX_IMAGE_PIXELS = None


def main():
    origen, destino = sys.argv[1], sys.argv[2]
    lado = int(sys.argv[3]) if len(sys.argv) > 3 else 1024
    os.makedirs(destino, exist_ok=True)
    for nombre in sorted(os.listdir(origen)):
        if not nombre.lower().endswith((".jpg", ".jpeg", ".png", ".tga")):
            continue
        im = Image.open(os.path.join(origen, nombre))
        im.thumbnail((lado, lado), Image.LANCZOS)
        ruta = os.path.join(destino, nombre)
        if nombre.lower().endswith((".jpg", ".jpeg")):
            im.convert("RGB").save(ruta, quality=85, optimize=True)
        else:
            im.save(ruta, optimize=True)
        print(f"{nombre}: {im.size[0]}x{im.size[1]}")


if __name__ == "__main__":
    main()
