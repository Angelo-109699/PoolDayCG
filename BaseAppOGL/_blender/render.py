import bpy, math
from mathutils import Vector
sc = bpy.context.scene
ref = bpy.data.collections["REFERENCIA"]
for o in ref.objects: o.hide_render = True
new = bpy.data.collections["MAPA_NOVO"]
cols = {"par_az":(0.15,0.25,0.75),"par_vm":(0.75,0.15,0.15),"par_br":(0.92,0.92,0.92),"piso_az":(0.35,0.45,0.85),"piso_vm":(0.85,0.45,0.45),"piso_br":(0.8,0.8,0.75),
        "piscina":(0.3,0.8,0.85),"agua":(0.1,0.6,1),"divisoria":(0.55,0.55,0.6),"espelho":(1,1,0.3),"loucas":(1,1,1),"metal":(0.35,0.35,0.38),"espreg":(0.1,0.8,0.3),
        "teto":(0.85,0.85,0.85),"vidro":(0.6,0.85,1),"luminaria":(1,1,0.8)}
for o in new.objects:
    o.color = (*cols.get(o.name,(1,0,1)), 1)
sc.render.engine = 'BLENDER_WORKBENCH'
sh = sc.display.shading
sh.color_type = 'OBJECT'; sh.light = 'STUDIO'; sh.show_shadows = True; sh.show_cavity = False
sc.render.resolution_x = 1400; sc.render.resolution_y = 1050

def cam(nome, loc, alvo, ortho=None, lens=24):
    c = bpy.data.objects.get(nome)
    if not c:
        c = bpy.data.objects.new(nome, bpy.data.cameras.new(nome)); sc.collection.objects.link(c)
    c.data.type = 'ORTHO' if ortho else 'PERSP'
    if ortho: c.data.ortho_scale = ortho
    c.data.lens = lens
    c.location = loc
    d = Vector(alvo) - Vector(loc)
    c.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
    return c

VIEWS = globals().get("VIEWS", [])
hide = globals().get("HIDE", [])
for o in new.objects: o.hide_render = o.name in hide
out = []
for nome, loc, alvo, ortho, lens in VIEWS:
    c = cam("cam_" + nome, loc, alvo, ortho, lens)
    sc.camera = c
    sc.render.filepath = r"C:\Users\angel\Documents\PoolDayCG\BaseAppOGL\_blender\r_" + nome + ".png"
    bpy.ops.render.render(write_still=True)
    out.append(sc.render.filepath)
for o in new.objects: o.hide_render = False
result = {"out": out}
