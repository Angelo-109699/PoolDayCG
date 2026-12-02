"""Exporta os objetos da coleção MAPA_NOVO para .3DS (formato do 3DS Max).
Escrito à mão porque o Blender 5 não traz mais o exportador .3DS embutido.
Cada objeto vira um objeto do .3DS com: vértices, UV (canal do lightmap), triângulos e material
(cor + textura difusa + bump/normal map, nomes 8.3)."""
import bpy, struct, os

SAIDA = globals().get("SAIDA", r"C:\Users\angel\Documents\PoolDayCG\BaseAppOGL\Scenes\PoolDay\Mapa\PoolDay.3ds")

def chunk(cid, *partes):
    corpo = b"".join(partes)
    return struct.pack("<HI", cid, 6 + len(corpo)) + corpo

def cstr(s):
    return s.encode("ascii", "replace") + b"\0"

def cor24(c):
    return chunk(0x0011, bytes(max(0, min(255, int(v * 255))) for v in c[:3]))

def pct(v):
    return chunk(0x0030, struct.pack("<h", int(v)))

def textura_de(mat, entrada):
    """procura a imagem ligada (direto ou via Normal Map) a uma entrada do Principled BSDF"""
    if not mat or not mat.use_nodes:
        return None
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    if not bsdf or not bsdf.inputs[entrada].is_linked:
        return None
    n = bsdf.inputs[entrada].links[0].from_node
    if n.type == 'NORMAL_MAP' and n.inputs['Color'].is_linked:
        n = n.inputs['Color'].links[0].from_node
    if n.type == 'TEX_IMAGE' and n.image:
        return os.path.basename(n.image.filepath_raw or n.image.name)
    return None

objs = [o for o in bpy.data.collections["MAPA_NOVO"].objects if o.type == 'MESH']
materiais = []
blocos_obj = []
for ob in objs:
    me = ob.data
    me.calc_loop_triangles()
    uv = me.uv_layers.active.data if me.uv_layers.active else None
    M = ob.matrix_world
    chave = {}
    pts, uvs, tris = [], [], []
    for t in me.loop_triangles:
        idx = []
        for li in t.loops:
            vi = me.loops[li].vertex_index
            u = tuple(uv[li].uv) if uv else (0.0, 0.0)
            k = (vi, round(u[0], 6), round(u[1], 6))
            if k not in chave:
                chave[k] = len(pts)
                pts.append(tuple(M @ me.vertices[vi].co)); uvs.append(u)
            idx.append(chave[k])
        tris.append(idx)
    assert len(pts) < 65535, ob.name
    mat = me.materials[0] if me.materials else None
    mnome = (mat.name if mat else "m_padrao")[:16]
    if mat and mat not in materiais:
        materiais.append(mat)
    nome = ob.name[:10]
    malha = chunk(0x4100,
        chunk(0x4110, struct.pack("<H", len(pts)), b"".join(struct.pack("<3f", *p) for p in pts)),
        chunk(0x4140, struct.pack("<H", len(uvs)), b"".join(struct.pack("<2f", *u) for u in uvs)),
        chunk(0x4160, struct.pack("<12f", 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0)),
        chunk(0x4120, struct.pack("<H", len(tris)),
              b"".join(struct.pack("<4H", a, b, c, 0) for a, b, c in tris),
              chunk(0x4130, cstr(mnome), struct.pack("<H", len(tris)),
                    b"".join(struct.pack("<H", i) for i in range(len(tris))))))
    blocos_obj.append(chunk(0x4000, cstr(nome), malha))

blocos_mat = []
for mat in materiais:
    bsdf = mat.node_tree.nodes.get("Principled BSDF") if mat.use_nodes else None
    alpha = bsdf.inputs['Alpha'].default_value if bsdf else 1.0
    partes = [chunk(0xA000, cstr(mat.name[:16])),
              chunk(0xA010, cor24((0.2, 0.2, 0.2))),
              chunk(0xA020, cor24((1, 1, 1))),
              chunk(0xA030, cor24((0.5, 0.5, 0.5))),
              chunk(0xA050, pct(round((1 - alpha) * 100)))]
    dif = textura_de(mat, 'Base Color')
    if dif:
        partes.append(chunk(0xA200, pct(100), chunk(0xA300, cstr(dif))))
    nrm = textura_de(mat, 'Normal')
    if nrm:
        partes.append(chunk(0xA230, pct(100), chunk(0xA300, cstr(nrm))))
    blocos_mat.append(chunk(0xAFFF, *partes))

# keyframer: um nó por objeto (é dele que o leitor tira o nome de cada objeto)
def trilha(cid, vals):
    return chunk(cid, struct.pack("<HIII", 0, 0, 0, 1), struct.pack("<IH", 0, 0), struct.pack("<%df" % len(vals), *vals))
nos = []
for i, ob in enumerate(objs):
    nos.append(chunk(0xB002,
        chunk(0xB030, struct.pack("<h", i)),
        chunk(0xB010, cstr(ob.name[:10]), struct.pack("<HHh", 0x4000, 0, -1)),
        chunk(0xB013, struct.pack("<3f", 0, 0, 0)),
        trilha(0xB020, (0, 0, 0)), trilha(0xB021, (0, 0, 0, 1)), trilha(0xB022, (1, 1, 1))))
kf = chunk(0xB000, chunk(0xB00A, struct.pack("<h", 5), cstr("PoolDay"), struct.pack("<I", 100)),
           chunk(0xB008, struct.pack("<II", 0, 100)), *nos)

edit = chunk(0x3D3D, chunk(0x3D3E, struct.pack("<I", 3)), chunk(0x0100, struct.pack("<f", 1.0)),
             *blocos_mat, *blocos_obj)
dados = chunk(0x4D4D, chunk(0x0002, struct.pack("<I", 3)), edit, kf)
with open(SAIDA, "wb") as f:
    f.write(dados)
result = {"arquivo": SAIDA, "bytes": len(dados), "objetos": [o.name for o in objs], "materiais": len(materiais)}
