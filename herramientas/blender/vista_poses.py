# Uso: blender -b -P vista_poses.py -- <personaje.glb> <prefijo_png>
# Renderiza un fotograma representativo de cada animación (verificación del rig).
import bpy, sys, math, mathutils
args = sys.argv[sys.argv.index("--") + 1:]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=args[0])
sc = bpy.context.scene
arm = [o for o in sc.objects if o.type == 'ARMATURE'][0]
sc.render.engine = 'BLENDER_WORKBENCH'
sc.display.shading.light = 'STUDIO'; sc.display.shading.color_type = 'MATERIAL'
sc.render.resolution_x, sc.render.resolution_y = 420, 560
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); sc.collection.objects.link(cam); sc.camera = cam
cam.location = (2.4, -3.2, 1.3); cam.rotation_euler = (mathutils.Vector((0, 0, 0.85)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
fotos = {"reposo": 10, "caminar": 8, "correr": 5, "sentadilla": 25, "cubrirse": 25, "saltar": 14, "caer": 20}
arm.animation_data_create()
for t in list(arm.animation_data.nla_tracks): arm.animation_data.nla_tracks.remove(t)
for act in bpy.data.actions:
    base = act.name.split("_")[0].split(".")[0]
    clave = next((k for k in fotos if act.name.startswith(k)), None)
    if not clave: continue
    arm.animation_data.action = act
    if hasattr(arm.animation_data, "action_slot") and act.slots: arm.animation_data.action_slot = act.slots[0]
    sc.frame_set(fotos[clave])
    sc.render.filepath = "%s_%s.png" % (args[1], clave)
    bpy.ops.render.render(write_still=True)
    print("POSE", act.name)
