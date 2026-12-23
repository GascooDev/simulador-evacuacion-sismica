# Uso: blender -b -P vista_pose_cerca.py -- <personaje.glb> <salida.png> [clip] [fotograma]
# Primer plano de una pose desde tres ángulos (frente, perfil y espalda) para revisar la deformación.
import bpy, sys, mathutils
args = sys.argv[sys.argv.index("--") + 1:]
glb, salida = args[0], args[1]
clip = args[2] if len(args) > 2 else "cubrirse"
frame = int(args[3]) if len(args) > 3 else 25
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=glb)
sc = bpy.context.scene
arm = [o for o in sc.objects if o.type == 'ARMATURE'][0]
arm.animation_data_create()
for t in list(arm.animation_data.nla_tracks): arm.animation_data.nla_tracks.remove(t)
capas = [a for a in bpy.data.actions if a.name.startswith(clip)]
act = capas[0]
arm.animation_data.action = act
if hasattr(arm.animation_data, "action_slot") and act.slots: arm.animation_data.action_slot = act.slots[0]
sc.frame_set(frame)
sc.render.engine = 'BLENDER_WORKBENCH'
sc.display.shading.light = 'STUDIO'; sc.display.shading.color_type = 'TEXTURE'
sc.render.resolution_x, sc.render.resolution_y = 500, 600
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); sc.collection.objects.link(cam); sc.camera = cam
dg = bpy.context.evaluated_depsgraph_get()
pts = [o.matrix_world @ v.co for o in sc.objects if o.type == 'MESH' for v in o.evaluated_get(dg).to_mesh().vertices]
c = sum(pts, mathutils.Vector()) / len(pts)
import os
base, ext = os.path.splitext(salida)
for k, d in enumerate([(0, -2.2, 0.3), (2.2, 0, 0.3), (0, 2.2, 0.3)]):
    cam.location = c + mathutils.Vector(d)
    cam.rotation_euler = (c - cam.location).to_track_quat('-Z', 'Y').to_euler()
    sc.render.filepath = "%s_%d%s" % (base, k, ext)
    bpy.ops.render.render(write_still=True)
