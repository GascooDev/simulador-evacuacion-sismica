# =====================================================================
#  preparar_mixamo.py — Personaje con esqueleto de Mixamo para el simulador
#  Uso:
#   blender -b -P preparar_mixamo.py -- <carpeta_glb> <textura.png> <salida.glb> [tris]
#
#  <carpeta_glb> contiene T-Pose.glb y un GLB por animación (Breathing Idle,
#  Walking, Running, Sitting...), todos con el mismo esqueleto mixamorig.
#  · Une las animaciones en un solo GLB (reposo, caminar, correr, sentado)
#  · Asigna la textura de color (reducida a 1024 px) al material
#  · Reduce la malla conservando los pesos de piel
#  · Crea sobre el mismo esqueleto las animaciones del simulacro que el
#    paquete no trae: sentadilla, cubrirse (manos en la nuca), saltar y caer
# =====================================================================
import bpy, sys, os, math
from mathutils import Vector, Quaternion

args = sys.argv[sys.argv.index("--") + 1:]
carpeta, textura, salida = args[0], args[1], args[2]
TRIS = int(args[3]) if len(args) > 3 else 16000
FPS = 30
CLIPS = {"Breathing Idle": "reposo", "Walking": "caminar", "Running": "correr", "Sitting": "sentado"}

bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.render.fps = FPS
vl = bpy.context.view_layer

# ---- modelo base (pose T) ----
bpy.ops.import_scene.gltf(filepath=os.path.join(carpeta, "T-Pose.glb"))
arm = next(o for o in sc.objects if o.type == 'ARMATURE')
cuerpo = next(o for o in sc.objects if o.type == 'MESH' and o.parent == arm)
for o in [o for o in sc.objects if o not in (arm, cuerpo)]: bpy.data.objects.remove(o, do_unlink=True)
for a in list(bpy.data.actions): bpy.data.actions.remove(a)
arm.name, cuerpo.name = "Esqueleto", "Cuerpo"

# ---- animaciones del paquete: se importan y se conservan solo las acciones ----
acciones = {}
for archivo, nombre in CLIPS.items():
    ruta = os.path.join(carpeta, archivo + ".glb")
    if not os.path.exists(ruta): continue
    antes = set(bpy.data.objects); antes_act = set(bpy.data.actions)
    bpy.ops.import_scene.gltf(filepath=ruta)
    nuevas = [a for a in bpy.data.actions if a not in antes_act]
    for o in [o for o in bpy.data.objects if o not in antes]: bpy.data.objects.remove(o, do_unlink=True)
    if nuevas:
        act = nuevas[0]; act.name = nombre; act.use_fake_user = True
        acciones[nombre] = act
        print("CLIP", nombre, "<-", archivo, act.frame_range[:])

# ---- textura de color ----
img = bpy.data.images.load(textura)
if max(img.size) > 1024:
    f = 1024.0 / max(img.size); img.scale(int(img.size[0] * f), int(img.size[1] * f))
for m in cuerpo.data.materials:
    m.use_nodes = True
    nt = m.node_tree
    bsdf = next((n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED'), None) or nt.nodes.new('ShaderNodeBsdfPrincipled')
    tex = nt.nodes.new('ShaderNodeTexImage'); tex.image = img
    nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.8
    bsdf.inputs["Metallic"].default_value = 0.0

# ---- reducción de polígonos (antes del modificador de esqueleto, conserva los pesos) ----
n = len(cuerpo.data.polygons)
if n > TRIS:
    vl.objects.active = cuerpo
    d = cuerpo.modifiers.new("dec", 'DECIMATE'); d.ratio = TRIS / n
    while cuerpo.modifiers[0] != d: bpy.ops.object.modifier_move_up(modifier=d.name)
    bpy.ops.object.modifier_apply(modifier=d.name)
print("MALLA", len(cuerpo.data.polygons), "caras")

# ---------------------------------------------------------------------
#  Animaciones del simulacro (rotaciones en el espacio del esqueleto)
# ---------------------------------------------------------------------
MAPA = {"Hips": "mixamorig:Hips", "Spine": "mixamorig:Spine", "Chest": "mixamorig:Spine2",
        "Neck": "mixamorig:Neck", "Head": "mixamorig:Head",
        "UpperArm.L": "mixamorig:LeftArm", "ForeArm.L": "mixamorig:LeftForeArm",
        "UpperArm.R": "mixamorig:RightArm", "ForeArm.R": "mixamorig:RightForeArm",
        "UpLeg.L": "mixamorig:LeftUpLeg", "Leg.L": "mixamorig:LeftLeg", "Foot.L": "mixamorig:LeftFoot",
        "UpLeg.R": "mixamorig:RightUpLeg", "Leg.R": "mixamorig:RightLeg", "Foot.R": "mixamorig:RightFoot"}
B = arm.data.bones
reposo_local = {b.name: b.matrix_local.to_3x3() for b in B}
# Base del esqueleto deducida de los huesos (los rigs de Mixamo importados son
# Y-arriba en su propio espacio): las animaciones se escriben con la convención
# X = izquierda del personaje, Y = hacia atrás, Z = arriba y se pasan a esa base.
cabeza = B["mixamorig:HeadTop_End"].head_local if "mixamorig:HeadTop_End" in B else B["mixamorig:Head"].tail_local
cad0 = B["mixamorig:Hips"].head_local
arriba = (cabeza - cad0).normalized()
izq = (B["mixamorig:LeftArm"].head_local - B["mixamorig:RightArm"].head_local)
izq = (izq - arriba * izq.dot(arriba)).normalized()
atras = izq.cross(arriba).normalized()                      # X × Z = -Y  →  atrás
dedo = B["mixamorig:LeftToeBase"].head_local - B["mixamorig:LeftFoot"].head_local
if dedo.dot(atras) > 0: atras = -atras                      # la punta del pie va hacia adelante
from mathutils import Matrix
C = Matrix((izq, atras, arriba)).transposed()               # convención → espacio del esqueleto
pie = min((B[n].head_local - cad0).dot(arriba) for n in ("mixamorig:LeftToeBase", "mixamorig:LeftFoot"))
H = (cabeza - cad0).dot(arriba) - pie                       # altura en unidades del esqueleto
hombro, mano = B["mixamorig:LeftArm"].head_local, B["mixamorig:LeftHand"].head_local
dir_brazo = (mano - hombro).normalized()
ang_brazo = math.degrees(math.asin(max(-1, min(1, -dir_brazo.dot(arriba)))))
BAJAR = 76.0 - ang_brazo
Lt = (B["mixamorig:LeftUpLeg"].head_local - B["mixamorig:LeftLeg"].head_local).length
Ls = (B["mixamorig:LeftLeg"].head_local - B["mixamorig:LeftFoot"].head_local).length
print("ESQUELETO altura %.1f, brazos %.1f° bajo la horizontal, arriba %s, atrás %s" % (H, ang_brazo, tuple(round(x, 2) for x in arriba), tuple(round(x, 2) for x in atras)))

def rot(eje, grados): return Quaternion(C @ Vector(eje), math.radians(grados))
X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)

# cadera del clip de reposo: en Mixamo las animaciones ubican la cadera respecto
# del piso, no de la pose de enlace; los clips nuevos parten de esa misma altura
arm.animation_data_create()
CADERA_BASE = Vector((0, 0, 0))
if "reposo" in acciones:
    arm.animation_data.action = acciones["reposo"]
    if hasattr(arm.animation_data, "action_slot") and len(acciones["reposo"].slots):
        arm.animation_data.action_slot = acciones["reposo"].slots[0]
    sc.frame_set(int(acciones["reposo"].frame_range[0]))
    vl.update()
    CADERA_BASE = arm.pose.bones["mixamorig:Hips"].location.copy()
    arm.animation_data.action = None
print("CADERA_BASE", tuple(round(x, 2) for x in CADERA_BASE))

def pose(dic, cadera=(0, 0, 0)):
    for pb in arm.pose.bones:
        pb.rotation_mode = 'QUATERNION'
        pb.rotation_quaternion = (1, 0, 0, 0); pb.location = (0, 0, 0)
    for clave_, q in dic.items():
        pb = arm.pose.bones.get(MAPA.get(clave_, clave_))
        if not pb: continue
        R = reposo_local[pb.name]
        pb.rotation_quaternion = (R.inverted() @ q.to_matrix() @ R).to_quaternion()
    pb = arm.pose.bones["mixamorig:Hips"]
    pb.location = CADERA_BASE + reposo_local[pb.name].inverted() @ (C @ Vector(cadera))

def clave(frame, dic, cadera=(0, 0, 0)):
    sc.frame_set(frame)
    pose(dic, cadera)
    for pb in arm.pose.bones:
        pb.keyframe_insert("rotation_quaternion", frame=frame)
        if pb.name == "mixamorig:Hips": pb.keyframe_insert("location", frame=frame)

def brazos(swingL=0, swingR=0, codoL=10, codoR=10):
    return {"UpperArm.L": rot(X, -swingL) @ rot(Y, BAJAR), "UpperArm.R": rot(X, -swingR) @ rot(Y, -BAJAR),
            "ForeArm.L": rot(Z, -codoL), "ForeArm.R": rot(Z, codoR)}

def piernas(musloL, rodL, pieL, musloR, rodR, pieR):
    return {"UpLeg.L": rot(X, -musloL), "Leg.L": rot(X, rodL), "Foot.L": rot(X, -pieL),
            "UpLeg.R": rot(X, -musloR), "Leg.R": rot(X, rodR), "Foot.R": rot(X, -pieR)}

def baja_cadera(muslo, rodilla):
    a = math.radians(muslo); b = math.radians(muslo - rodilla)
    return (Lt + Ls) - (Lt * math.cos(a) + Ls * math.cos(b))

arm.animation_data_create()
def nueva_accion(nombre):
    act = bpy.data.actions.new(nombre); act.use_fake_user = True
    arm.animation_data.action = act
    acciones[nombre] = act

nueva_accion("sentadilla")
for f, k in ((0, 0.0), (12, 1.0), (30, 1.0)):
    muslo, rod = 100 * k, 140 * k
    d = piernas(muslo, rod, 40 * k, muslo, rod, 40 * k)
    d["Spine"] = rot(X, 30 * k)
    clave(f, d, (0, -0.06 * H * k, -baja_cadera(muslo, rod) * 0.93))

nueva_accion("cubrirse")
for f, k in ((0, 0.0), (12, 1.0), (30, 1.0)):
    d = {"Spine": rot(X, 22 * k), "Chest": rot(X, 14 * k), "Neck": rot(X, 15 * k), "Head": rot(X, 20 * k)}
    d.update({"UpperArm.L": rot(Z, 30 * k) @ rot(X, -150 * k) @ rot(Y, BAJAR),
              "UpperArm.R": rot(Z, -30 * k) @ rot(X, -150 * k) @ rot(Y, -BAJAR),
              "ForeArm.L": rot(Z, -(10 + 125 * k)), "ForeArm.R": rot(Z, 10 + 125 * k)})
    clave(f, d)

nueva_accion("saltar")
for f, (mu, ro, br, cad) in ((0, (0, 5, 0, 0)), (5, (35, 60, -25, -0.08)), (9, (5, 8, 60, 0.0)),
                             (14, (50, 95, 40, 0.0)), (19, (25, 40, 20, 0.0)), (22, (40, 70, -10, -0.07)), (24, (0, 5, 0, 0))):
    d = piernas(mu, ro, mu * 0.2, mu * 0.85, ro * 0.9, mu * 0.2)
    d.update(brazos(br, br, 25, 25))
    d["Spine"] = rot(X, 0.25 * mu)
    clave(f, d, (0, 0, cad * H))

nueva_accion("caer")
for f, k in ((0, 0.0), (8, 0.7), (14, 1.0), (34, 1.0), (48, 0.0)):
    d = piernas(85 * k, 125 * k, 30 * k, 60 * k, 115 * k, 20 * k)
    d.update(brazos(70 * k, 75 * k, 15, 15))
    d["Spine"] = rot(X, 45 * k); d["Chest"] = rot(X, 15 * k); d["Head"] = rot(X, -15 * k)
    clave(f, d, (0, -0.1 * H * k, -0.33 * H * k))

# ---- pistas NLA (el exportador toma cada pista como un clip) ----
arm.animation_data.action = None
for nombre, act in acciones.items():
    pista = arm.animation_data.nla_tracks.new(); pista.name = nombre
    tira = pista.strips.new(nombre, int(act.frame_range[0]), act)
    if hasattr(tira, "action_slot") and getattr(act, "slots", None) and len(act.slots):
        tira.action_slot = act.slots[0]
sc.frame_set(0)
pose({})

bpy.ops.object.select_all(action='DESELECT')
arm.select_set(True); cuerpo.select_set(True); vl.objects.active = arm
os.makedirs(os.path.dirname(os.path.abspath(salida)), exist_ok=True)
bpy.ops.export_scene.gltf(filepath=salida, export_format='GLB', use_selection=True, export_yup=True,
                          export_animations=True, export_animation_mode='NLA_TRACKS', export_skins=True,
                          export_image_format='JPEG', export_jpeg_quality=85, export_apply=False)
print("EXPORTADO", salida, sorted(acciones))
