# =====================================================================
#  exportar_aula.py — Separa el mobiliario del classroom en piezas físicas
#  Uso: blender -b -P exportar_aula.py -- <classroom.obj> <carpeta_salida> [escala]
#
#  El OBJ trae el salón completo (paredes y piso en el objeto "Plane") y
#  los muebles formados por varias piezas sueltas (tablero + patas...).
#  · Escala a metros reales (0,5 por defecto: las mesas quedan a 0,75 m)
#  · Agrupa las piezas que se tocan → un mueble por grupo
#  · Reconoce los tipos repetidos por su tamaño y exporta un GLB por tipo
#    (centrado en x/z, apoyado en y = 0, mirando a +z)
#  · Escribe aula_muebles.txt:  tipo archivo cx cz y0 giro ancho alto fondo
#    en coordenadas del salón (origen en su centro, ejes glTF: z = -Y)
#  El OBJ no trae su .mtl: los colores se asignan por nombre de material.
# =====================================================================
import bpy, sys, os, math, mathutils

args = sys.argv[sys.argv.index("--") + 1:]
ruta, salida = args[0], args[1]
ESC = float(args[2]) if len(args) > 2 else 0.5
os.makedirs(salida, exist_ok=True)

COLORES = {   # material del OBJ → color base (sRGB lineal aproximado)
    "Wood_texture": (0.42, 0.26, 0.14), "Chestnut_fine_wood_texture": (0.50, 0.30, 0.17),
    "Material.003": (0.20, 0.20, 0.22), "Material.005": (0.92, 0.90, 0.80), "Material.006": (0.30, 0.30, 0.32),
    "Material.007": (0.15, 0.32, 0.22), "Material.008": (0.85, 0.85, 0.82), "Material.009": (0.55, 0.58, 0.62),
    "Material.010": (0.45, 0.48, 0.52)}

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.wm.obj_import(filepath=ruta)
sc = bpy.context.scene
vl = bpy.context.view_layer
for m in bpy.data.materials:
    c = COLORES.get(m.name, (0.6, 0.6, 0.6))
    m.diffuse_color = (*c, 1)
    if m.use_nodes and m.node_tree:
        for n in m.node_tree.nodes:
            if n.type == 'BSDF_PRINCIPLED':
                n.inputs["Base Color"].default_value = (*c, 1)
                n.inputs["Roughness"].default_value = 0.7

objs = [o for o in sc.objects if o.type == 'MESH' and o.name != "Plane" and len(o.data.polygons) > 0]
for o in [o for o in sc.objects if o.type != 'MESH' or o.name == "Plane"]:
    bpy.data.objects.remove(o, do_unlink=True)

# centro del salón (según el objeto Plane original): se toma de la caja de todo
def caja(o):
    bb = [o.matrix_world @ mathutils.Vector(c) for c in o.bound_box]
    return (mathutils.Vector((min(v.x for v in bb), min(v.y for v in bb), min(v.z for v in bb))),
            mathutils.Vector((max(v.x for v in bb), max(v.y for v in bb), max(v.z for v in bb))))
CX, CY = (-8.812 + 13.224) / 2, (-11.729 + 10.75) / 2     # caja del salón (Plane)

# ---- elimina duplicados exactos (el OBJ repite algunas piezas) ----
vistos, unicos = set(), []
for o in objs:
    a, b = caja(o)
    clave = tuple(round(v, 2) for v in (*a, *b)) + (len(o.data.polygons),)
    if clave in vistos: bpy.data.objects.remove(o, do_unlink=True); continue
    vistos.add(clave); unicos.append(o)
objs = unicos

# ---- agrupar piezas que se tocan (unión-búsqueda sobre cajas infladas) ----
padre = list(range(len(objs)))
def raiz(i):
    while padre[i] != i: padre[i] = padre[padre[i]]; i = padre[i]
    return i
cajas = [caja(o) for o in objs]
for i in range(len(objs)):
    for j in range(i + 1, len(objs)):
        a1, b1 = cajas[i]; a2, b2 = cajas[j]
        e = 0.03
        if all(a1[k] - e <= b2[k] and a2[k] - e <= b1[k] for k in range(3)):
            padre[raiz(i)] = raiz(j)
grupos = {}
for i in range(len(objs)): grupos.setdefault(raiz(i), []).append(i)

# ---- tipos por tamaño ----
muebles = []
for g in grupos.values():
    a = mathutils.Vector((min(cajas[i][0].x for i in g), min(cajas[i][0].y for i in g), min(cajas[i][0].z for i in g)))
    b = mathutils.Vector((max(cajas[i][1].x for i in g), max(cajas[i][1].y for i in g), max(cajas[i][1].z for i in g)))
    d = (b - a) * ESC
    if max(d) < 0.08: continue
    muebles.append({"idx": g, "a": a, "b": b, "dim": d})
tipos = []
for m in muebles:
    sx, sy, sz = m["dim"]
    firma = (round(max(sx, sy), 1), round(min(sx, sy), 1), round(sz, 1))
    for t in tipos:
        if all(abs(firma[k] - t["firma"][k]) <= 0.06 for k in range(3)):
            m["tipo"] = t; t["n"] += 1; break
    else:
        t = {"firma": firma, "n": 1, "proto": m, "nombre": "mueble%02d" % len(tipos)}
        tipos.append(t); m["tipo"] = t

def nombrar(t):
    lmax, lmin, alto = t["firma"]
    if alto > 1.8 and lmin < 0.2: return "pizarra"
    if 0.6 <= alto <= 0.85 and lmax > 1.2: return "mesa"
    if 0.7 <= alto <= 1.1 and lmax < 0.7: return "silla"
    if alto < 0.6 and lmax < 0.7 and t["proto"]["a"].z * ESC > 1.5: return "lampara"
    return t["nombre"]
for t in tipos: t["nombre"] = nombrar(t) if sum(1 for o in tipos if nombrar(o) == nombrar(t)) == 1 else t["nombre"]

# ---- exportar cada tipo ----
def exportar_tipo(t):
    m = t["proto"]
    copias = []
    for i in m["idx"]:
        o = objs[i].copy(); o.data = objs[i].data.copy(); sc.collection.objects.link(o); copias.append(o)
    bpy.ops.object.select_all(action='DESELECT')
    for o in copias: o.select_set(True)
    vl.objects.active = copias[0]
    if len(copias) > 1: bpy.ops.object.join()
    o = vl.objects.active
    c = (m["a"] + m["b"]) / 2
    o.location -= mathutils.Vector((c.x, c.y, m["a"].z))
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    o.scale = (ESC, ESC, ESC)
    bpy.ops.object.transform_apply(scale=True)
    n = sum(len(p.vertices) - 2 for p in o.data.polygons)
    if n > 3000:
        d = o.modifiers.new("dec", 'DECIMATE'); d.ratio = 3000.0 / n
        bpy.ops.object.modifier_apply(modifier=d.name)
    bpy.ops.export_scene.gltf(filepath=os.path.join(salida, t["nombre"] + ".glb"), export_format='GLB',
                              use_selection=True, export_yup=True, export_apply=True)
    bpy.data.objects.remove(o, do_unlink=True)
    return sum(len(p.vertices) - 2 for p in o.data.polygons) if False else n

for t in tipos:
    n = exportar_tipo(t)
    print("TIPO", t["nombre"], t["firma"], "x%d" % t["n"], "tris", n)

with open(os.path.join(salida, "aula_muebles.txt"), "w", encoding="utf-8") as f:
    f.write("# mobiliario del classroom (generado por herramientas/blender/exportar_aula.py)\n")
    f.write("# tipo archivo cx cz y0 giro ancho alto fondo   (m, origen en el centro del salón)\n")
    f.write("# salon %.3f %.3f %.3f\n" % ((13.224 + 8.812) * ESC, (10.75 + 11.729) * ESC, 8.0 * ESC))
    for m in muebles:
        t = m["tipo"]
        sx, sy, sz = m["dim"]
        px, py, pz = t["proto"]["dim"]
        giro = 0 if abs(sx - px) < abs(sx - py) else 90
        c = (m["a"] + m["b"]) / 2
        cx, cz = (c.x - CX) * ESC, -(c.y - CY) * ESC
        f.write("%s %s.glb %.3f %.3f %.3f %d %.3f %.3f %.3f\n" % (t["nombre"], t["nombre"], cx, cz, m["a"].z * ESC, giro,
                                                               px, pz, py))
print("MUEBLES", len(muebles), "TIPOS", len(tipos))
