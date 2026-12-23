# =====================================================================
#  reducir_glb.py — Reduce las texturas de un GLB animado (personajes,
#  animales) sin tocar su esqueleto ni sus animaciones.
#  Uso: blender -b -P reducir_glb.py -- <entrada.glb> <salida.glb> [lado_max]
#                                       [--quitar malla1,malla2]   (p. ej. accesorios)
# =====================================================================
import bpy, sys, os
args = sys.argv[sys.argv.index("--") + 1:]
entrada, salida = args[0], args[1]
lado = int(args[2]) if len(args) > 2 and not args[2].startswith("--") else 1024
QUITAR = args[args.index("--quitar") + 1].split(",") if "--quitar" in args else []
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=entrada)
for o in list(bpy.context.scene.objects):
    if o.type == 'MESH' and o.name.split(".")[0] in QUITAR:
        print("QUITADA", o.name); bpy.data.objects.remove(o, do_unlink=True)
for img in bpy.data.images:
    if img.size[0] and max(img.size) > lado:
        f = lado / max(img.size); img.scale(max(1, int(img.size[0] * f)), max(1, int(img.size[1] * f)))
arm = [o for o in bpy.context.scene.objects if o.type == 'ARMATURE']
if arm and arm[0].animation_data:
    a = arm[0]
    for t in list(a.animation_data.nla_tracks): a.animation_data.nla_tracks.remove(t)
    a.animation_data.action = None
    for act in bpy.data.actions:
        pista = a.animation_data.nla_tracks.new(); pista.name = act.name
        tira = pista.strips.new(act.name, int(act.frame_range[0]), act)
        if hasattr(tira, "action_slot") and len(getattr(act, "slots", [])): tira.action_slot = act.slots[0]
bpy.ops.export_scene.gltf(filepath=salida, export_format='GLB', export_animations=True,
                          export_animation_mode='NLA_TRACKS', export_image_format='JPEG', export_jpeg_quality=85)
print("REDUCIDO", salida, [a.name for a in bpy.data.actions])
