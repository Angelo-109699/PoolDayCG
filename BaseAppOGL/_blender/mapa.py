import bpy, bmesh, math
from mathutils import Matrix, Vector, Euler

# ---------------------------------------------------------------
# Pool Day - mapa modelado do zero (metros, Z para cima)
# Cada material vira um objeto: os nomes batem com a aplicação.
# ---------------------------------------------------------------
GEO = {}          # nome do objeto -> lista de (verts, faces)

def add(nome, verts, faces):
    GEO.setdefault(nome, []).append((verts, faces))

CUBO_F = [(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)]

def box(nome, x0, x1, y0, y1, z0, z1):
    x0, x1 = min(x0, x1), max(x0, x1)
    y0, y1 = min(y0, y1), max(y0, y1)
    v = [(x0,y0,z0),(x1,y0,z0),(x1,y1,z0),(x0,y1,z0),(x0,y0,z1),(x1,y0,z1),(x1,y1,z1),(x0,y1,z1)]
    # face de baixo apoiada no chão nunca aparece: sai, para sobrar espaço no lightmap
    add(nome, v, CUBO_F[1:] if z0 <= 1e-6 else CUBO_F)

def obox(nome, centro, tam, rot=(0,0,0)):
    """caixa centrada com rotação (graus)"""
    m = Euler([math.radians(a) for a in rot]).to_matrix()
    sx, sy, sz = [t/2 for t in tam]
    loc = [(-sx,-sy,-sz),(sx,-sy,-sz),(sx,sy,-sz),(-sx,sy,-sz),(-sx,-sy,sz),(sx,-sy,sz),(sx,sy,sz),(-sx,sy,sz)]
    v = [tuple(Vector(centro) + m @ Vector(p)) for p in loc]
    add(nome, v, CUBO_F)

def quad(nome, pts):
    add(nome, pts, [(0,1,2,3)])

# medidas gerais
H_IN  = 3.35     # altura do forro dos vestiários
H_TOP = 4.05     # topo da laje
H_JAN = 2.40     # base das janelas altas (vidro)
E     = 0.32     # espessura das paredes externas

# ---------------------------------------------------------------
# Um lado do prédio (s=+1 vermelho, s=-1 azul, espelhado em Y)
# ---------------------------------------------------------------
def lado(s, par, piso):
    Y = lambda y: y * s
    def B(nome, x0, x1, y0, y1, z0, z1): box(nome, x0, x1, Y(y0), Y(y1), z0, z1)

    # piso do vestiário + corredor oeste
    B(piso, -13.17, 9.77, 5.40, 14.84, -0.10, 0.0)
    B(piso, -13.17, -9.10, 0.0, 5.40, -0.10, 0.0)

    # paredes externas com faixa de janelas altas
    for z0, z1 in ((0, H_JAN), (H_IN, H_TOP)):
        B(par, -13.17, -13.17 + E, 0.0, 14.84, z0, z1)          # oeste
        B(par, -13.17, 9.77, 14.84 - E, 14.84, z0, z1)          # fundo
        B(par, 9.77 - E, 9.77, 6.07, 14.84, z0, z1)             # leste
    B(par, 9.77 - E, 9.77, 5.40, 6.07, 0, H_TOP)
    # vidro das janelas altas + montantes
    B("vidro", -13.17 + E/2 - 0.01, -13.17 + E/2 + 0.01, 0.0, 14.84 - E, H_JAN, H_IN)
    B("vidro", -13.17 + E, 9.77 - E, 14.84 - E/2 - 0.01, 14.84 - E/2 + 0.01, H_JAN, H_IN)
    B("vidro", 9.77 - E/2 - 0.01, 9.77 - E/2 + 0.01, 6.07, 14.84 - E, H_JAN, H_IN)
    y = 0.0
    while y <= 14.84:
        B("metal", -13.17 + E/2 - 0.04, -13.17 + E/2 + 0.04, y, y + 0.08, H_JAN, H_IN); y += 2.0
    x = -12.0
    while x < 9.6:
        B("metal", x, x + 0.08, 14.84 - E/2 - 0.04, 14.84 - E/2 + 0.04, H_JAN, H_IN); x += 2.0
    y = 7.0
    while y < 14.6:
        B("metal", 9.77 - E/2 - 0.04, 9.77 - E/2 + 0.04, y, y + 0.08, H_JAN, H_IN); y += 2.0

    # paredes internas (planta do mapa)
    B(par, -9.10, -8.44, 5.40, 10.78, 0, H_IN)     # parede do corredor
    B(par, -10.78, -9.10, 4.74, 5.40, 0, H_IN)     # ponta junto ao pátio
    B(par, -8.44, -6.09, 5.40, 6.07, 0, H_IN)
    B(par, -4.38, 4.03, 9.46, 10.12, 0, H_IN)      # "T": barra do fundo
    B(par, -0.33, 0.33, 6.07, 9.46, 0, H_IN)       # "T": haste (espelho)
    B(par, -3.03, 3.68, 5.40, 6.07, 0, H_IN)       # "T": barra da frente
    B(par, 6.40, 7.06, 5.40, 6.07, 0, H_IN)        # pilar
    B(par, -9.85, -9.10, 0.0, 1.35, 0, H_IN)       # pilar entre corredor e pátio

    # vergas brancas sobre as passagens para o pátio e faixa da fachada
    for x0, x1 in ((-6.09, -3.03), (3.68, 6.40), (7.06, 9.77 - E)):
        B("par_br", x0, x1, 5.40, 6.07, 2.70, H_IN)
    B("par_br", -9.85, -9.10, 1.35, 4.74, 2.70, H_IN)
    B("par_br", -10.78, 9.77, 5.40, 5.52, H_IN, H_TOP)

    # forro / laje
    B("teto", -13.17 + E, 9.77 - E, 5.40, 14.84 - E, H_IN, H_TOP)
    B("teto", -13.17 + E, -9.10, 0.0, 5.40, H_IN, H_TOP)

    # luminárias (6 por lado, uma luz pontual cada)
    for cx, cy, rot in ((-11.1, 2.6, 90), (-11.1, 8.0, 90), (-11.1, 12.6, 90),
                        (-4.6, 7.8, 0), (4.4, 7.8, 0), (1.5, 12.4, 0)):
        obox("luminaria", (cx, Y(cy), H_IN - 0.04), (1.25, 0.22, 0.08), (0, 0, rot))

    # armários de metal no corredor (face oeste da parede do corredor)
    y = 6.1
    for i in range(8):
        B("metal", -9.56, -9.10, y, y + 0.48, 0.0, 1.95); y += 0.5
    # banco e espelho na haste do "T"
    B("divisoria", 0.33, 0.78, 6.60, 9.10, 0.42, 0.50)
    B("divisoria", 0.40, 0.70, 6.70, 6.80, 0.0, 0.42)
    B("divisoria", 0.40, 0.70, 8.90, 9.00, 0.0, 0.42)
    B("espelho", 0.33, 0.36, 6.60, 9.10, 0.95, 1.95)

    # cabines dos sanitários (canto leste do fundo)
    for yy in (10.19, 11.52, 12.85):
        B("divisoria", 6.64, 9.77 - E, yy - 0.03, yy + 0.03, 0.30, 2.02)
    for y0, y1 in ((10.19, 10.47), (11.27, 11.80), (12.60, 13.13), (13.93, 14.52)):
        B("divisoria", 6.61, 6.67, y0, y1, 0.30, 2.02)
    for yy in (10.19, 11.52, 12.85):
        B("divisoria", 6.61, 6.67, yy, yy + 1.33, 1.85, 2.02)      # travessa sobre as portas
    # vasos sanitários
    for cy in (10.86, 12.19, 13.52):
        X0 = 9.77 - E
        B("loucas", X0 - 0.22, X0, Y(cy) - 0.22, Y(cy) + 0.22, 0.35, 0.80)     # caixa acoplada
        B("loucas", X0 - 0.70, X0 - 0.22, Y(cy) - 0.19, Y(cy) + 0.19, 0.0, 0.40) # bacia
        B("loucas", X0 - 0.72, X0 - 0.22, Y(cy) - 0.21, Y(cy) + 0.21, 0.40, 0.44) # assento

def B_(nome, *a): box(nome, *a)

lado(+1, "par_vm", "piso_vm")
lado(-1, "par_az", "piso_az")

# mictórios só no vestiário azul (na barra do fundo do "T")
for cx in (0.6, 1.4, 2.2):
    box("loucas", cx - 0.20, cx + 0.20, -9.46 + 0.0, -9.46 + 0.32, 0.45, 1.15)
    box("loucas", cx - 0.16, cx + 0.16, -9.46 + 0.32, -9.46 + 0.40, 0.50, 0.70)

# ---------------------------------------------------------------
# Pátio, piscina e hidromassagem
# ---------------------------------------------------------------
PX0, PX1, PY0, PY1, PZ = -5.05, 3.01, -1.99, 3.37, -2.0      # piscina
HX0, HX1, HY0, HY1, HZ = 9.10, 11.78, 0.71, 3.37, -0.80      # hidromassagem
NA = -0.17                                                   # nível da água

# piso do pátio em volta dos dois buracos
for r in ((-9.10, PX0, -5.40, 5.40), (PX1, HX0, -5.40, 5.40), (HX1, 13.15, -5.40, 5.40),
          (PX0, PX1, PY1, 5.40), (PX0, PX1, -5.40, PY0),
          (HX0, HX1, HY1, 5.40), (HX0, HX1, -5.40, HY0)):
    box("piso_br", r[0], r[1], r[2], r[3], -0.10, 0.0)

def tanque(x0, x1, y0, y1, fundo):
    t = 0.2
    box("piscina", x0 - t, x1 + t, y0 - t, y1 + t, fundo - 0.1, fundo)       # fundo
    box("piscina", x0 - t, x0, y0, y1, fundo, -0.10)                        # paredes
    box("piscina", x1, x1 + t, y0, y1, fundo, -0.10)
    box("piscina", x0 - t, x1 + t, y0 - t, y0, fundo, -0.10)
    box("piscina", x0 - t, x1 + t, y1, y1 + t, fundo, -0.10)

tanque(PX0, PX1, PY0, PY1, PZ)
tanque(HX0, HX1, HY0, HY1, HZ)
# degraus na ponta rasa da piscina
for i, (largura, z) in enumerate(((0.45, -0.45), (0.90, -0.90), (1.35, -1.35))):
    box("piscina", PX1 - largura, PX1, PY0, PY0 + 1.6, PZ, z)
# banco em volta da hidromassagem
box("piscina", HX0, HX1, HY1 - 0.45, HY1, HZ, -0.40)
box("piscina", HX1 - 0.45, HX1, HY0, HY1 - 0.45, HZ, -0.40)

# água (uma face por tanque, para o shader de reflexão/refração)
quad("agua", [(PX0, PY0, NA), (PX1, PY0, NA), (PX1, PY1, NA), (PX0, PY1, NA)])
quad("agua", [(HX0, HY0, NA), (HX1, HY0, NA), (HX1, HY1, NA), (HX0, HY1, NA)])

# escada de inox na borda norte da piscina (longe do trampolim)
for dx in (-0.25, 0.25):
    cx = -1.0 + dx
    box("metal", cx - 0.025, cx + 0.025, PY1 - 0.07, PY1 - 0.02, -1.2, 0.85)        # trilho dentro
    box("metal", cx - 0.025, cx + 0.025, PY1 - 0.07, PY1 + 0.35, 0.80, 0.85)        # curva por cima
    box("metal", cx - 0.025, cx + 0.025, PY1 + 0.30, PY1 + 0.35, 0.0, 0.85)         # pé no piso
for z in (-0.35, -0.70, -1.05):
    box("metal", -1.27, -0.73, PY1 - 0.12, PY1 - 0.02, z - 0.02, z + 0.02)            # degraus

# muros brancos do pátio (parte que sai do prédio)
box("par_br", 12.48, 13.15, -5.40, 5.40, 0, 3.0)
box("par_br", 9.77, 13.15, 5.40, 6.07, 0, 3.0)
box("par_br", 9.77, 13.15, -6.07, -5.40, 0, 3.0)

# cobertura de vidro sobre a hidromassagem, com a estrutura de metal
box("vidro", 3.6, 12.48, -5.40, 5.40, 3.38, 3.40)
x = 3.6
while x <= 12.5:
    box("metal", x - 0.05, x + 0.05, -5.40, 5.40, 3.25, 3.38); x += 2.22
for yy in (-5.40, -2.70, 0.0, 2.70, 5.40):
    box("metal", 3.6, 12.48, yy - 0.05, yy + 0.05, 3.25, 3.38)

# ---------------------------------------------------------------
# Espreguiçadeiras: assento, encosto inclinado e 4 pés
# ---------------------------------------------------------------
def espreguicadeira(cx, cy, ang):
    m = Matrix.Rotation(math.radians(ang), 3, 'Z')
    P = lambda x, y, z: tuple(Vector((cx, cy, 0)) + m @ Vector((x, y, z)))
    obox("espreg", P(0.25, 0, 0.36), (1.30, 0.62, 0.05), (0, 0, ang))                   # assento
    obox("espreg", P(-0.62, 0, 0.58), (0.62, 0.62, 0.05), (0, 38, ang))                 # encosto
    for px in (-0.35, 0.85):
        for py in (-0.27, 0.27):
            obox("espreg", P(px, py, 0.17), (0.05, 0.05, 0.34), (0, 0, ang))           # pés
    obox("espreg", P(0.25, -0.31, 0.30), (1.1, 0.03, 0.04), (0, 0, ang))              # barras laterais
    obox("espreg", P(0.25, 0.31, 0.30), (1.1, 0.03, 0.04), (0, 0, ang))

espreguicadeira(5.5, -0.55, 0)
espreguicadeira(5.5, -1.55, 0)
espreguicadeira(-1.35, -4.4, 90)
espreguicadeira(-2.45, -4.4, 90)
espreguicadeira(6.5, 4.3, 180)

# ---------------------------------------------------------------
# cria os objetos
# ---------------------------------------------------------------
for o in bpy.data.objects:
    if o.users_collection and o.users_collection[0].name == "REFERENCIA" and not o.name.startswith("ref_"):
        o.name = "ref_" + o.name
for m in bpy.data.materials:
    if m.name.startswith("m_") and m.users and all(not u for u in [0]):
        pass
for o in bpy.data.objects:
    if o.name.startswith("ref_") and o.type == 'MESH':
        for i, m in enumerate(o.data.materials):
            if m and not m.name.startswith("ref_"):
                m.name = "ref_" + m.name
col = bpy.data.collections.get("MAPA_NOVO")
if col:
    for o in list(col.objects):
        if o.name == "trampolim":          # modelado à mão no Blender: nunca é recriado por este script
            continue
        bpy.data.objects.remove(o, do_unlink=True)
else:
    col = bpy.data.collections.new("MAPA_NOVO")
    bpy.context.scene.collection.children.link(col)

for nome, partes in GEO.items():
    bm = bmesh.new()
    for verts, faces in partes:
        vs = [bm.verts.new(p) for p in verts]
        for f in faces:
            bm.faces.new([vs[i] for i in f])
    me = bpy.data.meshes.new(nome)
    bm.to_mesh(me); bm.free()
    mat = bpy.data.materials.get("m_" + nome) or bpy.data.materials.new("m_" + nome)
    me.materials.append(mat)
    ob = bpy.data.objects.new(nome, me)
    col.objects.link(ob)

result = {k: len(v) for k, v in GEO.items()}
