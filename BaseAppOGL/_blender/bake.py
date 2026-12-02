import bpy, os, time
MAPA = r"C:\Users\angel\Documents\PoolDayCG\BaseAppOGL\Scenes\PoolDay\Mapa"
sc = bpy.context.scene
LISTA = globals().get("LISTA", [])
tempos = {}
for nome in LISTA:
    ob = bpy.data.objects[nome]
    bpy.ops.object.select_all(action='DESELECT')
    ob.select_set(True); bpy.context.view_layer.objects.active = ob
    m = ob.data.materials[0]
    m.node_tree.nodes.active = m.node_tree.nodes["LM"]
    t = time.time()
    bpy.ops.object.bake(type='DIFFUSE', pass_filter={'DIRECT'}, margin=4, use_clear=True)
    im = m.node_tree.nodes["LM"].image
    im.file_format = 'TARGA'
    im.filepath_raw = os.path.join(MAPA, "lm_" + nome + ".tga")
    im.save()
    tempos[nome] = round(time.time() - t, 1)
result = {"tempos": tempos}
