import bpy, math, os
from mathutils import Vector

MAPA = r"C:\Users\angel\Documents\PoolDayCG\BaseAppOGL\Scenes\PoolDay\Mapa"
sc = bpy.context.scene

# objeto -> (textura difusa, normal map, resolução do lightmap; 0 = sem lightmap)
TAB = {
    "par_vm":    ("parvm.png",   "n_parvm.png",  2048),
    "par_az":    ("paraz.png",   "n_paraz.png",  2048),
    "par_br":    ("parbr.png",   "n_parbr.png",  1024),
    "piso_vm":   ("pisovm.png",  "n_pisovm.png", 1024),
    "piso_az":   ("pisoaz.png",  "n_pisoaz.png", 1024),
    "piso_br":   ("pisobr.png",  "n_pisobr.png", 2048),
    "piscina":   ("piscina.png", "n_piscin.png", 1024),
    "teto":      ("teto.png",    "",             1024),
    "divisoria": ("divis.png",   "",             512),
    "metal":     ("metal.png",   "",             512),
    "loucas":    ("loucas.png",  "",             256),
    "espelho":   ("metal.png",   "",             128),
    "espreg":    ("espreg.png",  "",             512),
    "trampolim": ("loucas.png",  "",             256),
    "luminaria": ("lumin.png",   "",             0),
    "vidro":     ("vidro.png",   "",             0),
    "agua":      ("piscina.png", "aguan.png",    0),
}

def imagem(nome):
    caminho = os.path.join(MAPA, nome)
    im = bpy.data.images.get(nome)
    if im is None:
        im = bpy.data.images.load(caminho, check_existing=True)
    return im

feitos = []
for nome, (dif, nrm, res) in TAB.items():
    ob = bpy.data.objects.get(nome)
    if ob is None:
        continue
    # ---------- material: azulejo (Base Color) + normal map ----------
    m = ob.data.materials[0] if ob.data.materials else bpy.data.materials.new("m_" + nome)
    if not ob.data.materials:
        ob.data.materials.append(m)
    m.use_nodes = True
    nt = m.node_tree
    for n in list(nt.nodes):
        if n.type not in ('BSDF_PRINCIPLED', 'OUTPUT_MATERIAL'):
            nt.nodes.remove(n)
    bsdf = nt.nodes.get("Principled BSDF")
    tx = nt.nodes.new('ShaderNodeTexImage'); tx.image = imagem(dif); tx.location = (-500, 300)
    nt.links.new(tx.outputs['Color'], bsdf.inputs['Base Color'])
    if nrm:
        tn = nt.nodes.new('ShaderNodeTexImage'); tn.image = imagem(nrm); tn.location = (-700, -100)
        tn.image.colorspace_settings.name = 'Non-Color'
        nm = nt.nodes.new('ShaderNodeNormalMap'); nm.location = (-400, -100)
        nt.links.new(tn.outputs['Color'], nm.inputs['Color'])
        nt.links.new(nm.outputs['Normal'], bsdf.inputs['Normal'])
    if nome in ("vidro", "agua"):
        bsdf.inputs['Alpha'].default_value = 0.4 if nome == "vidro" else 0.6
    # vidro, água e luminárias não fazem sombra no bake
    ob.visible_shadow = nome not in ("vidro", "agua", "luminaria")

    # ---------- UV: um canal só, desdobrado para o lightmap ----------
    me = ob.data
    while me.uv_layers:
        me.uv_layers.remove(me.uv_layers[0])
    me.uv_layers.new(name="lightmap")
    bpy.ops.object.select_all(action='DESELECT')
    ob.select_set(True); bpy.context.view_layer.objects.active = ob
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.0, area_weight=0.0,
                             correct_aspect=True, scale_to_bounds=False)
    marg = 0.004 if res >= 1024 else 0.012
    bpy.ops.uv.pack_islands(rotate=True, margin=marg)
    bpy.ops.object.mode_set(mode='OBJECT')

    # ---------- imagem que recebe o bake ----------
    if res:
        im = bpy.data.images.get("lm_" + nome)
        if im and (im.size[0] != res):
            bpy.data.images.remove(im); im = None
        if im is None:
            im = bpy.data.images.new("lm_" + nome, res, res, alpha=False)
        im.colorspace_settings.name = 'Non-Color'
        tl = nt.nodes.new('ShaderNodeTexImage'); tl.name = "LM"; tl.image = im; tl.location = (-500, 600)
        nt.nodes.active = tl
    feitos.append(nome)

# ---------- sol: mesma direção da aplicação ----------
dir_sol = Vector((-40.0, -25.0, 60.0)).normalized()          # direção PARA o sol
sol = bpy.data.objects.get("Sol")
if sol is None:
    sol = bpy.data.objects.new("Sol", bpy.data.lights.new("Sol", 'SUN'))
    bpy.data.collections["MAPA_NOVO"].objects.link(sol)
sol.data.energy = 0.571 * math.pi     # lightmap = 0,571 x N.L (a aplicação multiplica por 1,75)
sol.data.angle = math.radians(0.6)
sol.rotation_euler = (-dir_sol).to_track_quat('-Z', 'Y').to_euler()

# céu sem luz: o lightmap guarda só a luz direta do sol
w = sc.world or bpy.data.worlds.new("World"); sc.world = w
w.use_nodes = True
w.node_tree.nodes["Background"].inputs[1].default_value = 0.0

sc.render.engine = 'CYCLES'
sc.cycles.samples = 16
sc.render.bake.use_pass_color = False
sc.render.bake.use_pass_direct = True
sc.render.bake.use_pass_indirect = False
sc.render.bake.margin = 4
result = {"feitos": feitos}
