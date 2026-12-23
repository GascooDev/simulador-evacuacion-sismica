# Uso: blender -b -P vista_interior.py -- <modelo.obj|.blend> <prefijo_salida>
# Vistas: planta ortográfica (sin techo) e interiores a la altura de los ojos.
import bpy, sys, mathutils, os
args = sys.argv[sys.argv.index("--") + 1:]
ruta, pref = args[0], args[1]
if ruta.lower().endswith(".blend"):
    bpy.ops.wm.open_mainfile(filepath=ruta)
else:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.wm.obj_import(filepath=ruta)
sc = bpy.context.scene
mallas = [o for o in sc.objects if o.type == 'MESH']
mn = mathutils.Vector((1e9,)*3); mx = mathutils.Vector((-1e9,)*3)
for o in mallas:
    for c in o.bound_box:
        w = o.matrix_world @ mathutils.Vector(c)
        mn = mathutils.Vector(map(min, mn, w)); mx = mathutils.Vector(map(max, mx, w))
print("CAJA", tuple(round(v,2) for v in mn), tuple(round(v,2) for v in mx))
# objetos por tamaño
info = []
for o in mallas:
    bb = [o.matrix_world @ mathutils.Vector(c) for c in o.bound_box]
    a = mathutils.Vector(map(min, *bb)) if False else mathutils.Vector((min(v.x for v in bb), min(v.y for v in bb), min(v.z for v in bb)))
    b = mathutils.Vector((max(v.x for v in bb), max(v.y for v in bb), max(v.z for v in bb)))
    info.append((o.name, tuple(round(x,2) for x in a), tuple(round(x,2) for x in (b-a)), len(o.data.polygons), [m.name for m in o.data.materials][:3]))
info.sort(key=lambda t: -t[2][0]*t[2][1]*max(t[2][2],0.01))
for i in info[:40]: print("OBJ", i)
sc.render.engine = 'BLENDER_WORKBENCH'
sc.display.shading.light = 'STUDIO'
sc.display.shading.color_type = 'MATERIAL'
sc.render.resolution_x, sc.render.resolution_y = 1000, 750
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); sc.collection.objects.link(cam); sc.camera = cam
c = (mn + mx) / 2
# planta
cam.data.type = 'ORTHO'; cam.data.ortho_scale = max(mx.x - mn.x, mx.y - mn.y) * 1.05
cam.location = (c.x, c.y, mn.z + 2.6); cam.rotation_euler = (0, 0, 0)
cam.data.clip_start = 0.01; cam.data.clip_end = 100
sc.render.filepath = pref + "_planta.png"; bpy.ops.render.render(write_still=True)
# interiores
cam.data.type = 'PERSP'; cam.data.lens = 18
for k, (dx, dy) in enumerate([(0.35, 0.35), (-0.35, -0.35)]):
    p = mathutils.Vector((c.x + dx * (mx.x - mn.x), c.y + dy * (mx.y - mn.y), mn.z + 1.6))
    cam.location = p
    cam.rotation_euler = (mathutils.Vector((c.x, c.y, mn.z + 1.0)) - p).to_track_quat('-Z', 'Y').to_euler()
    sc.render.filepath = pref + "_interior%d.png" % k; bpy.ops.render.render(write_still=True)
