# =====================================================================
#  exportar_parque.py — Prepara el parque (Park09.blend) para el simulador
#  Uso:
#     python herramientas/reducir_texturas.py <park> <park>/tex1024
#     blender -b Park09.blend -P exportar_parque.py -- <carpeta_salida> <carpeta_texturas> [--sin-arboles]
#
#  --sin-arboles: el GLB sale sin los árboles del parque (el simulador coloca otro
#  modelo en su lugar); parque_suelo.txt conserva sus troncos ("S … tree.NNN").
#
#  · Usa las texturas reducidas (1024 px) y las incrusta en el GLB como JPEG
#  · Convierte los árboles (curvas) en mallas y reduce polígonos (Decimate)
#  · Separa la malla del parque por material y por piezas sueltas para
#    obtener las cajas de colisión de bancas, mesas y juegos
#  · Deja el césped en y = 0 y el parque centrado en el origen
#  · Exporta parque.glb (Y arriba) y parque_suelo.txt con:
#      - mapa de alturas (celdas de 0,25 m) del terreno y el puente
#      - celdas de agua (W) y no transitables (X)
#      - cajas sólidas "S x0 z0 x1 z1 alto nombre"
#      - material de cada celda "M <fila>" (para el sonido de los pasos):
#        c césped, t tierra, a asfalto, r arena, m madera (puente), l líneas, w agua, - nada
#  Ejes del simulador: x = X, y = Z, z = -Y (los mismos de glTF)
# =====================================================================
import bpy, sys, os, math, mathutils
from collections import Counter

args = sys.argv[sys.argv.index("--") + 1:]
salida, texturas = args[0], args[1]
SIN_ARBOLES = "--sin-arboles" in args
os.makedirs(salida, exist_ok=True)

SUELO = {"Grass", "Ground", "Line", "Sand", "Bridge", "Water", "Asphalt"}
SOLIDOS = {"Bench", "Picnic table", "Tennis table", "Swings1", "Swings02", "Basketball red", "Material"}

# ---- texturas reducidas: se cargan como imágenes nuevas y se reemplazan en
#      los nodos (las del .blend no se dejan recargar en modo sin interfaz) ----
nuevas = {}
for m in bpy.data.materials:
    if not (m.use_nodes and m.node_tree): continue
    for n in m.node_tree.nodes:
        if n.type != 'TEX_IMAGE' or not n.image: continue
        nombre = os.path.basename(n.image.filepath.replace("\\", "/")) or n.image.name
        cand = os.path.join(texturas, nombre)
        if not nombre or not os.path.isfile(cand):
            cand = os.path.join(texturas, n.image.name.split(".jpg")[0] + ".jpg")
        if not os.path.isfile(cand): print("IMG_FALTA", nombre); continue
        if cand not in nuevas: nuevas[cand] = bpy.data.images.load(cand, check_existing=True)
        n.image = nuevas[cand]
for img in nuevas.values(): print("IMG", img.name, img.has_data, tuple(img.size))

# ---- materiales: Diffuse BSDF → Principled BSDF (el exportador glTF solo
#      reconoce la textura de color conectada a un Principled) ----
for m in bpy.data.materials:
    if not (m.use_nodes and m.node_tree): continue
    nt = m.node_tree
    img = next((n for n in nt.nodes if n.type == 'TEX_IMAGE' and n.image), None)
    salida_m = next((n for n in nt.nodes if n.type == 'OUTPUT_MATERIAL'), None)
    if not salida_m: continue
    bsdf = nt.nodes.new('ShaderNodeBsdfPrincipled')
    bsdf.inputs["Roughness"].default_value = 0.9
    bsdf.inputs["Metallic"].default_value = 0.0
    for l in list(salida_m.inputs["Surface"].links): nt.links.remove(l)
    nt.links.new(bsdf.outputs["BSDF"], salida_m.inputs["Surface"])
    if img: nt.links.new(img.outputs["Color"], bsdf.inputs["Base Color"])
    print("MATERIAL", m.name, "textura" if img else "color")

sc = bpy.context.scene
vl = bpy.context.view_layer
def seleccionar(objs):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs: o.select_set(True)
    vl.objects.active = objs[0]

# ---- árboles: curvas → malla ----
curvas = [o for o in sc.objects if o.type == 'CURVE']
if curvas:
    seleccionar(curvas)
    bpy.ops.object.convert(target='MESH')

def decimar(o, objetivo):
    n = sum(len(p.vertices) - 2 for p in o.data.polygons)
    if n <= objetivo: return
    d = o.modifiers.new("dec", 'DECIMATE'); d.ratio = objetivo / n
    seleccionar([o]); bpy.ops.object.modifier_apply(modifier=d.name)

# Los troncos (curvas con cientos de ramitas sueltas) no se dejan reducir:
# se reemplazan por un cilindro de 8 lados con la misma corteza (las ramas
# quedan ocultas por el follaje).
for o in list(sc.objects):
    if o.type != 'MESH' or not o.name.lower().startswith("tree"): continue
    bb = [o.matrix_world @ mathutils.Vector(c) for c in o.bound_box]
    base = mathutils.Vector((sum(v.x for v in bb) / 8, sum(v.y for v in bb) / 8, min(v.z for v in bb)))
    alto = (max(v.z for v in bb) - base.z) * 0.62
    mat = o.data.materials[0] if o.data.materials else None
    nombre = o.name
    for hijo in list(o.children):              # las hojas cuelgan del tronco: conservar su posición
        mw = hijo.matrix_world.copy(); hijo.parent = None; hijo.matrix_world = mw
    bpy.data.objects.remove(o, do_unlink=True)
    bpy.ops.mesh.primitive_cone_add(vertices=8, radius1=0.17, radius2=0.09, depth=alto,
                                    location=(base.x, base.y, base.z + alto / 2))
    t = vl.objects.active
    t.name = nombre
    if mat: t.data.materials.append(mat)
    # UV cilíndrica del tronco: u = ángulo, v = altura
    me = t.data; uv = me.uv_layers.new(name="UVMap")
    for p in me.polygons:
        for li in p.loop_indices:
            co = me.vertices[me.loops[li].vertex_index].co
            uv.data[li].uv = (math.atan2(co.y, co.x) / math.pi + 1.0, co.z * 0.8)
# Follaje: son tarjetas de hojas sueltas; Decimate las deforma. Se conserva
# un 30 % de las tarjetas (al azar, reproducible) agrandadas 1,6 veces.
import bmesh, random
rnd = random.Random(7)
for o in list(sc.objects):
    if o.type != 'MESH' or not o.name.lower().startswith("leaves"): continue
    bm = bmesh.new(); bm.from_mesh(o.data); bm.faces.ensure_lookup_table()
    visitadas, islas = set(), []
    for f in bm.faces:
        if f.index in visitadas: continue
        pila, isla = [f], []
        visitadas.add(f.index)
        while pila:
            g = pila.pop(); isla.append(g)
            for e in g.edges:
                for h in e.link_faces:
                    if h.index not in visitadas: visitadas.add(h.index); pila.append(h)
        islas.append(isla)
    borrar = []
    for isla in islas:
        if rnd.random() < 0.30:
            vs = {v for f in isla for v in f.verts}
            c = sum((v.co for v in vs), mathutils.Vector()) / len(vs)
            for v in vs: v.co = c + (v.co - c) * 1.6
        else:
            borrar.extend(isla)
    bmesh.ops.delete(bm, geom=borrar, context='FACES')
    bm.to_mesh(o.data); bm.free()

# ---- malla del parque: separar por material y por piezas sueltas ----
cubo = bpy.data.objects["Cube"]
seleccionar([cubo])
bpy.ops.object.mode_set(mode='EDIT')
bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.mesh.separate(type='MATERIAL')
bpy.ops.object.mode_set(mode='OBJECT')
partes = [o for o in sc.objects if o.type == 'MESH' and (o == cubo or o.name.startswith("Cube."))]
def material(o):
    return o.data.materials[0].name if o.data.materials and o.data.materials[0] else ""
for o in partes:
    if material(o) in SOLIDOS:
        seleccionar([o])
        bpy.ops.object.mode_set(mode='EDIT')
        bpy.ops.mesh.select_all(action='SELECT')
        bpy.ops.mesh.separate(type='LOOSE')
        bpy.ops.object.mode_set(mode='OBJECT')
for o in [o for o in sc.objects if o.type == 'MESH' and material(o) == "Grass"]:
    decimar(o, 14000)

# ---- nivel del césped y centrado ----
alturas = Counter()
mallas = [o for o in sc.objects if o.type == 'MESH']
for o in mallas:
    if material(o) != "Grass": continue
    for p in o.data.polygons:
        n = o.matrix_world.to_3x3() @ p.normal
        if n.z > 0.95: alturas[round((o.matrix_world @ p.center).z, 2)] += p.area
z0 = alturas.most_common(1)[0][0] if alturas else 0.0
mn = mathutils.Vector((1e9,)*3); mx = mathutils.Vector((-1e9,)*3)
for o in mallas:
    for c in o.bound_box:
        w = o.matrix_world @ mathutils.Vector(c)
        mn = mathutils.Vector(map(min, mn, w)); mx = mathutils.Vector(map(max, mx, w))
cx, cy = (mn.x + mx.x) / 2, (mn.y + mx.y) / 2
T = mathutils.Matrix.Translation((-cx, -cy, -z0))
for o in [o for o in sc.objects if o.parent is None]: o.matrix_world = T @ o.matrix_world
vl.update()
mn = mn - mathutils.Vector((cx, cy, z0)); mx = mx - mathutils.Vector((cx, cy, z0))
print("NIVEL_CESPED", z0, "TAM", tuple(round(v, 2) for v in (mx - mn)))

def caja(o):
    bb = [o.matrix_world @ mathutils.Vector(c) for c in o.bound_box]
    return (mathutils.Vector((min(v.x for v in bb), min(v.y for v in bb), min(v.z for v in bb))),
            mathutils.Vector((max(v.x for v in bb), max(v.y for v in bb), max(v.z for v in bb))))

# ---- mapa de alturas por trazado de rayos (solo superficies de suelo) ----
dg = bpy.context.evaluated_depsgraph_get()
TAM = 0.25
W = int(math.ceil((mx.x - mn.x) / TAM)); H = int(math.ceil((mx.y - mn.y) / TAM))
filas, mats = [], []
LETRA = {"Grass": "c", "Ground": "t", "Line": "l", "Sand": "r", "Bridge": "m", "Water": "w", "Asphalt": "a"}
for j in range(H):
    zsim = -mx.y + (j + 0.5) * TAM            # z del simulador = -Y
    fila, fmat = [], []
    for i in range(W):
        x = mn.x + (i + 0.5) * TAM
        origen = mathutils.Vector((x, -zsim, 30.0))
        valor, letra = "X", "-"
        for _ in range(12):
            ok, loc, nor, idx, obj, _m = sc.ray_cast(dg, origen, (0, 0, -1))
            if not ok: break
            mat = material(obj)
            # la cancha de básquet es de "Material" (como los postes de los aros): sus caras
            # horizontales a ras de piso son asfalto transitable
            if mat == "Material" and nor.z > 0.9 and loc.z < 0.5: mat = "Asphalt"
            # las líneas blancas solo son suelo a ras de piso (los soportes de los aros
            # también usan ese material y no se pisan)
            if mat == "Line" and loc.z > 0.5: mat = "Material"
            if mat not in SUELO or nor.z < 0.25:
                origen = loc + mathutils.Vector((0, 0, -0.02)); continue
            valor = "W" if mat == "Water" else "%.2f" % loc.z
            letra = LETRA.get(mat, "-")
            break
        fila.append(valor)
        fmat.append(letra)
    filas.append(fila)
    mats.append(fmat)

# ---- huecos del puente: entre las tablas el rayo llega al agua ("W") aunque el
#      tablero sea transitable; una celda de agua con tablero a ambos lados (en la
#      misma fila o columna, hasta 2 celdas) toma la altura promedio ----
def _alt(v): return None if v in ("W", "X") else float(v)
for _pasada in range(2):
    nuevos = []
    for j in range(H):
        for i in range(W):
            if filas[j][i] != "W": continue
            for di, dj in ((1, 0), (0, 1)):
                par = None
                for d in (1, 2):
                    a_ = filas[j - dj * d][i - di * d] if 0 <= i - di * d < W and 0 <= j - dj * d < H else "W"
                    b_ = filas[j + dj * d][i + di * d] if 0 <= i + di * d < W and 0 <= j + dj * d < H else "W"
                    ha, hb = _alt(a_), _alt(b_)
                    if ha is not None and hb is not None and ha > 0.03 and hb > 0.03 and abs(ha - hb) < 0.3:
                        par = (ha + hb) / 2; break
                if par is not None: nuevos.append((j, i, "%.2f" % par)); break
    for j, i, v in nuevos: filas[j][i] = v; mats[j][i] = "m"     # tablas del puente
    print("PUENTE celdas rellenadas", len(nuevos))

# ---- cajas sólidas ----
solidos = []
for o in sc.objects:
    if o.type != 'MESH': continue
    a, b = caja(o)
    nm = o.name.lower()
    if nm.startswith("leaves"): continue
    if nm.startswith("tree"):                         # tronco: solo la base
        c = (a + b) / 2
        r = 0.22
        solidos.append((c.x - r, -(c.y + r), c.x + r, -(c.y - r), 2.0, o.name)); continue
    if material(o) not in SOLIDOS: continue
    if b.z < 0.2 or (b - a).length < 0.15: continue
    solidos.append((a.x, -b.y, b.x, -a.y, b.z, o.name.replace(" ", "_") + "_" + material(o).replace(" ", "_")))

with open(os.path.join(salida, "parque_suelo.txt"), "w", encoding="utf-8") as f:
    f.write("# mapa de alturas del parque (generado por herramientas/blender/exportar_parque.py)\n")
    f.write("# x0 z0 tam W H ; luego H filas de W valores: altura (m), W = agua, X = no transitable\n")
    f.write("%.3f %.3f %.3f %d %d\n" % (mn.x, -mx.y, TAM, W, H))
    for fila in filas: f.write(" ".join(fila) + "\n")
    f.write("# material por celda (pasos): M fila\n")
    for fm in mats: f.write("M " + "".join(fm) + "\n")
    f.write("# solidos: S x0 z0 x1 z1 alto nombre\n")
    for s_ in solidos: f.write("S %.3f %.3f %.3f %.3f %.3f %s\n" % s_)
print("MAPA", W, H, "SOLIDOS", len(solidos))

conteo = Counter()
for o in sc.objects:
    if o.type == 'MESH':
        clave = o.name.split(".")[0] + ":" + material(o)
        conteo[clave] += sum(len(p.vertices) - 2 for p in o.data.polygons)
for k, v in conteo.most_common(12): print("PESO", k, v)
if SIN_ARBOLES:                                   # los troncos ya quedaron como sólidos
    for o in [o for o in sc.objects if o.type == 'MESH' and o.name.lower().startswith(("tree", "leaves"))]:
        bpy.data.objects.remove(o, do_unlink=True)
    print("SIN_ARBOLES")
# ---- coordenadas UV: el .blend usaba coordenadas generadas (sin mapa UV).
#      Proyección en caja según la normal dominante; 1 repetición cada 2 m
#      (las hojas, cada 0,6 m). ----
for o in sc.objects:
    if o.type != 'MESH': continue
    me = o.data
    if me.uv_layers and o.name.lower().startswith("tree"): continue    # los troncos ya traen UV
    while me.uv_layers: me.uv_layers.remove(me.uv_layers[0])
    uv = me.uv_layers.new(name="UVMap")
    escala = 1.0 / (0.6 if o.name.lower().startswith("leaves") else 2.0)
    M = o.matrix_world
    for p in me.polygons:
        n = (M.to_3x3() @ p.normal)
        ax = max(range(3), key=lambda k: abs(n[k]))
        for li in p.loop_indices:
            w = M @ me.vertices[me.loops[li].vertex_index].co
            if ax == 2: u, v = w.x, w.y
            elif ax == 1: u, v = w.x, w.z
            else: u, v = w.y, w.z
            uv.data[li].uv = (u * escala, v * escala)

# une todo en un solo objeto para un único draw call por material
mallas = [o for o in sc.objects if o.type == 'MESH']
seleccionar(mallas)
bpy.ops.object.join()
tris = sum(len(p.vertices) - 2 for p in vl.objects.active.data.polygons)
print("TRIANGULOS_FINAL", tris)
bpy.ops.export_scene.gltf(filepath=os.path.join(salida, "parque.glb"), export_format='GLB',
                          export_image_format='JPEG', export_jpeg_quality=82, export_apply=True,
                          export_yup=True, export_cameras=False, export_lights=False)
