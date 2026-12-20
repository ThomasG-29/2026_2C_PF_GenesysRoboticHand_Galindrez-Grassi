# Exporta las mallas de Genesys V1.iam desde el Inventor abierto (solo lectura) para la página de AR.
# Uso: python ar_export_inventor.py <carpeta_salida> [tolerancia_cm]
# Salida: una .npz por pieza (vértices en mm, normales, triángulos por grupo de color) + scene.json
# con la matriz de cada ocurrencia visible (traslación en mm).
import sys, os, re, json, time, collections
import numpy as np
import pythoncom
from win32com.client import gencache, CastTo

OUT = sys.argv[1]
TOL = float(sys.argv[2]) if len(sys.argv) > 2 else 0.01  # cm
os.makedirs(OUT, exist_ok=True)
# Piezas chicas o de compra con mucho detalle: tolerancia más gruesa (cm) para bajar triángulos.
# MR106 aparece 34 veces y a 0,01 cm sumaba casi un tercio del modelo.
TOL_PIEZA = {"MR106": 0.04, "Micro Servo": 0.03, "PCA9685": 0.03, "Baquelita": 0.03,
             "Arduino voltage": 0.03, "ESP32": 0.03, "JIS B 1521 689": 0.03, "6702": 0.03}
TOL_BASE = TOL

app = gencache.EnsureDispatch(pythoncom.GetActiveObject("Inventor.Application").QueryInterface(pythoncom.IID_IDispatch))
asm = None
for i in range(1, app.Documents.Count + 1):
    d = app.Documents.Item(i)
    if d.FullFileName.lower().endswith("genesys v1.iam"):
        asm = CastTo(d, "AssemblyDocument")
if asm is None:
    sys.exit("Genesys V1.iam no está abierto en Inventor")

def safe(n): return re.sub(r'[^A-Za-z0-9_\-]+', '_', n)[:60]

# La clave de grupo lleva el nombre de la apariencia: las "Suave - Negro/Rojo" no exponen
# generic_diffuse y si no se mezclarían en el mismo gris 128,128,128.
def appcolor(a):
    try:
        v = CastTo(a.Item("generic_diffuse"), "ColorAssetValue").Value
        return (v.Red, v.Green, v.Blue)
    except Exception:
        return (128, 128, 128)

def facets(obj):
    r = obj.CalculateFacets(TOL)  # (VertexCount, FacetCount, coords cm, normals, indices)
    co = np.asarray(r[2], dtype=np.float64).reshape(-1, 3) * 10.0
    no = np.asarray(r[3], dtype=np.float64).reshape(-1, 3)
    ix = np.asarray(r[4], dtype=np.int64).reshape(-1, 3)
    if ix.size and ix.min() == 1:
        ix = ix - 1
    return co, no, ix

parts, occs = {}, []

def export_part(doc):
    key = doc.FullDocumentName
    if key in parts:
        return parts[key]
    global TOL
    TOL = next((t for k, t in TOL_PIEZA.items() if k in doc.DisplayName), TOL_BASE)
    p = CastTo(doc, "PartDocument")
    groups = collections.defaultdict(list)
    colors = {}
    for b in p.ComponentDefinition.SurfaceBodies:
        if not b.Visible:
            continue
        fa = {}
        for f in b.Faces:
            a = f.Appearance; fa.setdefault(a.DisplayName, a)
        if len(fa) == 1:
            a = list(fa.values())[0]; c = appcolor(a); k = "c_%d_%d_%d__%s" % (c + (safe(a.DisplayName),))
            colors[k] = [a.DisplayName, c]; groups[k].append(facets(b))
        else:
            for f in b.Faces:
                a = f.Appearance; c = appcolor(a); k = "c_%d_%d_%d__%s" % (c + (safe(a.DisplayName),))
                colors[k] = [a.DisplayName, c]
                try: groups[k].append(facets(f))
                except Exception as e: print("face fail", doc.DisplayName, e)
    V, N, T, G = [], [], [], []
    vo = 0
    for gi, (k, lst) in enumerate(groups.items()):
        for co, no, ix in lst:
            V.append(co); N.append(no); T.append(ix + vo)
            G.append(np.full(len(ix), gi, dtype=np.int32)); vo += len(co)
    fn = safe(doc.DisplayName.replace(".ipt", "")) + "_%d.npz" % len(parts)
    if V:
        np.savez_compressed(os.path.join(OUT, fn), v=np.vstack(V).astype(np.float32),
                            n=np.vstack(N).astype(np.float32), t=np.vstack(T).astype(np.int32),
                            g=np.concatenate(G))
    ntri = int(sum(len(t) for t in T))
    parts[key] = {"file": fn if V else None, "name": doc.DisplayName,
                  "groups": list(groups.keys()), "colors": colors, "tris": ntri}
    print("part %-45s tris %7d" % (doc.DisplayName, ntri), flush=True)
    return parts[key]

def walk(coll, path=()):
    for o in coll:
        if o.Suppressed or not o.Visible:
            continue
        if o.DefinitionDocumentType == 12291:  # subensamble
            walk(o.SubOccurrences, path + (o.Name,))
        else:
            doc = o.Definition.Document
            pr = export_part(doc)
            m = o.Transformation
            M = [[m.Cell(r, c) for c in range(1, 5)] for r in range(1, 5)]
            for r in range(3): M[r][3] *= 10.0  # cm -> mm
            occs.append({"name": o.Name, "path": list(path) + [o.Name], "part": doc.FullDocumentName, "file": pr["file"],
                         "partname": pr["name"], "M": M})

t = time.time()
walk(asm.ComponentDefinition.Occurrences)
json.dump({"tol_cm": TOL, "parts": parts, "occs": occs},
          open(os.path.join(OUT, "scene.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=1)
tot = sum(parts[o["part"]]["tris"] for o in occs)
print("done: %d piezas, %d ocurrencias, %d triángulos en escena, %.1f s" % (len(parts), len(occs), tot, time.time() - t))
