# =====================================================================
#  rig_personaje.py — Esqueleto, pesos, animaciones y variantes de color
#  para un personaje estático (OBJ/FBX/GLB en pose T o A).
#
#  Uso:
#   blender -b -P rig_personaje.py -- <entrada> <carpeta_salida> <altura_m> <tris> <variantes.txt>
#                                      [girar] [--zonas mapa.txt]
#                                      [--materiales] [--quitar patron1,patron2]
#                                      [--ocultos material1,material2] [--pesos auto|distancia]
#                                      [--ocultos-brazo material] [--capucha material]
#                                      [--texturas carpeta] [--pesos-originales]
#  --texturas: vuelve a enlazar por nombre las imágenes que el FBX no encuentra.
#  --pesos-originales: si el modelo ya viene riggeado (esqueleto tipo UE/Rigify),
#    agrupa sus pesos de piel en los 19 huesos y coloca las articulaciones donde
#    están en el modelo original, en lugar de calcular pesos por distancia.
#  --materiales conserva los materiales y texturas del modelo (en vez de las
#  zonas de color) y --quitar elimina mallas por nombre (p. ej. sombras de ojos).
#
#  mapa.txt (opcional): "material zona" por línea, para modelos cuyos
#  materiales no tienen nombres reconocibles (p. ej. VRayMtl15 zapatos).
#
#  variantes.txt: una línea por variante:
#     nombre  piel=r,g,b  ropa=r,g,b  pantalon=r,g,b  zapatos=r,g,b  cabello=r,g,b  camisa=r,g,b
#
#  Pasos:
#   1. Orienta el modelo (frente → +z de glTF, es decir -Y en Blender), lo
#      escala a la altura pedida y apoya los pies en el piso.
#   2. Reduce polígonos y separa la malla en zonas de color (piel, ropa,
#      pantalón, zapatos, cabello) por material o por posición.
#   3. Crea un esqueleto humanoide (19 huesos) ajustado a las proporciones
#      del modelo y a la pose de los brazos detectada.
#   4. Pesos de piel: distancia de cada vértice a los segmentos de hueso
#      (los 3 más cercanos) y suavizado sobre la malla.
#   5. Animaciones por fotogramas clave: reposo, caminar, correr,
#      sentadilla, cubrirse, saltar y caer.
#   6. Exporta un GLB por variante (mismo esqueleto y animaciones).
# =====================================================================
import bpy, bmesh, sys, os, math, mathutils
import numpy as np
from mathutils import Vector, Quaternion, Matrix

args = sys.argv[sys.argv.index("--") + 1:]
entrada, salida, ALTURA, TRIS, archivo_var = args[0], args[1], float(args[2]), int(args[3]), args[4]
CONSERVAR = "--materiales" in args
QUITAR = args[args.index("--quitar") + 1].split(",") if "--quitar" in args else []
# materiales cuyas caras se borran (cuerpo oculto bajo la ropa, que asoma al reducir la malla)
OCULTOS = args[args.index("--ocultos") + 1].split(",") if "--ocultos" in args else []
# piel de los brazos bajo las mangas: se borra hasta la muñeca (las manos se conservan)
OCULTOS_BRAZO = args[args.index("--ocultos-brazo") + 1].split(",") if "--ocultos-brazo" in args else []
# --capucha material: la prenda (capucha, cuello) sigue al pecho, no a la cabeza
CAPUCHA = args[args.index("--capucha") + 1].split(",") if "--capucha" in args else []
TEXTURAS = args[args.index("--texturas") + 1] if "--texturas" in args else None
ORIG = "--pesos-originales" in args
os.makedirs(salida, exist_ok=True)
FPS = 30

bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.render.fps = FPS
vl = bpy.context.view_layer
ext = os.path.splitext(entrada)[1].lower()
if ext == ".obj": bpy.ops.wm.obj_import(filepath=entrada)
elif ext == ".fbx": bpy.ops.import_scene.fbx(filepath=entrada)
else: bpy.ops.import_scene.gltf(filepath=entrada)

if TEXTURAS:                              # imágenes que el FBX buscaba en otra carpeta
    archivos = {}
    for raiz, _, fs in os.walk(TEXTURAS):
        for f_ in fs: archivos.setdefault(os.path.splitext(f_)[0].lower(), os.path.join(raiz, f_))
    for img in bpy.data.images:
        if img.size[0]: continue
        clave_ = os.path.splitext(os.path.basename(img.filepath))[0].lower()
        if clave_ in archivos:
            img.filepath = archivos[clave_]; img.reload()
        print("TEXTURA", img.name, "->", os.path.basename(img.filepath), img.size[:])

def hueso_nuestro(n):
    """Hueso del esqueleto de 19 al que se suma un grupo de pesos del original."""
    l = n.lower()
    lado = ".L" if l.endswith("_l") or ".l" in l else (".R" if l.endswith("_r") or ".r" in l else "")
    if l.startswith("pelvis"): return "Hips"
    if l.startswith("spine_01"): return "Spine"
    if l.startswith("spine_"): return "Chest"
    if l.startswith("neck"): return "Neck"
    if l.startswith("clavicle"): return "Shoulder" + lado
    if l.startswith("upperarm"): return "UpperArm" + lado
    if l.startswith("lowerarm"): return "ForeArm" + lado
    if l.startswith(("hand", "index", "middle", "ring", "pinky", "thumb")): return "Hand" + lado
    if l.startswith("thigh"): return "UpLeg" + lado
    if l.startswith("calf"): return "Leg" + lado
    if l.startswith(("foot", "ball")): return "Foot" + lado
    return "Head"                          # cabeza, cara, ojos, mandíbula, lengua
juntas = {}
if ORIG:
    for a0 in [o for o in sc.objects if o.type == 'ARMATURE']:
        for b in a0.data.bones: juntas[b.name] = a0.matrix_world @ b.head_local
    for o in [o for o in sc.objects if o.type == 'MESH']:
        gi = {g.index: g.name for g in o.vertex_groups}
        pesos = {}
        for v in o.data.vertices:
            for e in v.groups:
                if e.weight > 0 and e.group in gi:
                    k_ = (hueso_nuestro(gi[e.group]), v.index); pesos[k_] = pesos.get(k_, 0.0) + e.weight
        for g in list(o.vertex_groups): o.vertex_groups.remove(g)
        for (h_, vi), w_ in pesos.items():
            g = o.vertex_groups.get(h_) or o.vertex_groups.new(name=h_)
            g.add([vi], w_, 'ADD')
    print("PESOS originales agrupados; %d articulaciones" % len(juntas))
M = Matrix.Identity(4)                    # transformación acumulada (para las articulaciones)

# ---------------------------------------------------------------------
#  1. Unir, orientar, escalar
# ---------------------------------------------------------------------
for o in [o for o in sc.objects if o.type == 'MESH' and any(q.lower() in o.name.lower() for q in QUITAR)]:
    print("QUITADO", o.name); bpy.data.objects.remove(o, do_unlink=True)
for a_ in list(bpy.data.actions): bpy.data.actions.remove(a_)   # animaciones del modelo original
mallas = [o for o in sc.objects if o.type == 'MESH']
for o in mallas:                          # modelos ya riggeados: se quita su esqueleto y sus formas
    if o.data.shape_keys:
        o.shape_key_clear()
    for md in list(o.modifiers):
        o.modifiers.remove(md)
    if not ORIG:
        for g in list(o.vertex_groups): o.vertex_groups.remove(g)
if CONSERVAR:                             # solo color base (el motor no usa normal ni rugosidad)
    for m in bpy.data.materials:
        if not (m.use_nodes and m.node_tree): continue
        for n in m.node_tree.nodes:
            if n.type != 'BSDF_PRINCIPLED': continue
            for ent in ("Normal", "Roughness", "Metallic", "Specular IOR Level", "Coat Normal"):
                if ent in n.inputs:
                    for l in list(n.inputs[ent].links): m.node_tree.links.remove(l)
    for img in bpy.data.images:
        if img.size[0] and max(img.size) > 1024:
            f = 1024.0 / max(img.size); img.scale(max(1, int(img.size[0] * f)), max(1, int(img.size[1] * f)))
bpy.ops.object.select_all(action='DESELECT')
for o in mallas: o.select_set(True)
vl.objects.active = mallas[0]
# primero se desemparenta (conservando la transformación de los nodos padre del
# FBX: escala, rotación) y recién después se borran los objetos que no son malla
bpy.ops.object.parent_clear(type='CLEAR_KEEP_TRANSFORM')
for o in [o for o in sc.objects if o.type != 'MESH']: bpy.data.objects.remove(o, do_unlink=True)
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
if len(mallas) > 1: bpy.ops.object.join()
cuerpo = vl.objects.active
cuerpo.name = "Cuerpo"
me = cuerpo.data
if OCULTOS:
    import bmesh as _bm
    b_ = _bm.new(); b_.from_mesh(me)
    idx_ocultos = {i for i, m in enumerate(me.materials) if m and m.name.split(".")[0] in OCULTOS}
    print("MATERIALES", [m.name if m else None for m in me.materials])
    borrar = [f for f in b_.faces if f.material_index in idx_ocultos]
    _bm.ops.delete(b_, geom=borrar, context='FACES')
    b_.to_mesh(me); b_.free()
    print("OCULTOS borradas", len(borrar), "caras de", OCULTOS)

def verts():
    return np.array([v.co[:] for v in me.vertices])

V = verts()
mn, mx = V.min(0), V.max(0)
alto = mx[2] - mn[2]
# eje lateral = el de mayor envergadura horizontal (brazos extendidos)
lateral = 0 if (mx[0] - mn[0]) >= (mx[1] - mn[1]) else 1
giro = 0.0
if lateral == 1:                      # brazos en Y → girar 90° para dejarlos en X
    giro = math.pi / 2
cuerpo.rotation_euler = (0, 0, giro)
bpy.ops.object.transform_apply(rotation=True)
M = Matrix.Rotation(giro, 4, 'Z') @ M
V = verts()
# frente: la punta del pie sobresale más del tobillo que el talón
cx0 = (V[:, 0].min() + V[:, 0].max()) / 2
suela = V[(V[:, 2] < mn[2] + 0.025 * alto) & (np.abs(V[:, 0] - cx0) < 0.15 * alto)]
tobillo = V[(V[:, 2] > mn[2] + 0.05 * alto) & (V[:, 2] < mn[2] + 0.09 * alto) & (np.abs(V[:, 0] - cx0) < 0.12 * alto)]
ty = np.median(tobillo[:, 1]) if len(tobillo) else suela[:, 1].mean()
punta_mas, punta_menos = suela[:, 1].max() - ty, ty - suela[:, 1].min()
forzar = "girar" in args[5:]
MAPA_ZONAS = {}
if "--zonas" in args:
    for l in open(args[args.index("--zonas") + 1], encoding="utf-8"):
        l = l.split("#")[0].split()
        if len(l) == 2: MAPA_ZONAS[l[0]] = l[1]
print("FRENTE talon/punta: +Y %.3f  -Y %.3f" % (punta_mas, punta_menos))
if (punta_mas > punta_menos) != forzar:   # la punta está hacia +Y → girar 180° (frente a -Y)
    cuerpo.rotation_euler = (0, 0, math.pi)
    bpy.ops.object.transform_apply(rotation=True)
    M = Matrix.Rotation(math.pi, 4, 'Z') @ M
V = verts()
mn, mx = V.min(0), V.max(0)
s = ALTURA / (mx[2] - mn[2])
cuerpo.scale = (s, s, s)
bpy.ops.object.transform_apply(scale=True)
M = Matrix.Scale(s, 4) @ M
V = verts()
mn, mx = V.min(0), V.max(0)
cx, cy = (mn[0] + mx[0]) / 2, V[V[:, 2] > mn[2] + 0.5 * ALTURA][:, 1].mean()
for v in me.vertices: v.co -= Vector((cx, cy, mn[2]))
me.update()
M = Matrix.Translation(Vector((-cx, -cy, -mn[2]))) @ M
def J(n): return (M @ juntas[n]).copy()
USAR_JUNTAS = ORIG and all(k in juntas for k in ("pelvis", "spine_01", "spine_02", "neck_01", "head", "clavicle_l",
                                                  "upperarm_l", "lowerarm_l", "hand_l", "thigh_l", "calf_l", "foot_l", "ball_l"))
H = ALTURA

# ---------------------------------------------------------------------
#  2. Reducción de polígonos
# ---------------------------------------------------------------------
n = sum(len(p.vertices) - 2 for p in me.polygons)
if n > TRIS:
    d = cuerpo.modifiers.new("dec", 'DECIMATE'); d.ratio = TRIS / n
    bpy.ops.object.modifier_apply(modifier=d.name)
bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.mesh.remove_doubles(threshold=0.0005 * H)   # vértices duplicados (costuras del modelo original)
bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.mesh.delete_loose()                          # vértices y aristas sueltos
bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.mesh.quads_convert_to_tris(); bpy.ops.object.mode_set(mode='OBJECT')
V = verts()
print("MALLA", len(me.vertices), "vertices", len(me.polygons), "triangulos")

# ---------------------------------------------------------------------
#  3. Esqueleto
# ---------------------------------------------------------------------
# pose de los brazos: la punta de la mano izquierda es el vértice de mayor x
punta = V[np.argmax(V[:, 0])]
hombroL = Vector((0.105 * H, 0.0, 0.815 * H))
dir_brazo = (Vector(punta) - hombroL).normalized()
ang_brazo = math.degrees(math.asin(max(-1, min(1, -dir_brazo.z))))   # 0 = pose T, ~45 = pose A
print("POSE brazos %.1f° bajo la horizontal" % ang_brazo)
largo_brazo = (Vector(punta) - hombroL).length
if USAR_JUNTAS:                           # hombro y dirección del brazo del esqueleto original
    hombroL = J("upperarm_l"); dir_brazo = (J("hand_l") - hombroL).normalized()
    ang_brazo = math.degrees(math.asin(max(-1, min(1, -dir_brazo.z))))
    largo_brazo = (Vector(punta) - hombroL).length
    print("POSE brazos (original) %.1f° bajo la horizontal" % ang_brazo)

if OCULTOS_BRAZO:
    b_ = bmesh.new(); b_.from_mesh(me)
    idx_b = {i for i, m in enumerate(me.materials) if m and m.name.split(".")[0] in OCULTOS_BRAZO}
    borrar = []
    for f in b_.faces:
        if f.material_index not in idx_b: continue
        c = f.calc_center_median()
        t = (Vector((abs(c.x), c.y, c.z)) - hombroL).dot(dir_brazo)
        if t < 0.70 * largo_brazo: borrar.append(f)
    bmesh.ops.delete(b_, geom=borrar, context='FACES')
    b_.to_mesh(me); b_.free()
    V = verts()
    print("OCULTOS_BRAZO borradas", len(borrar), "caras")

def espejo(v): return Vector((-v.x, v.y, v.z))
P = {}
P["Hips"]  = (Vector((0, 0, 0.53 * H)), Vector((0, 0, 0.62 * H)))
P["Spine"] = (P["Hips"][1], Vector((0, 0, 0.71 * H)))
P["Chest"] = (P["Spine"][1], Vector((0, 0, 0.80 * H)))
P["Neck"]  = (P["Chest"][1], Vector((0, 0, 0.865 * H)))
P["Head"]  = (P["Neck"][1], Vector((0, 0, 1.0 * H)))
codo = hombroL + dir_brazo * (largo_brazo * 0.42)
muneca = hombroL + dir_brazo * (largo_brazo * 0.76)
P["Shoulder.L"] = (Vector((0.025 * H, 0, 0.80 * H)), hombroL)
P["UpperArm.L"] = (hombroL, codo)
P["ForeArm.L"]  = (codo, muneca)
P["Hand.L"]     = (muneca, Vector(punta))
caderaL = Vector((0.055 * H, 0, 0.51 * H))
rodillaL = Vector((0.055 * H, -0.005 * H, 0.285 * H))
tobilloL = Vector((0.055 * H, 0.01 * H, 0.05 * H))
P["UpLeg.L"] = (caderaL, rodillaL)
P["Leg.L"]   = (rodillaL, tobilloL)
P["Foot.L"]  = (tobilloL, Vector((0.055 * H, -0.085 * H, 0.012 * H)))
for k in list(P):
    if k.endswith(".L"):
        a, b = P[k]; P[k[:-2] + ".R"] = (espejo(a), espejo(b))
if USAR_JUNTAS:                           # articulaciones en su lugar original
    P["Hips"] = (J("pelvis"), J("spine_01")); P["Spine"] = (J("spine_01"), J("spine_02"))
    P["Chest"] = (J("spine_02"), J("neck_01")); P["Neck"] = (J("neck_01"), J("head"))
    P["Head"] = (J("head"), J("head") + Vector((0, 0, 0.14 * H)))
    for L_, s_ in ((".L", "l"), (".R", "r")):
        P["Shoulder" + L_] = (J("clavicle_" + s_), J("upperarm_" + s_))
        P["UpperArm" + L_] = (J("upperarm_" + s_), J("lowerarm_" + s_))
        P["ForeArm" + L_] = (J("lowerarm_" + s_), J("hand_" + s_))
        dedo = J("middle_01_" + s_) if ("middle_01_" + s_) in juntas else J("hand_" + s_) + (J("hand_" + s_) - J("lowerarm_" + s_)) * 0.3
        P["Hand" + L_] = (J("hand_" + s_), J("hand_" + s_) + (dedo - J("hand_" + s_)) * 1.7)
        P["UpLeg" + L_] = (J("thigh_" + s_), J("calf_" + s_))
        P["Leg" + L_] = (J("calf_" + s_), J("foot_" + s_))
        P["Foot" + L_] = (J("foot_" + s_), J("ball_" + s_) + Vector((0, -0.02 * H, 0)))
PADRE = {"Spine": "Hips", "Chest": "Spine", "Neck": "Chest", "Head": "Neck",
         "Shoulder.L": "Chest", "UpperArm.L": "Shoulder.L", "ForeArm.L": "UpperArm.L", "Hand.L": "ForeArm.L",
         "UpLeg.L": "Hips", "Leg.L": "UpLeg.L", "Foot.L": "Leg.L"}
for k in list(PADRE):
    if k.endswith(".L"): PADRE[k[:-2] + ".R"] = PADRE[k][:-2] + ".R" if PADRE[k].endswith(".L") else PADRE[k]

arm_data = bpy.data.armatures.new("Esqueleto")
arm = bpy.data.objects.new("Esqueleto", arm_data)
sc.collection.objects.link(arm)
vl.objects.active = arm
bpy.ops.object.mode_set(mode='EDIT')
for nombre, (a, b) in P.items():
    eb = arm_data.edit_bones.new(nombre)
    eb.head, eb.tail, eb.roll = a, b, 0.0
for nombre, p in PADRE.items():
    arm_data.edit_bones[nombre].parent = arm_data.edit_bones[p]
    arm_data.edit_bones[nombre].use_connect = False
bpy.ops.object.mode_set(mode='OBJECT')

# ---------------------------------------------------------------------
#  4. Pesos de piel por distancia a los segmentos de hueso + suavizado
# ---------------------------------------------------------------------
nombres = list(P.keys())
A = np.array([P[k][0][:] for k in nombres]); B = np.array([P[k][1][:] for k in nombres])
V = verts()
AB = B - A
t = np.clip(np.einsum('vbk,bk->vb', V[:, None, :] - A[None], AB) / np.maximum((AB ** 2).sum(1), 1e-9), 0, 1)
Q = A[None] + t[..., None] * AB[None]
D = np.linalg.norm(V[:, None, :] - Q, axis=2)
# los hombros (clavículas) influyen poco; las manos no capturan el tronco
D[:, nombres.index("Shoulder.L")] *= 1.15; D[:, nombres.index("Shoulder.R")] *= 1.15
W = 1.0 / np.maximum(D, 0.004) ** 4
# Restricciones anatómicas: un hueso del brazo solo arrastra lo que está más allá
# del hombro (medido a lo largo del brazo), y un muslo solo lo que está por debajo
# de la cadera. Así la espalda, la capucha y el ruedo no se estiran al levantar
# los brazos o agacharse.
def rampa(x, a, b): return np.clip((x - a) / max(b - a, 1e-6), 0.0, 1.0)
for lado, sg in (("L", 1.0), ("R", -1.0)):
    h_ = np.array(P["UpperArm." + lado][0][:]); d_ = np.array(dir_brazo[:]) * np.array([sg, 1.0, 1.0])
    t_ = (V - h_) @ d_
    f_brazo = rampa(t_, -0.04 * H, 0.09 * H) * (V[:, 0] * sg > 0.02 * H)
    for b_ in ("UpperArm.", "ForeArm.", "Hand."):
        W[:, nombres.index(b_ + lado)] *= f_brazo
    c_ = np.array(P["UpLeg." + lado][0][:])
    f_pierna = rampa(c_[2] - V[:, 2], -0.01 * H, 0.06 * H) * (V[:, 0] * sg > -0.02 * H)
    for b_ in ("UpLeg.", "Leg.", "Foot."):
        W[:, nombres.index(b_ + lado)] *= f_pierna
W = np.maximum(W, 1e-12)
orden = np.argsort(-W, axis=1)
mascara = np.zeros_like(W, dtype=bool)
np.put_along_axis(mascara, orden[:, :3], True, axis=1)
W = np.where(mascara, W, 0); W /= W.sum(1, keepdims=True)
# suavizado por vecindad (Laplaciano) para evitar costuras
vecinos = [[] for _ in range(len(V))]
for e in me.edges:
    a, b = e.vertices; vecinos[a].append(b); vecinos[b].append(a)
for _ in range(8):
    W2 = W.copy()
    for i, vs in enumerate(vecinos):
        if vs: W2[i] = 0.5 * W[i] + 0.5 * W[vs].mean(0)
    W = W2
if CAPUCHA:
    idx_c = {i for i, m in enumerate(me.materials) if m and m.name.split(".")[0] in CAPUCHA}
    vc = np.array(sorted({v for p_ in me.polygons if p_.material_index in idx_c for v in p_.vertices}), dtype=int)
    if len(vc):
        jh, jn, jc = nombres.index("Head"), nombres.index("Neck"), nombres.index("Chest")
        W[vc, jc] += W[vc, jh] + 0.65 * W[vc, jn]
        W[vc, jn] *= 0.35; W[vc, jh] = 0
    print("CAPUCHA: %d vértices siguen al pecho" % len(vc))
W[W < 0.02] = 0; W /= W.sum(1, keepdims=True)
if ORIG:                                  # pesos del artista, agrupados (máx. 4 influencias)
    Wo = np.zeros_like(W)
    gi = {g.index: g.name for g in cuerpo.vertex_groups}
    for v in me.vertices:
        for e in v.groups:
            nm = gi.get(e.group)
            if nm in nombres: Wo[v.index, nombres.index(nm)] += e.weight
    sin = Wo.sum(1) < 1e-4
    Wo[sin] = W[sin]
    orden = np.argsort(-Wo, axis=1); m4 = np.zeros_like(Wo, dtype=bool)
    np.put_along_axis(m4, orden[:, :4], True, axis=1)
    Wo = np.where(m4, Wo, 0); Wo /= Wo.sum(1, keepdims=True)
    W = Wo
    for g in list(cuerpo.vertex_groups): cuerpo.vertex_groups.remove(g)
    print("PESOS originales: %d vértices sin peso usan los de distancia" % int(sin.sum()))
PESOS = args[args.index("--pesos") + 1] if "--pesos" in args else "distancia"
if PESOS == "auto":
    # Pesos automáticos de Blender (difusión de calor desde cada hueso): siguen el
    # volumen de la malla y no "arrastran" el torso o la capucha con los brazos.
    # Los vértices sin solución (piezas sueltas) toman los pesos por distancia.
    bpy.ops.object.select_all(action='DESELECT')
    cuerpo.select_set(True); arm.select_set(True); vl.objects.active = arm
    bpy.ops.object.parent_set(type='ARMATURE_AUTO')
    grupos = {g.index: g.name for g in cuerpo.vertex_groups}
    sin_peso = 0
    for v in me.vertices:
        total = sum(e.weight for e in v.groups if grupos.get(e.group) in nombres)
        if total < 1e-3:
            sin_peso += 1
            for j, nombre in enumerate(nombres):
                if W[v.index, j] > 0:
                    g = cuerpo.vertex_groups.get(nombre) or cuerpo.vertex_groups.new(name=nombre)
                    g.add([v.index], float(W[v.index, j]), 'REPLACE')
    print("PESOS automáticos; %d vértices sin solución usan los pesos por distancia" % sin_peso)
else:
    for j, nombre in enumerate(nombres):
        g = cuerpo.vertex_groups.new(name=nombre)
        for i in np.nonzero(W[:, j])[0]: g.add([int(i)], float(W[i, j]), 'REPLACE')
    mod = cuerpo.modifiers.new("Esqueleto", 'ARMATURE'); mod.object = arm
    cuerpo.parent = arm

# ---------------------------------------------------------------------
#  Zonas de color: por material si los hay (piel/ropa/...), si no por posición
# ---------------------------------------------------------------------
if not CONSERVAR:
    def zona_material(nombre):
        if nombre in MAPA_ZONAS: return MAPA_ZONAS[nombre]
        base = nombre.split(".")[0]
        if base in MAPA_ZONAS: return MAPA_ZONAS[base]
        n = nombre.lower()
        # piel del cuerpo que queda bajo la ropa: si asoma, que parezca tela
        if "skin_leg" in n: return "pantalon"
        if "skin_body" in n: return "ropa"
        if any(k in n for k in ("skin", "nail", "body_human", "head")): return "piel"
        if "hair" in n or "eyelash" in n or "brow" in n: return "cabello"
        if "hoodie" in n or "shirt" in n or "jacket" in n or "coat" in n: return "ropa"
        if "pant" in n or "jean" in n or "trouser" in n: return "pantalon"
        if "shoe" in n or "boot" in n or "gozmesh" in n: return "zapatos"
        if "eye" in n or "cornea" in n or "tear" in n: return "ojos"
        if "teeth" in n or "tongue" in n: return "boca"
        return None
    zonas_mat = {i: zona_material(m.name) if m else None for i, m in enumerate(me.materials)}
    por_posicion = all(z in (None, "piel", "cabello") for z in zonas_mat.values())
    ZONAS = ["piel", "ropa", "pantalon", "zapatos", "cabello", "camisa", "ojos", "boca"]
    mats = {}
    for z in ZONAS:
        m = bpy.data.materials.new("zona_" + z); m.use_nodes = True; mats[z] = m
    indices_originales = [p.material_index for p in me.polygons]   # clear() los reinicia
    me.materials.clear()
    for z in ZONAS: me.materials.append(mats[z])
    idx_z = {z: i for i, z in enumerate(ZONAS)}
    bm = bmesh.new(); bm.from_mesh(me); bm.faces.ensure_lookup_table()
    capa_mat_original = None
    for f in bm.faces:
        c = f.calc_center_median(); nrm = f.normal
        z = None
        zm = zonas_mat.get(indices_originales[f.index])
        if not por_posicion and zm: z = zm
        elif zm == "cabello": z = "cabello"
        elif c.z > 0.845 * H and (c.z > 0.955 * H or (nrm.y > 0.3 and c.z > 0.87 * H) or c.y > 0.035 * H):
            z = "cabello"                                    # coronilla, nuca y parte trasera de la cabeza
        else:
            # posición: manos, cabeza, pies, pantalón bajo el ruedo y camisa en la abertura
            ref = hombroL if c.x >= 0 else espejo(hombroL)
            d = Vector((abs(c.x), c.y, c.z)) - hombroL
            a_lo_largo = d.dot(dir_brazo)
            if c.z < 0.055 * H: z = "zapatos"
            elif c.z > 0.38 * H and abs(c.x) > 0.16 * H and a_lo_largo > largo_brazo * 0.74: z = "piel"
            elif c.z > 0.845 * H: z = "piel"
            elif c.z < 0.22 * H: z = "pantalon"
            elif abs(c.x) < 0.065 * H and 0.55 * H < c.z < 0.80 * H and nrm.y < -0.6: z = "camisa"
            else: z = "ropa"
        f.material_index = idx_z[z or "ropa"]
    # piel tapada por la ropa (cuerpo completo bajo la polera o el short): si asoma
    # entre polígonos reducidos, debe verse del color de la prenda que la cubre
    if MAPA_ZONAS:
        cajas = {}
        for f in bm.faces:
            z_ = ZONAS[f.material_index]
            if z_ in ("ropa", "pantalon"):
                c = f.calc_center_median()
                a, b = cajas.get(z_, ((1e9, 1e9), (-1e9, -1e9)))
                cajas[z_] = ((min(a[0], abs(c.x)), min(a[1], c.z)), (max(b[0], abs(c.x)), max(b[1], c.z)))
        for f in bm.faces:
            if ZONAS[f.material_index] != "piel": continue
            c = f.calc_center_median()
            for z_, (a, b) in cajas.items():
                if abs(c.x) <= b[0] * 0.95 and a[1] + 0.02 * H < c.z < b[1] - 0.02 * H:
                    f.material_index = idx_z[z_]; break
    from collections import Counter as _C
    print("ZONAS_MAT", zonas_mat, "por_posicion", por_posicion)
    print("CARAS_POR_ZONA", _C(ZONAS[f.material_index] for f in bm.faces))
    bm.to_mesh(me); bm.free()

    def aplicar_variante(colores):
        for z, m in mats.items():
            c = colores.get(z) or {"ojos": (0.05, 0.04, 0.04), "boca": (0.55, 0.25, 0.25)}.get(z, (0.6, 0.6, 0.6))
            bsdf = m.node_tree.nodes.get("Principled BSDF")
            bsdf.inputs["Base Color"].default_value = (*c, 1)
            bsdf.inputs["Roughness"].default_value = 0.8
            m.diffuse_color = (*c, 1)

else:
    # se conservan los materiales y texturas originales del modelo
    def aplicar_variante(colores):
        pass

# ---------------------------------------------------------------------
#  5. Animaciones (rotaciones en el espacio del esqueleto → locales)
# ---------------------------------------------------------------------
def rot(eje, grados): return Quaternion(Vector(eje), math.radians(grados))
X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)
reposo_local = {b.name: b.matrix_local.to_3x3() for b in arm_data.bones}
# brazos abajo (desde la pose T/A detectada hasta ~78° bajo la horizontal)
BAJAR = 68.0 - ang_brazo

# Con articulaciones originales el brazo puede venir inclinado hacia atrás y el codo
# doblado: se alinea primero a una postura neutra recta (brazo en el plano frontal,
# antebrazo y mano siguiendo al brazo) para que los clips den la misma pose.
ALINEA = {}
if USAR_JUNTAS:
    for L_ in (".L", ".R"):
        d_ = {k: (P[k + L_][1] - P[k + L_][0]).normalized() for k in ("UpperArm", "ForeArm", "Hand")}
        plano = Vector((d_["UpperArm"].x, 0, d_["UpperArm"].z)).normalized()
        ALINEA["UpperArm" + L_] = d_["UpperArm"].rotation_difference(plano)
        ALINEA["ForeArm" + L_] = d_["ForeArm"].rotation_difference(d_["UpperArm"])
        ALINEA["Hand" + L_] = d_["Hand"].rotation_difference(d_["ForeArm"])

def pose(dic, cadera=(0, 0, 0)):
    """dic: hueso → cuaternión en espacio del esqueleto (relativo al reposo)."""
    for pb in arm.pose.bones:
        q = dic.get(pb.name, Quaternion())
        if pb.name in ALINEA: q = q @ ALINEA[pb.name]
        R = reposo_local[pb.name]
        pb.rotation_mode = 'QUATERNION'
        pb.rotation_quaternion = (R.inverted() @ q.to_matrix() @ R).to_quaternion()
        pb.location = (0, 0, 0)
    pb = arm.pose.bones["Hips"]
    pb.location = reposo_local["Hips"].inverted() @ Vector(cadera)

def brazos(swingL=0, swingR=0, codoL=10, codoR=10, abd=0):
    # el descenso del brazo se reparte entre la clavícula (25 %) y el brazo (75 %):
    # el hombro no colapsa como cuando gira solo el brazo
    b = BAJAR - abd
    return {"Shoulder.L": rot(Y, 0.25 * b), "Shoulder.R": rot(Y, -0.25 * b),
            "UpperArm.L": rot(X, -swingL) @ rot(Y, 0.75 * b), "UpperArm.R": rot(X, -swingR) @ rot(Y, -0.75 * b),
            "ForeArm.L": rot(Z, -codoL), "ForeArm.R": rot(Z, codoR)}

def piernas(musloL, rodL, pieL, musloR, rodR, pieR):
    return {"UpLeg.L": rot(X, -musloL), "Leg.L": rot(X, rodL), "Foot.L": rot(X, -pieL),
            "UpLeg.R": rot(X, -musloR), "Leg.R": rot(X, rodR), "Foot.R": rot(X, -pieR)}

def clave(frame, dic, cadera=(0, 0, 0)):
    sc.frame_set(frame)
    pose(dic, cadera)
    for pb in arm.pose.bones:
        pb.keyframe_insert("rotation_quaternion", frame=frame)
        if pb.name == "Hips": pb.keyframe_insert("location", frame=frame)

arm.animation_data_create()
def nueva_accion(nombre):
    act = bpy.data.actions.new(nombre)
    act.use_fake_user = True
    arm.animation_data.action = act
    return act

Lt = (P["UpLeg.L"][0] - P["UpLeg.L"][1]).length
Ls = (P["Leg.L"][0] - P["Leg.L"][1]).length
def baja_cadera(muslo, rodilla):
    """cuánto baja la cadera con el muslo adelantado 'muslo' y la rodilla flexionada."""
    a = math.radians(muslo); b = math.radians(muslo - rodilla)
    return (Lt + Ls) - (Lt * math.cos(a) + Ls * math.cos(b))

# --- reposo: respiración y leve balanceo (2 s) ---
nueva_accion("reposo")
for f in range(0, 61, 10):
    u = 2 * math.pi * f / 60
    d = {"Spine": rot(X, 1.5 * math.sin(u)), "Chest": rot(X, 1.0 * math.sin(u)), "Head": rot(Z, 3 * math.sin(u * 0.5))}
    d.update(brazos(2 * math.sin(u), 2 * math.sin(u), 12, 12))
    clave(f, d, (0.005 * H * math.sin(u * 0.5), 0, 0))

# --- caminar: ciclo de 1 s ---
nueva_accion("caminar")
for f in range(0, 31, 3):
    u = 2 * math.pi * f / 30
    sL, sR = math.sin(u), -math.sin(u)
    rL = 8 + 45 * max(0, math.cos(u)); rR = 8 + 45 * max(0, -math.cos(u))
    d = piernas(26 * sL, rL, 6 * sL - 0.3 * rL + 8, 26 * sR, rR, 6 * sR - 0.3 * rR + 8)
    d.update(brazos(-20 * sL, -20 * sR, 15 + 8 * max(0, -sL), 15 + 8 * max(0, sL)))
    d["Spine"] = rot(Z, 4 * math.sin(u)) @ rot(X, 3)
    d["Hips"] = rot(Z, -5 * math.sin(u))
    clave(f, d, (0, 0, -0.012 * H + 0.012 * H * abs(math.cos(u))))

# --- correr: ciclo de 0,66 s ---
nueva_accion("correr")
for f in range(0, 21, 2):
    u = 2 * math.pi * f / 20
    sL, sR = math.sin(u), -math.sin(u)
    rL = 20 + 85 * max(0, math.cos(u)); rR = 20 + 85 * max(0, -math.cos(u))
    d = piernas(42 * sL + 8, rL, 10 * sL, 42 * sR + 8, rR, 10 * sR)
    d.update(brazos(-38 * sL, -38 * sR, 85, 85, abd=8))
    d["Spine"] = rot(X, 12) @ rot(Z, 6 * math.sin(u))
    clave(f, d, (0, 0, -0.03 * H + 0.03 * H * abs(math.sin(u))))

# --- sentadilla (agacharse): de pie → agachado y se mantiene ---
nueva_accion("sentadilla")
for f, k in ((0, 0.0), (12, 1.0), (30, 1.0)):
    muslo, rod = 100 * k, 140 * k
    d = piernas(muslo, rod, 40 * k, muslo, rod, 40 * k)
    d["Spine"] = rot(X, 30 * k)
    clave(f, d, (0, -0.06 * H * k, -baja_cadera(muslo, rod) * 0.93))

# --- cubrirse: tronco inclinado, cabeza baja y manos sobre la nuca ---
nueva_accion("cubrirse")
for f, k in ((0, 0.0), (12, 1.0), (30, 1.0)):
    d = {"Spine": rot(X, 28 * k), "Chest": rot(X, 14 * k), "Neck": rot(X, 15 * k), "Head": rot(X, 20 * k)}
    # manos sobre la nuca: la clavícula se eleva y adelanta con el brazo (ritmo
    # escapulohumeral), así la tela del hombro no se estira detrás de la cabeza
    BC = BAJAR + 8.0
    d.update({"Shoulder.L": rot(Z, -14 * k) @ rot(Y, -16 * k), "Shoulder.R": rot(Z, 14 * k) @ rot(Y, 16 * k),
              "UpperArm.L": rot(Z, 26 * k) @ rot(X, -122 * k) @ rot(Y, BC),
              "UpperArm.R": rot(Z, -26 * k) @ rot(X, -122 * k) @ rot(Y, -BC),
              "ForeArm.L": rot(Z, -(10 + 128 * k)), "ForeArm.R": rot(Z, 10 + 128 * k)})
    clave(f, d)

# --- saltar: impulso, vuelo con rodillas recogidas y aterrizaje (0,8 s) ---
nueva_accion("saltar")
for f, (mu, ro, br, cad) in ((0, (0, 5, 0, 0)), (5, (35, 60, -25, -0.08)), (9, (5, 8, 60, 0.0)),
                             (14, (50, 95, 40, 0.0)), (19, (25, 40, 20, 0.0)), (22, (40, 70, -10, -0.07)), (24, (0, 5, 0, 0))):
    d = piernas(mu, ro, mu * 0.2, mu * 0.85, ro * 0.9, mu * 0.2)
    d.update(brazos(br, br, 25, 25))
    d["Spine"] = rot(X, 0.25 * mu)
    clave(f, d, (0, 0, cad * H))

# --- caer: tropieza, se arrodilla apoyando las manos y se incorpora (1,6 s) ---
nueva_accion("caer")
for f, k in ((0, 0.0), (8, 0.7), (14, 1.0), (34, 1.0), (48, 0.0)):
    d = piernas(85 * k, 125 * k, 30 * k, 60 * k, 115 * k, 20 * k)
    d.update(brazos(70 * k, 75 * k, 15, 15))
    d["Spine"] = rot(X, 45 * k); d["Chest"] = rot(X, 15 * k); d["Head"] = rot(X, -15 * k)
    clave(f, d, (0, -0.1 * H * k, -0.33 * H * k))

# --- saludar (gesto): brazo derecho en alto agitando el antebrazo (2 s) ---
nueva_accion("saludar")
for f in range(0, 61, 5):
    u = 2 * math.pi * f / 20                      # tres vaivenes
    k = min(1.0, f / 10.0, (60 - f) / 10.0)       # sube y baja el brazo al inicio y al final
    d = brazos(0, 0, 12, 12)
    d["Shoulder.R"] = rot(Y, 0)
    d["UpperArm.R"] = rot(X, -15 * k) @ rot(Y, -(BAJAR * (1 - k)) + 35 * k)
    d["ForeArm.R"] = rot(Y, (95 + 22 * math.sin(u)) * k)
    d["Spine"] = rot(Z, -4 * k); d["Head"] = rot(Z, 6 * k)
    clave(f, d)

# deja todas las acciones en pistas NLA (el exportador las toma como clips)
for act in bpy.data.actions:
    pista = arm.animation_data.nla_tracks.new(); pista.name = act.name
    pista.strips.new(act.name, 0, act)
arm.animation_data.action = None
sc.frame_set(0)
pose({})

# ---------------------------------------------------------------------
#  6. Exportar variantes
# ---------------------------------------------------------------------
def color(t): return tuple(float(x) for x in t.split(","))
for linea in open(archivo_var, encoding="utf-8"):
    linea = linea.strip()
    if not linea or linea.startswith("#"): continue
    partes = linea.split()
    nombre, colores = partes[0], {}
    for p in partes[1:]:
        k, v = p.split("="); colores[k] = color(v)
    aplicar_variante(colores)
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True); cuerpo.select_set(True); vl.objects.active = arm
    bpy.ops.export_scene.gltf(filepath=os.path.join(salida, nombre + ".glb"), export_format='GLB',
                              use_selection=True, export_yup=True, export_animations=True,
                              export_animation_mode='NLA_TRACKS', export_skins=True,
                              export_def_bones=False, export_apply=False)
    print("VARIANTE", nombre)
