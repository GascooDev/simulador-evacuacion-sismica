# =====================================================================
#  exportar_objeto.py — Prepara un objeto (OBJ/GLB/FBX) para el simulador
#  Uso:
#   blender -b -P exportar_objeto.py -- <entrada> <salida.glb> [opciones]
#     --altura H         escala uniforme para que mida H metros de alto
#     --quitar a,b       elimina objetos por nombre (fondos, planos)
#     --tris N           presupuesto de triángulos (Decimate proporcional)
#     --giro G           rota G grados alrededor del eje vertical (frente → +z)
#     --color mat=r,g,b  color base para materiales sin textura (repetible)
#     --alfa             conserva la transparencia de las texturas (hojas, rejas)
#     --tarjetas malla=f,e  follaje hecho de tarjetas sueltas: conserva la fracción f
#                        (al azar, reproducible) agrandada e veces; Decimate las
#                        deformaría. Con --tarjetas, --tris reduce solo las demás mallas
#  · Centra el objeto en x/z y lo apoya en y = 0
#  · Conserva solo la textura de color base, reducida a 1024 px (JPEG)
# =====================================================================
import bpy, sys, os, math, mathutils

args = sys.argv[sys.argv.index("--") + 1:]
entrada, salida = args[0], args[1]
opc = {"--altura": None, "--quitar": "", "--tris": None, "--giro": "0"}
colores = {}
tarjetas = {}
ALFA = "--alfa" in args
args = [a for a in args if a != "--alfa"]
i = 2
while i < len(args):
    if args[i] == "--color":
        k, v = args[i + 1].split("=")
        colores[k] = tuple(float(x) for x in v.split(","))
    elif args[i] == "--tarjetas":
        k, v = args[i + 1].split("=")
        tarjetas[k] = tuple(float(x) for x in v.split(","))
    else:
        opc[args[i]] = args[i + 1]
    i += 2

bpy.ops.wm.read_factory_settings(use_empty=True)
ext = os.path.splitext(entrada)[1].lower()
if ext == ".obj": bpy.ops.wm.obj_import(filepath=entrada)
elif ext == ".fbx": bpy.ops.import_scene.fbx(filepath=entrada)
else: bpy.ops.import_scene.gltf(filepath=entrada)
sc = bpy.context.scene
vl = bpy.context.view_layer
for nombre in filter(None, opc["--quitar"].split(",")):
    if nombre in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[nombre], do_unlink=True)

# ---- materiales: solo color base ----
for m in bpy.data.materials:
    if m.name in colores:
        c = colores[m.name]
        m.diffuse_color = (*c, 1)
    if not (m.use_nodes and m.node_tree): continue
    nt = m.node_tree
    for n in nt.nodes:
        if n.type != 'BSDF_PRINCIPLED': continue
        if m.name in colores: n.inputs["Base Color"].default_value = (*colores[m.name], 1)
        quitar = ("Metallic", "Roughness", "Normal", "Specular IOR Level") + (() if ALFA else ("Alpha",))
        for entrada_ in quitar:
            if entrada_ in n.inputs:
                for l in list(n.inputs[entrada_].links): nt.links.remove(l)
        n.inputs["Metallic"].default_value = 0.0
        n.inputs["Roughness"].default_value = 0.75
for img in bpy.data.images:
    if img.size[0] > 1024 or img.size[1] > 1024:
        f = 1024.0 / max(img.size)
        img.scale(max(1, int(img.size[0] * f)), max(1, int(img.size[1] * f)))

mallas = [o for o in sc.objects if o.type == 'MESH']
if tarjetas:
    import bmesh, random
    random.seed(7)
    for m_ in mallas:
        clave = next((k for k in tarjetas if k in m_.name), None)
        if clave is None:                                  # tronco y ramas: Decimate normal
            n_ = sum(len(p.vertices) - 2 for p in m_.data.polygons)
            if opc["--tris"] and n_ > int(opc["--tris"]):
                vl.objects.active = m_
                d = m_.modifiers.new("dec", 'DECIMATE'); d.ratio = int(opc["--tris"]) / n_
                bpy.ops.object.modifier_apply(modifier=d.name)
            continue
        frac, esc = tarjetas[clave]
        b = bmesh.new(); b.from_mesh(m_.data); b.faces.ensure_lookup_table()
        visto, islas = set(), []
        for f0 in b.faces:                                 # islas = tarjetas conectadas
            if f0.index in visto: continue
            pila, isla = [f0], []
            visto.add(f0.index)
            while pila:
                f1 = pila.pop(); isla.append(f1)
                for e in f1.edges:
                    for f2 in e.link_faces:
                        if f2.index not in visto: visto.add(f2.index); pila.append(f2)
            islas.append(isla)
        borrar = []
        for isla in islas:
            if random.random() < frac:
                vs = {v for f1 in isla for v in f1.verts}
                c = sum((v.co for v in vs), mathutils.Vector()) / len(vs)
                for v in vs: v.co = c + (v.co - c) * esc
            else: borrar.extend(isla)
        bmesh.ops.delete(b, geom=borrar, context='FACES')
        b.to_mesh(m_.data); b.free()
        print("TARJETAS", m_.name, "islas", len(islas), "tris", sum(len(p.vertices) - 2 for p in m_.data.polygons))
    opc["--tris"] = None
bpy.ops.object.select_all(action='DESELECT')
for o in mallas: o.select_set(True)
vl.objects.active = mallas[0]
bpy.ops.object.parent_clear(type='CLEAR_KEEP_TRANSFORM')
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
if len(mallas) > 1: bpy.ops.object.join()
o = vl.objects.active
for v in [x for x in sc.objects if x.type != 'MESH']: bpy.data.objects.remove(v, do_unlink=True)

# ---- escala, giro, centrado ----
bb = [o.matrix_world @ mathutils.Vector(c) for c in o.bound_box]
alto = max(v.z for v in bb) - min(v.z for v in bb)
s = float(opc["--altura"]) / alto if opc["--altura"] else 1.0
o.rotation_euler = (0, 0, math.radians(float(opc["--giro"])))
o.scale = (s, s, s)
bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
bb = [o.matrix_world @ mathutils.Vector(c) for c in o.bound_box]
o.location -= mathutils.Vector(((max(v.x for v in bb) + min(v.x for v in bb)) / 2,
                                (max(v.y for v in bb) + min(v.y for v in bb)) / 2, min(v.z for v in bb)))
bpy.ops.object.transform_apply(location=True)

n = sum(len(p.vertices) - 2 for p in o.data.polygons)
if opc["--tris"] and n > int(opc["--tris"]):
    d = o.modifiers.new("dec", 'DECIMATE'); d.ratio = int(opc["--tris"]) / n
    bpy.ops.object.modifier_apply(modifier=d.name)
n2 = sum(len(p.vertices) - 2 for p in o.data.polygons)
bb = [o.matrix_world @ mathutils.Vector(c) for c in o.bound_box]
dim = tuple(round(max(v[k] for v in bb) - min(v[k] for v in bb), 3) for k in range(3))
print("OBJETO", os.path.basename(salida), "tris %d -> %d" % (n, n2), "dim XYZ", dim)
os.makedirs(os.path.dirname(os.path.abspath(salida)), exist_ok=True)
bpy.ops.export_scene.gltf(filepath=salida, export_format='GLB', export_image_format='AUTO' if ALFA else 'JPEG',
                          export_jpeg_quality=85, export_yup=True, export_apply=True)   # con alfa: PNG
