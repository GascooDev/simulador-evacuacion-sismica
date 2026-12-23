# =====================================================================
#  preparar_animal.py — Une en un GLB un animal riggeado (FBX) con sus
#  animaciones (un FBX por clip), le asigna la textura base y reduce las
#  imágenes. Pensado para paquetes tipo "Dogs Pack" (malla + carpeta de
#  animaciones con el mismo esqueleto).
#
#  Uso:
#   blender -b -P preparar_animal.py -- <malla.fbx> <salida.glb> <textura_base.png>
#           nombre=animacion.fbx [nombre=animacion.fbx ...] [--lado 1024]
#
#  Los nombres de clip que reconoce el motor: reposo, caminar, correr (y
#  cualquier otro, p. ej. jugar, que se puede reproducir por nombre).
# =====================================================================
import bpy, sys, os

args = sys.argv[sys.argv.index("--") + 1:]
malla, salida, textura = args[0], args[1], args[2]
lado = int(args[args.index("--lado") + 1]) if "--lado" in args else 1024
clips = [a.split("=", 1) for a in args[3:] if "=" in a]

bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.render.fps = 30
bpy.ops.import_scene.fbx(filepath=malla)
arm = [o for o in sc.objects if o.type == 'ARMATURE'][0]
for a in list(bpy.data.actions): bpy.data.actions.remove(a)

# ---- animaciones: se importa cada FBX, se toma su acción y se borra el resto ----
acciones = []
for nombre, ruta in clips:
    antes = set(sc.objects)
    bpy.ops.import_scene.fbx(filepath=ruta)
    nuevos = [o for o in sc.objects if o not in antes]
    act = None
    for o in nuevos:
        if o.animation_data and o.animation_data.action: act = o.animation_data.action
    for o in nuevos: bpy.data.objects.remove(o, do_unlink=True)
    if act is None:
        print("SIN_ACCION", ruta); continue
    act.name = nombre; act.use_fake_user = True
    acciones.append(act)
    print("CLIP", nombre, tuple(act.frame_range))

arm.animation_data_create()
for t in list(arm.animation_data.nla_tracks): arm.animation_data.nla_tracks.remove(t)
arm.animation_data.action = None
for act in acciones:
    pista = arm.animation_data.nla_tracks.new(); pista.name = act.name
    tira = pista.strips.new(act.name, int(act.frame_range[0]), act)
    if hasattr(tira, "action_slot") and len(getattr(act, "slots", [])): tira.action_slot = act.slots[0]

# ---- material: color base (con alfa para el material transparente: pestañas, pelo) ----
img = bpy.data.images.load(textura)
if max(img.size) > lado:
    f = lado / max(img.size); img.scale(int(img.size[0] * f), int(img.size[1] * f))
for m in bpy.data.materials:
    m.use_nodes = True
    nt = m.node_tree
    for n in list(nt.nodes): nt.nodes.remove(n)
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    tex = nt.nodes.new("ShaderNodeTexImage"); tex.image = img
    nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    if "transparent" in m.name.lower():
        nt.links.new(tex.outputs["Alpha"], bsdf.inputs["Alpha"])
        if hasattr(m, "blend_method"): m.blend_method = 'BLEND'
    bsdf.inputs["Roughness"].default_value = 0.85
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])

bpy.ops.export_scene.gltf(filepath=salida, export_format='GLB', export_animations=True,
                          export_animation_mode='NLA_TRACKS', export_image_format='AUTO',
                          )   # AUTO: PNG, conserva el alfa
print("EXPORTADO", salida, [a.name for a in acciones])
