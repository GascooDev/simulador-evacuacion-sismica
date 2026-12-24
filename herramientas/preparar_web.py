# =====================================================================
#  preparar_web.py — Datos de la versión web (build_web/datos/assets)
#
#  1. Hornea los modelos con la versión de escritorio (--hornear): la web no
#     tiene Assimp y lee solo los .cache.
#  2. Copia los archivos de texto, la tipografía y el acelerograma.
#  3. Deja fuera a Rover (personaje con derechos de autor de terceros): se
#     quita su línea de personajes3d.txt y su horneado.
#
#  Uso (desde la raíz del proyecto, con el ejecutable de escritorio compilado):
#     python herramientas/preparar_web.py [build/SimuladorSismo.exe]
# =====================================================================
import os, shutil, subprocess, sys

exe = sys.argv[1] if len(sys.argv) > 1 else os.path.join("build", "SimuladorSismo.exe")
destino = os.path.join("build_web", "datos")
EXCLUIR_PERSONAJES = {"perro"}          # Rover

if os.path.isdir(destino): shutil.rmtree(destino)
r = subprocess.run([exe, "--hornear", destino], capture_output=True, text=True, encoding="utf-8", errors="replace")
print("\n".join(l for l in r.stdout.splitlines() if "Horno" in l or "horneados" in l))
if r.returncode != 0: sys.exit("No se pudieron hornear los modelos")

# archivos de datos que lee el juego (todo lo que no es un modelo 3D)
for raiz, _, archivos in os.walk("assets"):
    for a in archivos:
        if a.lower().endswith((".glb", ".gltf", ".fbx", ".obj")): continue
        origen = os.path.join(raiz, a)
        dst = os.path.join(destino, origen)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copy2(origen, dst)

# fuera Rover
lista = os.path.join(destino, "assets", "personajes3d", "personajes3d.txt")
with open(lista, encoding="utf-8") as f: lineas = f.readlines()
with open(lista, "w", encoding="utf-8", newline="\n") as f:
    for l in lineas:
        if l.split() and l.split()[0] in EXCLUIR_PERSONAJES: continue
        f.write(l)
for n in EXCLUIR_PERSONAJES:
    c = os.path.join(destino, "assets", "personajes3d", n + ".glb.cache")
    if os.path.exists(c): os.remove(c)

total = sum(os.path.getsize(os.path.join(r_, a)) for r_, _, fs in os.walk(destino) for a in fs)
print("Datos web: %.1f MB en %s" % (total / 1048576, destino))
