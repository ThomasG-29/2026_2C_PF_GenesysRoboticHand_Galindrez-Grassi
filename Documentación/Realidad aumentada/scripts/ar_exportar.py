# Exporta el .glb y el .usdz de la página de AR desde la escena abierta (Genesys_AR.blend).
# Se usa desde ar_build_blender.py y también desde Blender: texto "Exportar AR" del .blend, Alt+P.
#
# Animaciones: toda acción que mueva huesos del armature "Rig" (pose.bones...) se exporta con su
# nombre, que es el texto del botón en la página. Orden: el de ORDEN y después las nuevas, por nombre.
#  - .glb: una animación por acción (pistas NLA con el mismo nombre).
#  - .usdz: Quick Look admite una sola animación -> todas en secuencia, en bucle.
import bpy, os, math

ORDEN = ["Puño", "Saludo", "Pinza", "Contar", "Muñeca"]
PAUSA = 18  # cuadros entre animaciones en el .usdz

def acciones():
    acts = [a for a in bpy.data.actions
            if a.users and any(fc.data_path.startswith("pose.bones") for fc in a.fcurves)
            and not a.name.startswith("_")]
    return sorted(acts, key=lambda a: (ORDEN.index(a.name) if a.name in ORDEN else 99, a.name))

def _limpiar_nla(ad):
    for tr in list(ad.nla_tracks): ad.nla_tracks.remove(tr)

def exportar(carpeta, nombre, prueba=None):
    ctx = bpy.context
    if ctx.object and ctx.object.mode != "OBJECT":
        bpy.ops.object.mode_set(mode="OBJECT")
    arm = bpy.data.objects["Rig"]
    ad = arm.animation_data_create()
    previa = ad.action
    sc = ctx.scene; rango = (sc.frame_start, sc.frame_end)
    acts = acciones()
    print("ANIMACIONES", [a.name for a in acts])

    # ---- .glb
    ad.action = None; _limpiar_nla(ad)
    for a in acts:
        tr = ad.nla_tracks.new(); tr.name = a.name
        st = tr.strips.new(a.name, int(a.frame_range[0]), a); st.extrapolation = "NOTHING"
    glb = os.path.join(carpeta, nombre + ".glb")
    bpy.ops.export_scene.gltf(filepath=glb, export_format="GLB", use_selection=False,
                              export_yup=True, export_apply=True, export_materials="EXPORT",
                              export_draco_mesh_compression_enable=True, export_draco_mesh_compression_level=6,
                              export_animations=bool(acts), export_animation_mode="NLA_TRACKS",
                              export_optimize_animation_size=False,
                              export_optimize_animation_keep_anim_armature=True,
                              export_optimize_animation_keep_anim_object=True)

    # ---- .usdz: todas en secuencia
    _limpiar_nla(ad)
    tr = ad.nla_tracks.new(); tr.name = "Demo"
    f, marcas = 1, {}
    for a in acts:
        a0, a1 = a.frame_range
        st = tr.strips.new(a.name, f, a); st.extrapolation = "NOTHING"
        marcas[a.name] = f
        f = int(st.frame_end) + PAUSA
    sc.frame_start, sc.frame_end = 1, max(1, f - 1)
    sc.render.fps = 30
    if prueba: render_prueba(prueba, marcas)
    usdz = os.path.join(carpeta, nombre + ".usdz")
    bpy.ops.wm.usd_export(filepath=usdz, export_materials=True, generate_preview_surface=True,
                          export_normals=True, export_uvmaps=False, convert_orientation=True,
                          export_global_up_selection="Y", export_global_forward_selection="NEGATIVE_Z",
                          export_lights=False, export_cameras=False, evaluation_mode="RENDER",
                          export_armatures=False, export_animation=bool(acts))

    # ---- dejar la escena como estaba, lista para editar
    _limpiar_nla(ad); ad.action = previa
    sc.frame_start, sc.frame_end = rango
    for ext in (".glb", ".usdz"):
        fn = os.path.join(carpeta, nombre + ext)
        print("%s  %.1f MB" % (os.path.basename(fn), os.path.getsize(fn) / 1e6))
    return marcas

def render_prueba(carpeta, marcas):
    """Renders Workbench de cada animación cada 0,5 s, de frente y de costado (para revisar sin abrir Blender)."""
    os.makedirs(carpeta, exist_ok=True)
    sc = bpy.context.scene
    eng = sc.render.engine
    sc.render.engine = "BLENDER_WORKBENCH"; sc.display.shading.color_type = "MATERIAL"
    sc.render.resolution_x, sc.render.resolution_y = 480, 640
    cam = bpy.data.objects.new("_cam_prueba", bpy.data.cameras.new("_cam_prueba")); sc.collection.objects.link(cam)
    cam.data.type = "ORTHO"; cam.data.ortho_scale = 0.36; prev_cam = sc.camera; sc.camera = cam
    vistas = {"frente": ((0, -1, 0.33), (math.radians(90), 0, 0)),
              "costado": ((1, 0, 0.33), (math.radians(90), 0, math.radians(90)))}
    acts = {a.name: a for a in bpy.data.actions}
    for nombre, f0 in marcas.items():
        dur = int(acts[nombre].frame_range[1] - acts[nombre].frame_range[0])
        for f in range(0, dur + 1, 15):
            sc.frame_set(f0 + f)
            for v, (loc, rot) in vistas.items():
                cam.location = loc; cam.rotation_euler = rot
                sc.render.filepath = os.path.join(carpeta, "%s_%04.1f_%s.png" % (nombre, f / 30, v))
                bpy.ops.render.render(write_still=True)
    sc.camera = prev_cam; bpy.data.objects.remove(cam); sc.render.engine = eng
