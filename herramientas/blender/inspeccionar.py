# Uso: blender -b -P inspeccionar.py -- <modelo> <salida.png>
# Importa un modelo (obj/fbx/glb/blend), imprime estadísticas y guarda una vista previa.
import bpy, sys, math, mathutils, os
args = sys.argv[sys.argv.index("--") + 1:]
ruta, salida = args[0], args[1]
bpy.ops.wm.read_factory_settings(use_empty=True)
ext = os.path.splitext(ruta)[1].lower()
if ext == ".obj": bpy.ops.wm.obj_import(filepath=ruta)
elif ext == ".fbx": bpy.ops.import_scene.fbx(filepath=ruta)
elif ext in (".glb", ".gltf"): bpy.ops.import_scene.gltf(filepath=ruta)
elif ext == ".blend":
    bpy.ops.wm.open_mainfile(filepath=ruta)
mallas = [o for o in bpy.context.scene.objects if o.type == 'MESH']
tris = 0
mn = mathutils.Vector((1e9,)*3); mx = mathutils.Vector((-1e9,)*3)
dg = bpy.context.evaluated_depsgraph_get()
for o in mallas:
    m = o.evaluated_get(dg).to_mesh()
    tris += sum(len(p.vertices) - 2 for p in m.polygons)
    for v in m.vertices:
        w = o.matrix_world @ v.co
        mn = mathutils.Vector(map(min, mn, w)); mx = mathutils.Vector(map(max, mx, w))
    o.evaluated_get(dg).to_mesh_clear()
print("RESUMEN objetos=%d mallas=%d triangulos=%d" % (len(bpy.context.scene.objects), len(mallas), tris))
print("RESUMEN caja min=%s max=%s tam=%s" % (tuple(round(x,3) for x in mn), tuple(round(x,3) for x in mx), tuple(round(x,3) for x in (mx-mn))))
arm = [o for o in bpy.context.scene.objects if o.type == 'ARMATURE']
print("RESUMEN armaduras=%d huesos=%s acciones=%s" % (len(arm), [len(a.data.bones) for a in arm], [a.name for a in bpy.data.actions][:20]))
imgs = [(i.name, i.filepath, i.has_data) for i in bpy.data.images]
print("RESUMEN imagenes=%d %s" % (len(imgs), imgs[:12]))
print("RESUMEN materiales=%s" % [m.name for m in bpy.data.materials][:30])
# vista previa con Workbench
sc = bpy.context.scene
sc.render.engine = 'BLENDER_WORKBENCH'
sc.display.shading.light = 'STUDIO'
sc.display.shading.color_type = 'TEXTURE' if imgs else 'MATERIAL'
sc.render.resolution_x, sc.render.resolution_y = 900, 700
c = (mn + mx) / 2; tam = (mx - mn).length
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
sc.collection.objects.link(cam)
cam.location = c + mathutils.Vector((tam * 0.55, -tam * 0.95, tam * 0.45))
cam.rotation_euler = (c - cam.location).to_track_quat('-Z', 'Y').to_euler()
cam.data.clip_end = tam * 10
sc.camera = cam
sc.render.filepath = salida
bpy.ops.render.render(write_still=True)
