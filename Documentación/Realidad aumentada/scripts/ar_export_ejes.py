# Exporta los ejes de las relaciones de coincidencia entre cilindros (articulaciones) y las matrices de cada subensamble.
# Uso: python ar_export_ejes.py <salida.json>
import pythoncom, json, sys
from win32com.client import gencache, CastTo
app = gencache.EnsureDispatch(pythoncom.GetActiveObject("Inventor.Application").QueryInterface(pythoncom.IID_IDispatch))
asm = [CastTo(app.Documents.Item(i), "AssemblyDocument") for i in range(1, app.Documents.Count+1) if app.Documents.Item(i).FullFileName.lower().endswith("genesys v1.iam")][0]
TYPES = ["InsertConstraint","MateConstraint","FlushConstraint","AngleConstraint","TangentConstraint","RotateRotateConstraint","RotateTranslateConstraint","TransitionalConstraint"]
def ctype(c):
    return {100666368:"Insert",100665856:"Mate",100665088:"Angle",100666624:"RotRot"}.get(c.Type, str(c.Type))
def geom_axis(e):
    if e is None: return None
    try:
        g = e.Geometry
    except Exception: return None
    for cls in ["Circle","Cylinder","Line","LineSegment","Arc3d"]:
        try:
            x = CastTo(g, cls)
            if cls in ("Circle","Arc3d"):
                c, n = x.Center, x.Normal; return {"k":cls,"p":[c.X*10,c.Y*10,c.Z*10],"d":[n.X,n.Y,n.Z],"r":x.Radius*10}
            if cls == "Cylinder":
                c, n = x.BasePoint, x.AxisVector; return {"k":cls,"p":[c.X*10,c.Y*10,c.Z*10],"d":[n.X,n.Y,n.Z],"r":x.Radius*10}
            if cls in ("Line","LineSegment"):
                try: c, n = x.RootPoint, x.Direction
                except Exception: c, n = x.StartPoint, x.Direction
                return {"k":cls,"p":[c.X*10,c.Y*10,c.Z*10],"d":[n.X,n.Y,n.Z]}
        except Exception: pass
    return {"k": "other"}
out = {}
seen = set()
def dump(doc, label):
    cd = doc.ComponentDefinition; L = []
    for c in cd.Constraints:
        if c.Suppressed: continue
        t = ctype(c); d = {"name": c.Name, "type": t}
        try: d["o1"] = c.OccurrenceOne.Name
        except Exception: d["o1"] = None
        try: d["o2"] = c.OccurrenceTwo.Name
        except Exception: d["o2"] = None
        if t == "RotRot":
            try:
                rr = CastTo(c, "RotateRotateConstraint"); d["ratio"] = rr.Ratio.Expression; d["forward"] = rr.ForwardDirection
            except Exception as e: d["err"] = str(e)
        a1 = geom_axis(getattr(c, "EntityOne", None)); a2 = geom_axis(getattr(c, "EntityTwo", None))
        if a1 and a1.get("d") or a2 and a2.get("d") or t == "RotRot":
            d["a1"] = a1; d["a2"] = a2; L.append(d)
    out[label] = {"file": doc.FullFileName, "constraints": L}
    for o in cd.Occurrences:
        if o.DefinitionDocumentType == 12291 and not o.Suppressed:
            sub = CastTo(o.Definition.Document, "AssemblyDocument")
            if sub.FullFileName not in seen:
                seen.add(sub.FullFileName); dump(sub, sub.DisplayName)
dump(asm, "TOP")
# transformaciones de cada instancia de subensamble (top-level)
inst = []
for o in asm.ComponentDefinition.Occurrences:
    if o.DefinitionDocumentType == 12291 and not o.Suppressed:
        m = o.Transformation; M = [[m.Cell(r,c) for c in range(1,5)] for r in range(1,5)]
        for r in range(3): M[r][3] *= 10
        inst.append({"name": o.Name, "doc": o.Definition.Document.DisplayName, "M": M})
out["_instances"] = inst
json.dump(out, open(sys.argv[1], "w", encoding="utf-8"), ensure_ascii=False, indent=1)
for k,v in out.items():
    if k.startswith("_"): continue
    print("==", k, len(v["constraints"]))
    for d in v["constraints"]:
        def s(a): return "-" if not a else (a["k"] + ("" if "d" not in a else " p=(%.1f,%.1f,%.1f) d=(%.2f,%.2f,%.2f)" % tuple(a["p"]+a["d"])))
        print("  %-6s %-16s %-28s %-28s %s | %s %s" % (d["type"], d["name"], d["o1"], d["o2"], s(d["a1"]), s(d["a2"]), d.get("ratio","")))
