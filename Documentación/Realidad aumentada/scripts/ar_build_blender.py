# Arma la escena de Genesys en Blender a partir de lo exportado por ar_export_inventor.py
# y exporta el .glb (web + Android) y el .usdz (iPhone). Guarda además Genesys_AR.blend (editable) en
# Documentación/Realidad aumentada/, conservando las animaciones que tenga si ya existía
# (AR_REINICIAR_ANIM=1 las vuelve a crear desde ar_animaciones.py).
# Uso: blender -b --factory-startup --python ar_build_blender.py -- <carpeta_mallas> <carpeta_salida> <nombre_base>
import bpy, bmesh, json, os, sys, math
import numpy as np
from mathutils import Matrix, Vector

MESH, OUT, NAME = sys.argv[sys.argv.index("--") + 1:][:3]
os.makedirs(OUT, exist_ok=True)
scene = json.load(open(os.path.join(MESH, "scene.json"), encoding="utf-8"))

bpy.ops.wm.read_factory_settings(use_empty=True)

# ---------- materiales (mismos criterios que los renders de Arnold) ----------
def lin(c):  # sRGB 0-255 -> lineal
    c = c / 255.0
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4

MATS = {}
def mat(key, rgb, metal=0.0, rough=0.5):
    if key in MATS: return MATS[key]
    m = bpy.data.materials.new(key); m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*[lin(x) for x in rgb], 1.0)
    b.inputs["Metallic"].default_value = metal
    b.inputs["Roughness"].default_value = rough
    MATS[key] = m
    return m

PRESET = {
    "ABS impreso negro":       ((42, 42, 44), 0.0, 0.55),
    "TPU grip negro":          ((34, 34, 34), 0.0, 0.8),
    "Goma correa GT2":         ((22, 22, 22), 0.0, 0.85),
    "Acero rodamiento":        ((200, 200, 202), 1.0, 0.2),
    "Tubo metalico":           ((185, 182, 176), 1.0, 0.3),
    "Tornillo pavonado":       ((55, 55, 58), 1.0, 0.35),
    "Aluminio anodizado rojo": ((170, 18, 22), 0.9, 0.38),
    "Plastico servo negro":    ((22, 22, 24), 0.0, 0.35),
    "Aluminio":                ((210, 210, 212), 1.0, 0.3),
    "Carcasa humo MG92B":      ((45, 45, 50), 0.0, 0.15),
    "Funda azul MG92B":        ((25, 110, 230), 0.0, 0.25),
    "Etiqueta roja":           ((120, 15, 20), 0.0, 0.4),
    "Nylon gris":              ((190, 190, 185), 0.0, 0.45),
    "Cable marron":            ((70, 30, 12), 0.0, 0.35),
    "Cable rojo":              ((180, 15, 10), 0.0, 0.35),
    "Cable naranja":           ((240, 140, 10), 0.0, 0.35),
    "Cobre":                   ((184, 115, 51), 1.0, 0.3),
    "ABS impreso rojo":        ((200, 24, 32), 0.0, 0.5),
}
def preset(name): rgb, me, ro = PRESET[name]; return mat(name, rgb, me, ro)

ELECTRONICA = ["ESP32", "PCA9685", "Arduino voltage", "2200uF", "XT90", "Baquelita"]

def classify(part, ck, appname):
    p = part
    ck = ck.split("__")[0]  # "c_R_G_B__Apariencia" -> "c_R_G_B"
    rgb = tuple(int(x) for x in ck[2:].split("_"))
    if "DS3225MG 25KG.ipt" in p:
        return preset({"c_224_0_22": "Aluminio anodizado rojo", "c_0_0_0": "Plastico servo negro"}.get(ck, "Aluminio"))
    if "MG92B" in p:
        return preset({"c_21_0_255": "Funda azul MG92B", "c_61_61_61": "Carcasa humo MG92B"}.get(ck, "Aluminio"))
    if "Micro Servo" in p:
        return preset({"c_66_66_66": "Plastico servo negro", "c_201_22_183": "Etiqueta roja", "c_102_32_0": "Cable marron",
                       "c_204_0_0": "Cable rojo", "c_255_217_0": "Cable naranja"}.get(ck, "Nylon gris"))
    if any(k in p for k in ["MR106", "6702", "689 9x17"]): return preset("Acero rodamiento")
    if "Correa" in p: return preset("Goma correa GT2")
    if "Zircaloy" in p: return preset("Tubo metalico")
    if any(k in p for k in ["AS 1420", "BS 4183", "ISO 7045", "Métrico M"]): return preset("Tornillo pavonado")
    if "Grip" in p: return preset("TPU grip negro")
    if "Rojo" in appname: return preset("ABS impreso rojo")  # letras GENESYS de las cubiertas
    if any(k in p for k in ELECTRONICA):
        if "Cobre" in appname: return preset("Cobre")
        return mat("Elec %d_%d_%d" % rgb, rgb, 0.0, 0.5)
    return preset("ABS impreso negro")

# ---------- reducción de triángulos ----------
# (texto en el nombre, proporción que se conserva). MR106 aparece 34 veces.
REDUCIR = [("MR106", 0.15), ("Micro Servo", 0.3), ("PCA9685", 0.35), ("Arduino voltage", 0.4),
           ("ESP32", 0.5), ("Baquelita", 0.5)]

def build_mesh(pinfo):
    d = np.load(os.path.join(MESH, pinfo["file"]))
    v, n, t, g = d["v"].astype(np.float64) * 0.001, d["n"], d["t"], d["g"]  # mm -> m
    me = bpy.data.meshes.new(pinfo["name"].replace(".ipt", ""))
    me.vertices.add(len(v)); me.vertices.foreach_set("co", v.ravel())
    me.loops.add(t.size); me.loops.foreach_set("vertex_index", t.ravel())
    me.polygons.add(len(t)); me.polygons.foreach_set("loop_start", np.arange(0, t.size, 3))
    me.polygons.foreach_set("material_index", g)
    for k in pinfo["groups"]:
        me.materials.append(classify(pinfo["name"], k, pinfo["colors"][k][0]))
    me.update(); me.validate(clean_customdata=False)
    ratio = next((r for k, r in REDUCIR if k in pinfo["name"]), None)
    if ratio is None:
        me.shade_smooth()
        me.normals_split_custom_set_from_vertices(n.tolist())  # normales exactas de Inventor
        return me
    # pieza pesada: soldar, diezmar y sombrear por ángulo
    bm = bmesh.new(); bm.from_mesh(me)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
    bm.to_mesh(me); bm.free()
    tmp = bpy.data.objects.new("tmp", me); bpy.context.scene.collection.objects.link(tmp)
    mod = tmp.modifiers.new("Reducir", "DECIMATE"); mod.decimate_type = "COLLAPSE"; mod.ratio = ratio
    dg = bpy.context.evaluated_depsgraph_get()
    me2 = bpy.data.meshes.new_from_object(tmp.evaluated_get(dg))
    me2.name = me.name + "_red"
    me2.validate()
    bpy.data.objects.remove(tmp); bpy.data.meshes.remove(me)
    me2.shade_smooth(); me2.set_sharp_from_angle(angle=math.radians(30))
    return me2

meshes, tris, objs = {}, 0, []
R = Matrix.Rotation(math.radians(90), 4, "X")  # Inventor Y-arriba -> Blender Z-arriba
root = bpy.data.objects.new("Genesys", None); bpy.context.scene.collection.objects.link(root)
for o in scene["occs"]:
    pi = scene["parts"][o["part"]]
    if not pi["file"]:
        objs.append(None); continue
    if o["part"] not in meshes: meshes[o["part"]] = build_mesh(pi)
    me = meshes[o["part"]]
    ob = bpy.data.objects.new(o["name"], me)
    bpy.context.scene.collection.objects.link(ob)
    M = Matrix(o["M"]); M.translation = M.translation * 0.001
    ob.matrix_world = R @ M
    ob.parent = root
    objs.append(ob)
    tris += sum(len(p.vertices) - 2 for p in me.polygons)

# rig y animaciones (si se exportaron los ejes con ar_export_ejes.py)
SCRIPTS = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, SCRIPTS)
import ar_animaciones as anim, ar_exportar
AXES = os.path.join(MESH, "axes.json")
BLEND = os.path.join(os.path.dirname(SCRIPTS), "Genesys_AR.blend")  # el .blend editable
arm = None
if os.path.exists(AXES):
    arm = anim.rig(scene, objs, json.load(open(AXES, encoding="utf-8")), root, R)
    # si ya había un .blend, se conservan sus animaciones (las que el usuario editó a mano)
    n = 0 if os.environ.get("AR_REINICIAR_ANIM") or not os.path.exists(BLEND) else anim.cargar_acciones(arm, BLEND)
    if n: print("ACCIONES traídas del .blend anterior:", n)
    else: anim.crear_acciones(arm)

# apoyar sobre el piso (z=0) y centrar en planta
bpy.context.view_layer.update()
pts = [ob.matrix_world @ Vector(c) for ob in objs if ob for c in ob.bound_box]
lo = Vector([min(p[i] for p in pts) for i in range(3)]); hi = Vector([max(p[i] for p in pts) for i in range(3)])
off = Vector((-(lo.x + hi.x) / 2, -(lo.y + hi.y) / 2, -lo.z))
root.location = off
bpy.context.view_layer.update()
dim = hi - lo
print("TRIANGULOS %d  OBJETOS %d  MALLAS %d  DIM %.3f x %.3f x %.3f m" % (tris, len([o for o in objs if o]), len(meshes), dim.x, dim.y, dim.z))

# textos dentro del .blend: exportar con Alt+P e instrucciones
t = bpy.data.texts.new("Exportar AR")
t.write(
    "# Alt+P con el mouse sobre este texto: exporta el .glb y el .usdz de la pagina.\n"
    "import bpy, sys, importlib\n"
    "sys.path.insert(0, bpy.path.abspath('//scripts'))\n"
    "import ar_exportar; importlib.reload(ar_exportar)\n"
    "ar_exportar.exportar(bpy.path.abspath('//../../Multimedia/Genesys_AR'), 'Genesys_Robotic_Hand')\n")
t = bpy.data.texts.new("LEEME")
t.write(open(os.path.join(SCRIPTS, "LEEME_animaciones.txt"), encoding="utf-8").read())
sc = bpy.context.scene; sc.render.fps = 30; sc.frame_start, sc.frame_end = 1, 140
# vistas 3D encuadradas sobre la mano (las de fábrica miran desde ~18 m y la mano mide 0,47 m)
for scr in bpy.data.screens:
    for area in scr.areas:
        if area.type == "VIEW_3D":
            sp = area.spaces[0]; sp.clip_start, sp.clip_end = 0.001, 100
            sp.region_3d.view_location = (0, 0, 0.26); sp.region_3d.view_distance = 0.9
if arm:
    arm.select_set(True); bpy.context.view_layer.objects.active = arm
bpy.ops.wm.save_as_mainfile(filepath=BLEND, compress=True)
print("BLEND", BLEND, "%.1f MB" % (os.path.getsize(BLEND) / 1e6))

ar_exportar.exportar(OUT, NAME, prueba=os.environ.get("AR_PRUEBA"))
