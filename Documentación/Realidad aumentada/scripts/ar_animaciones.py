# Rig y animaciones de Genesys para la página de AR. Lo usa ar_build_blender.py.
#
# Cinemática (sacada de las relaciones de coincidencia del ensamble, ver ar_export_ejes.py):
#  - Dedos (Falanges v2:1..4 = índice, medio, anular, meñique) y pulgar: bisagras F4-F3 (nudillo),
#    F3-F2 y F2-F1 sobre el eje X local del subensamble; F4 gira contra la palma (abducción).
#  - Pulgar: todo el subensamble gira sobre el eje del micro servo (apertura).
#  - Muñeca: diferencial cónico 1:1. Portasatélite gira sobre X (flexión, phi); el satélite gira sobre
#    su eje Z (normal de la palma) y lleva la mano (desvío lateral, psi).
#    Engranajes de entrada: thA = phi + psi, thB = phi - psi. Cada servo de 25 kg mueve su engranaje
#    con una correa GT2 36T:36T, así que la polea del servo gira lo mismo que su engranaje.
import bpy, math, json, os
from mathutils import Matrix, Vector

FPS = 30
DEDOS = {"Falanges v2:1": "i", "Falanges v2:2": "m", "Falanges v2:3": "a", "Falanges v2:4": "n", "Pulgar:1": "p"}
ABD_MATE = {"Falanges v2:1": "Coincidencia:39", "Falanges v2:2": "Coincidencia:41",
            "Falanges v2:3": "Coincidencia:43", "Falanges v2:4": "Coincidencia:45"}
# puntos de las bisagras en coordenadas del subensamble (mm), eje X local
BISAGRAS = {"Falanges v2.iam": [(0, -38.8, -0.3), (0, -12.5, -0.3), (0, 12.5, 0.0)],
            "Pulgar.iam":      [(0, -38.8, -0.3), (0, -12.5, -0.6), (0, 12.5, -0.8)]}
LINK_FALANGE = {"F4 V3": 0, "F4-Rod pulgar v2.3": 0, "F3 V2.1": 1, "Grip falange F3 V2": 1,
                "F2-Rod": 2, "Grip falange F2 V2": 2, "F1-Rod": 3, "Grip yema F1": 3}
MR106_LINK = {"MR106 ZZ:1": 3, "MR106 ZZ:2": 3, "MR106 ZZ:3": 2, "MR106 ZZ:4": 2, "MR106 ZZ:5": 1, "MR106 ZZ:6": 1}
TORNILLO = ["AS 1420", "BS 4183", "ISO 7045", "Métrico M"]

# ---------------------------------------------------------------- poses y animaciones (grados)
# Articulaciones: <dedo>_ab (abducción), <dedo>_k (nudillo F4-F3), <dedo>_m (F3-F2), <dedo>_d (F2-F1)
# con dedo en i, m, a, n, p; p_ap = apertura del pulgar; psi = muñeca lateral; phi = flexión de muñeca.
def dedo(d, k, m, dd): return {d + "_k": k, d + "_m": m, d + "_d": dd}
def merge(*ps):
    r = {}
    for p in ps: r.update(p)
    return r
ABIERTA = {}
PUNO_DEDOS = merge(*[dedo(d, 80, 90, 75) for d in "iman"])
PULGAR_PUNO = {"p_ap": 55, "p_k": 35, "p_m": 45, "p_d": 50}
PUNO = merge(PUNO_DEDOS, PULGAR_PUNO)
ABRIR = {"i_ab": -9, "n_ab": 9}  # dedos un poco separados
PINZA = {"p_ap": 10, "p_k": 40, "p_m": 10, "p_d": 10, "i_k": 60, "i_m": 40, "i_d": 28}  # yemas a ~16 mm (búsqueda en grilla)

ANIMACIONES = {
    "Puño": [(0, ABIERTA), (0.9, merge(PUNO_DEDOS, {"p_ap": 25})), (1.3, PUNO), (2.3, PUNO), (3.3, ABIERTA)],
    "Saludo": [(0, ABIERTA), (0.4, ABRIR), (0.8, merge(ABRIR, {"psi": 22})), (1.4, merge(ABRIR, {"psi": -22})),
               (2.0, merge(ABRIR, {"psi": 22})), (2.6, merge(ABRIR, {"psi": -22})), (3.1, ABRIR), (3.5, ABIERTA)],
    "Pinza": [(0, ABIERTA), (1.0, PINZA), (2.0, PINZA), (3.0, ABIERTA)],
    "Contar": [(0, ABIERTA), (0.8, PUNO), (1.3, PUNO),
               (1.8, merge(PUNO_DEDOS, PULGAR_PUNO, dedo("i", 0, 0, 0))),
               (2.3, merge(PUNO_DEDOS, PULGAR_PUNO, dedo("i", 0, 0, 0), dedo("m", 0, 0, 0))),
               (2.8, merge(PUNO_DEDOS, PULGAR_PUNO, dedo("i", 0, 0, 0), dedo("m", 0, 0, 0), dedo("a", 0, 0, 0))),
               (3.3, merge(PULGAR_PUNO, {"x": 0})),
               (3.9, ABIERTA), (4.6, ABIERTA)],
    "Muñeca": [(0, ABIERTA), (0.8, {"phi": 30}), (1.8, {"phi": -30}), (2.6, {"phi": 0}), (3.2, {"psi": 20}),
               (3.8, {"psi": -20}), (4.3, ABIERTA)],
}
ORDEN = ["Puño", "Saludo", "Pinza", "Contar", "Muñeca"]

# ---------------------------------------------------------------- utilidades geométricas
def frame(o, x):
    x = x.normalized()
    h = Vector((0, 0, 1)) if abs(x.z) < 0.9 else Vector((0, 1, 0))
    y = h.cross(x).normalized(); z = x.cross(y)
    m = Matrix((x, y, z)).transposed().to_4x4(); m.translation = o
    return m

def rig(scene, objs, axes, root, R):
    """objs: objetos de Blender en el mismo orden que scene['occs'] (None si no hay malla)."""
    R3 = R.to_3x3()
    P = lambda p: R @ (Vector(p) * 0.001)          # punto Inventor (mm) -> Blender (m)
    D = lambda d: R3 @ Vector(d)
    inst = {i["name"]: Matrix(i["M"]) for i in axes["_instances"]}
    def tp(M, p): return (M @ Vector((*p, 1.0))).xyz
    def td(M, d): return (M.to_3x3() @ Vector(d))
    def mate(asm, name):
        for c in axes[asm]["constraints"]:
            if c["name"] == name: return c
        raise KeyError(name)

    world = {}   # nombre de hueso -> matriz mundo en reposo (X = eje de giro, origen sobre el eje)
    defs = []    # (nombre, padre, matriz)
    def add_joint(name, parent, M_world):
        world[name] = M_world; defs.append((name, parent, M_world))

    # muñeca
    Mw = inst["Muñeca:2"]
    C = tp(Mw, (0, 0, 0))
    add_joint("phi", None, frame(P(C), D(td(Mw, (1, 0, 0)))))
    add_joint("psi", "phi", frame(P(C), D(td(Mw, (0, 0, 1)))))
    add_joint("engA", None, frame(P(C), D(td(Mw, (1, 0, 0)))))
    add_joint("engB", None, frame(P(C), D(td(Mw, (1, 0, 0)))))
    pol = mate("Servo de muñeca.iam", "Coincidencia:5")["a1"]
    for k, eng in (("1", "engA"), ("2", "engB")):
        Ms = inst["Servo de muñeca:" + k]
        add_joint("polea" + k, None, frame(P(tp(Ms, pol["p"])), D(td(Mw, (1, 0, 0)))))
    # dedos
    for sub, d in DEDOS.items():
        Mi = inst[sub]; doc = "Pulgar.iam" if d == "p" else "Falanges v2.iam"
        if d == "p":
            c = mate("TOP", "Coincidencia:63"); a = c["a1"]
            add_joint("p_ap", "psi", frame(P(a["p"]), D(a["d"])))
            base = "p_ap"
        else:
            c = mate("TOP", ABD_MATE[sub]); a = c["a1"]
            dz = Vector(a["d"]); dz = dz if dz.z > 0 else -dz
            add_joint(d + "_ab", "psi", frame(P(a["p"]), D(dz)))
            base = d + "_ab"
        ax = D(td(Mi, (1, 0, 0)))
        prev = base
        for jn, pt in zip(("_k", "_m", "_d"), BISAGRAS[doc]):
            add_joint(d + jn, prev, frame(P(tp(Mi, pt)), ax)); prev = d + jn

    # ---- armature: un hueso por articulación; solo puede girar sobre su X local
    arm_data = bpy.data.armatures.new("Rig"); arm_data.display_type = "STICK"
    arm = bpy.data.objects.new("Rig", arm_data); bpy.context.scene.collection.objects.link(arm)
    arm.parent = root; arm.show_in_front = True
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="EDIT")
    for name, parent, M in defs:
        eb = arm_data.edit_bones.new(name)
        eb.head = (0, 0, 0); eb.tail = (0, 0.012, 0)
        eb.matrix = M; eb.length = 0.012; eb.use_deform = False
        if parent: eb.parent = arm_data.edit_bones[parent]
    bpy.ops.object.mode_set(mode="OBJECT")
    for name, _, _ in defs:
        pb = arm.pose.bones[name]
        pb.rotation_mode = "XYZ"
        pb.lock_location = pb.lock_scale = (True, True, True)
        pb.lock_rotation = (False, True, True)
    # engranajes de entrada y poleas de los servos siguen al diferencial (drivers)
    for hueso, expr in (("engA", "phi + psi"), ("polea1", "phi + psi"), ("engB", "phi - psi"), ("polea2", "phi - psi")):
        pb = arm.pose.bones[hueso]; pb.lock_rotation = (True, True, True)
        drv = pb.driver_add("rotation_euler", 0).driver; drv.type = "SCRIPTED"; drv.expression = expr
        for v in ("phi", "psi"):
            var = drv.variables.new(); var.name = v; var.type = "SINGLE_PROP"
            var.targets[0].id = arm; var.targets[0].data_path = 'pose.bones["%s"].rotation_euler[0]' % v
    joints = {name: name for name, _, _ in defs}

    # ---- a qué eslabón va cada pieza
    def link_of(o):
        path = o["path"]; top = path[0]; leaf = path[-1]; base = leaf.split(":")[0]
        if top in DEDOS:
            d = DEDOS[top]
            chain = [("p_ap" if d == "p" else d + "_ab"), d + "_k", d + "_m", d + "_d"]
            if base in LINK_FALANGE: return chain[LINK_FALANGE[base]]
            if leaf in MR106_LINK: return chain[MR106_LINK[leaf]]
            return None  # tornillo: por cercanía
        if top in ("Palma:1", "Palma:2") or base in ("Enlace trasero", "Enlace delantero", "Grip palma v4", "Assembly Micro Servo"):
            return "psi" if not any(t in base for t in TORNILLO) else None
        if top == "Muñeca:2":
            if leaf in ("Engranaje_Entrada_GT2-36T:1", "JIS B 1521 689 9x17x4:11", "JIS B 1521 689 9x17x4:12", "Separador_689:1"): return "engA"
            if leaf in ("Engranaje_Entrada_GT2-36T:2", "JIS B 1521 689 9x17x4:13", "JIS B 1521 689 9x17x4:14", "Separador_689:2"): return "engB"
            if leaf in ("Engranaje_Satelite_Sujecion:2", "JIS B 1521 689 9x17x4:15", "JIS B 1521 689 9x17x4:16", "Separador_689:4"): return "psi"
            return "phi"
        if top.startswith("Servo de muñeca:") and base in ("Polea_GT2_36T", "DS3225MG 25KG + Its Ho"):
            return "polea" + top.split(":")[1]
        if any(t in base for t in TORNILLO): return None
        return "fijo"

    links = [link_of(o) if ob else "skip" for o, ob in zip(scene["occs"], objs)]
    # tornillos: al eslabón de la pieza más cercana
    cand = [(ob, links[i]) for i, ob in enumerate(objs) if ob and links[i] not in (None, "skip")]
    boxes = []
    for ob, lk in cand:
        pts = [ob.matrix_world @ Vector(c) for c in ob.bound_box]
        boxes.append((Vector([min(p[i] for p in pts) for i in range(3)]), Vector([max(p[i] for p in pts) for i in range(3)])))
    for i, ob in enumerate(objs):
        if not ob or links[i] is not None: continue
        cen = ob.matrix_world @ (sum((Vector(c) for c in ob.bound_box), Vector()) / 8)
        best, bd = "fijo", 1e9
        for (cob, lk), (lo, hi) in zip(cand, boxes):
            if any(cen[k] < lo[k] - 0.004 or cen[k] > hi[k] + 0.004 for k in range(3)): continue
            ok, loc, nor, idx = cob.closest_point_on_mesh(cob.matrix_world.inverted() @ cen)
            if ok:
                dd = (cob.matrix_world @ loc - cen).length
                if dd < bd: best, bd = lk, dd
        links[i] = best
    cnt = {}
    guard = {}
    for i, ob in enumerate(objs):
        lk = links[i]
        cnt[lk] = cnt.get(lk, 0) + 1
        if lk in ("skip", "fijo"): continue
        guard[ob] = ob.matrix_world.copy()
        ob.parent = arm; ob.parent_type = "BONE"; ob.parent_bone = lk
    bpy.context.view_layer.update()
    for ob, M in guard.items(): ob.matrix_world = M
    bpy.context.view_layer.update()
    print("ESLABONES", json.dumps(cnt, ensure_ascii=False))
    return arm

ANIMABLES = None  # se completa con los huesos que no llevan driver

def crear_acciones(arm):
    """Crea una acción por animación de ANIMACIONES (keyframes Bezier sobre rotation_euler X de cada hueso)."""
    libres = [pb for pb in arm.pose.bones if pb.name not in ("engA", "engB", "polea1", "polea2")]
    ad = arm.animation_data_create()
    for nombre in ORDEN:
        act = bpy.data.actions.new(nombre); act.use_fake_user = True
        ad.action = act
        for t, pose in ANIMACIONES[nombre]:
            for pb in libres:
                pb.rotation_euler = (math.radians(pose.get(pb.name, 0)), 0, 0)
                pb.keyframe_insert("rotation_euler", index=0, frame=1 + round(t * FPS), group=pb.name)
        act.frame_range  # fuerza el cálculo
    ad.action = None
    for pb in arm.pose.bones: pb.rotation_euler = (0, 0, 0)

def cargar_acciones(arm, blend):
    """Trae las acciones de un .blend anterior (las que editó el usuario). Devuelve cuántas trajo."""
    with bpy.data.libraries.load(blend, link=False) as (src, dst):
        dst.actions = list(src.actions)
    n = 0
    for act in bpy.data.actions:
        if any(fc.data_path.startswith("pose.bones") for fc in act.fcurves):
            act.use_fake_user = True; n += 1
    return n
