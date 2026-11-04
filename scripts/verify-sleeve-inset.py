"""Offline production-vertex / level-zero sampling controls, no GPU claims.

python scripts/verify-sleeve-inset.py <probe.json> <old-evidence> <vanilla-skins> <report.json>
Reuses the prior Java oracle's face layout and original production export, plus
the repository PNG reader. 128px controls use nearest 2x copies, not native captures.
"""
import json
import math
from pathlib import Path
import runpy
import sys

project = Path(__file__).resolve().parents[1]
probe, evidence, skins, destination = map(Path, sys.argv[1:])
helpers = runpy.run_path(str(project / "scripts/analyze-decal-sampling.py"))
old_argv = sys.argv
sys.argv = ["analyze-arm-sleeve.py", str(project)]
faces = runpy.run_path(str(evidence / "analyze-arm-sleeve.py"))["faces"]
sys.argv = old_argv
entries = json.loads(probe.read_text())
old = json.loads((evidence / "production-arm-vertices.json").read_text())
report = {"scope": "Offline level-zero bilinear; 128px images are nearest 2x controls; no GPU/screenshot acceptance",
          "synthetic": [], "cuffs": [], "seams": [], "selective_edge_oracle": [], "compression": []}

def uv_at(vertices, s, t, packed):
    weights = ((1-s)*(1-t), s*(1-t), s*t, (1-s)*t)
    return [sum(weights[k] * (vertices[k]["uv_words"][axis]/65535 if packed
                             else vertices[k]["uv"][axis]) for k in range(4)) for axis in range(2)]

def footprint(uv, size, rect):
    x, y = (v*size-.5 for v in uv)
    ix, iy = math.floor(x), math.floor(y)
    fx, fy = x-ix, y-iy
    return sum((fx if dx else 1-fx)*(fy if dy else 1-fy)
               for dy in (0, 1) for dx in (0, 1)
               if not (rect[0] <= ix+dx < rect[2] and rect[1] <= iy+dy < rect[3]))

def sample_float(pixels, size, uv):
    x, y = (v*size-.5 for v in uv)
    ix, iy = math.floor(x), math.floor(y)
    fx, fy = x-ix, y-iy
    return [sum(pixels[min(size-1,max(0,iy+dy))*size+min(size-1,max(0,ix+dx))][c]
                *(fx if dx else 1-fx)*(fy if dy else 1-fy) for dy in (0,1) for dx in (0,1)) for c in range(4)]

index = {(e["size"], e["left"], e["slim"], e["sleeve"], e["inset"]): e for e in entries}
for e in entries:
    original = next(o for o in old if all(o[k] == e[k] for k in ("left", "slim", "sleeve")))
    if not e["sleeve"] or e["inset"] == 0:
        assert e["vertices"] == original["vertices"]  # all fields and packed words
    for v, o in zip(e["vertices"], original["vertices"]):
        assert v["pos"] == o["pos"] and v["normal"] == o["normal"]
    if not e["sleeve"]:
        continue
    size = e["size"]
    row = {k: e[k] for k in ("size", "left", "slim", "inset")}
    row.update(samples=0, float_leaks=0, packed_leaks=0, min_margin_texels=1,
               max_margin_texels=0, max_packed_leak_weight=0)
    for face, rect64 in enumerate(faces(e["left"], e["slim"]).values()):
        scale = size/64
        rect = (min(rect64[0],rect64[2])*scale, min(rect64[1],rect64[3])*scale,
                max(rect64[0],rect64[2])*scale, max(rect64[1],rect64[3])*scale)
        vertices = e["vertices"][face*4:face*4+4]
        if e["inset"]:
            record = {k:e[k] for k in ("size", "left", "slim")}
            record["face"] = list(faces(e["left"],e["slim"]))[face]
            record["original_texels"] = [rect[a+2]-rect[a] for a in range(2)]
            record["packed_retained_fraction"] = [
                (max(v["uv_words"][a] for v in vertices)-min(v["uv_words"][a] for v in vertices))
                /65535*size/record["original_texels"][a] for a in range(2)]
            report["compression"].append(record)
        for packed in (False, True):
            for k in range(4):
                uv = [vertices[k]["uv_words"][a]/65535 if packed else vertices[k]["uv"][a] for a in range(2)]
                for a in range(2):
                    margin = min(uv[a]*size-rect[a], rect[a+2]-uv[a]*size)
                    row["min_margin_texels"] = min(row["min_margin_texels"], margin)
                    row["max_margin_texels"] = max(row["max_margin_texels"], margin)
                    if e["inset"]: assert margin >= .5
            for s in range(33):
                for t in range(33):
                    leak = footprint(uv_at(vertices, s/32, t/32, packed), size, rect)
                    row["samples"] += 1
                    row["packed_leaks" if packed else "float_leaks"] += leak > 0
                    if packed: row["max_packed_leak_weight"] = max(row["max_packed_leak_weight"], leak)
                    if e["inset"]: assert leak == 0
    report["synthetic"].append(row)

for name, slim in (("steve", False), ("alex", True)):
    width, height, original_pixels = helpers["png_rgba"](skins / (name + ".png"))
    assert width == height == 64
    for size in (64, 128):
        scale = size//64
        pixels = [original_pixels[(y//scale)*64+x//scale] for y in range(size) for x in range(size)]
        for left in (False, True):
            before = index[size,left,slim,True,0]["vertices"]
            after = index[size,left,slim,True,.5]["vertices"]
            rects = list(faces(left,slim).items())
            sleeve_pixels = set()
            for _,r in rects:
                sleeve_pixels.update((x,y) for y in range(min(r[1],r[3])*scale,max(r[1],r[3])*scale)
                                     for x in range(min(r[0],r[2])*scale,max(r[0],r[2])*scale))
            selective = []
            for face,(label,r) in enumerate(rects):
                x0,x1 = sorted((r[0]*scale,r[2]*scale))
                y0,y1 = sorted((r[1]*scale,r[3]*scale))
                edges = {"u_min": [(x0-1,y) for y in range(y0,y1)],
                         "u_max": [(x1,y) for y in range(y0,y1)],
                         "v_min": [(x,y0-1) for x in range(x0,x1)],
                         "v_max": [(x,y1) for x in range(x0,x1)]}
                selected = [edge for edge,coords in edges.items() if any(
                    (x,y) not in sleeve_pixels and 0<=x<size and 0<=y<size and pixels[y*size+x][3]
                    for x,y in coords)]
                selective.append(dict(face=label,edges=selected))
            report["selective_edge_oracle"].append(dict(skin=name,size=size,left=left,
                selected_edges=sum(len(x["edges"]) for x in selective),total_edges=24,faces=selective))
            cuff_y = 55 if left else 39
            for face in (0,1,4,5):
                label, r = rects[face]
                # Same geometric point that previously addressed the original colored-row
                # center. Also include every original column center across that row.
                old_quad, new_quad = before[face*4:face*4+4], after[face*4:face*4+4]
                t = (cuff_y+.5-r[1])/(r[3]-r[1])
                colors = []
                for x in range(min(r[0],r[2])*scale, max(r[0],r[2])*scale):
                    s = (r[2]-(x+.5)/scale)/(r[2]-r[0])
                    colors.append((sample_float(pixels,size,uv_at(old_quad,s,t,True)),
                                   sample_float(pixels,size,uv_at(new_quad,s,t,True))))
                center_old = sample_float(pixels,size,uv_at(old_quad,.5,t,True))
                center_new = sample_float(pixels,size,uv_at(new_quad,.5,t,True))
                # Locate the new unquantized row center on the geometric face.
                y0, y1 = new_quad[0]["uv"][1]*64, new_quad[3]["uv"][1]*64
                new_t = (cuff_y+.5-y0)/(y1-y0)
                report["cuffs"].append(dict(skin=name,size=size,left=left,face=label,
                    old_center_rgba=center_old,new_same_point_rgba=center_new,
                    max_abs_rgba_change=[max(abs(b[c]-a[c]) for a,b in colors) for c in range(4)],
                    old_row_face_fraction=t,new_row_face_fraction=new_t,
                    peak_at_new_row_center=sample_float(pixels,size,uv_at(new_quad,.5,new_t,True))))
            # Geometrically shared side edges; compare old/new actual pixel colors
            # at the original cuff-row geometry, where default sleeves are visible.
            max_jump = {"before": [0]*4, "after": [0]*4}
            max_alpha_all_edges = {"before": 0, "after": 0}
            for label, vertices in (("before",before),("after",after)):
                edges = {}
                for face in range(6):
                    quad = vertices[face*4:face*4+4]
                    for a,b in ((0,1),(1,2),(2,3),(3,0)):
                        pa,pb = tuple(quad[a]["pos"]),tuple(quad[b]["pos"])
                        key = tuple(sorted((pa,pb)))
                        ordered = (quad[a],quad[b]) if pa < pb else (quad[b],quad[a])
                        edges.setdefault(key,[]).append(ordered)
                for key,pair in edges.items():
                    assert len(pair) == 2
                    for j in range(193):
                        a = j/192
                        values = []
                        for edge in pair:
                            uv = [(edge[0]["uv_words"][c]*(1-a)+edge[1]["uv_words"][c]*a)/65535 for c in range(2)]
                            values.append(sample_float(pixels,size,uv))
                        diffs = [abs(values[0][c]-values[1][c]) for c in range(4)]
                        max_alpha_all_edges[label] = max(max_alpha_all_edges[label],diffs[3])
                        # RGB discontinuity only where both sides have visible cloth.
                        if min(values[0][3],values[1][3]) > 1:
                            max_jump[label] = [max(x,y) for x,y in zip(max_jump[label],diffs)]
            report["seams"].append(dict(skin=name,size=size,left=left,
                max_visible_edge_rgba_jump=max_jump,max_alpha_jump_all_edges=max_alpha_all_edges))

destination.write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
fixed = [r for r in report["synthetic"] if r["inset"]]
print(json.dumps({"meshes":len(entries), "fixed_face_samples":sum(r["samples"] for r in fixed),
    "fixed_float_leaks":sum(r["float_leaks"] for r in fixed),
    "fixed_packed_leaks":sum(r["packed_leaks"] for r in fixed),
    "min_margin":min(r["min_margin_texels"] for r in fixed),
    "max_margin":max(r["max_margin_texels"] for r in fixed),"report":str(destination)},indent=2))
