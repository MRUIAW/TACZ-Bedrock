"""Read-only FOV audit and synthetic projection checks; never runs game or pack Lua.

python scripts/diagnose-gundist.py --reference-root F:/MyProject/Minecraft/TaCZ-Bedrock/_reference
Optional --logs-dir reads only *.log and *.log.gz in the explicitly supplied directory.
Output is derived statistics, not copied official assets or complete user logs.
"""
import argparse
from collections import Counter
import gzip
import json
import math
from pathlib import Path
import re


def load(path):
    text = path.read_text(encoding="utf-8-sig")
    # Preserve quoted strings (including URLs) while stripping JSONC comments.
    text = re.sub(r'"(?:\\.|[^"\\])*"|//[^\r\n]*|/\*[\s\S]*?\*/',
                  lambda m: m[0] if m[0].startswith('"') else " ", text)
    text = re.sub(r",\s*([}\]])", r"\1", text)
    return json.loads(text)


def effective(value):
    return 70 if value is None or value <= 0 else value


def pack_stats(reference, version):
    pack = reference / ("TACZ-" + version) / "src/main/resources/assets/tacz/custom/tacz_default_gun"
    rows = []
    for index in sorted(pack.glob("data/*/index/guns/*.json")):
        data = load(index)
        ns, name = data["display"].split(":", 1)
        display = load(pack / "assets" / ns / "display/guns" / (name + ".json"))
        rows.append({"gun": index.stem, "model_raw": display.get("model_fov"),
                     "model": effective(display.get("model_fov")),
                     "zoom_raw": display.get("zoom_model_fov"),
                     "zoom": effective(display.get("zoom_model_fov"))})
    def counts(key):
        return dict(sorted(Counter(str(r[key]) for r in rows).items()))
    return {"guns": len(rows), "model_raw": counts("model_raw"), "model_effective_120": counts("model"),
            "zoom_raw": counts("zoom_raw"), "zoom_effective_120": counts("zoom"),
            "hip_changed_if_native70": sum(r["model"] != 70 for r in rows),
            "hip_unchanged_ids": [r["gun"] for r in rows if r["model"] == 70],
            "hip_changed_ids": [r["gun"] for r in rows if r["model"] != 70]}


def project(point, fov, aspect=16/9):
    x, y, z = point
    f = 1 / math.tan(math.radians(fov / 2))
    return [f * x / (-z) / aspect, f * y / (-z)]


def matvec(matrix, vector):
    return [sum(a*b for a,b in zip(row,vector)) for row in matrix]


def projection(fov, aspect=16/9, p22=-1.00009775, p32=-.0500024408):
    f = 1 / math.tan(math.radians(fov/2))
    return [[f/aspect,0,0,0], [0,f,0,0], [0,0,p22,p32], [0,0,-1,0]]


def synthetic():
    # Deliberately hypothetical receiver/drum/muzzle points, blocks in camera space.
    points = {"receiver": (.35, -.28, -.6), "drum": (.3, -.4, -.65), "muzzle": (.05, -.04, -2.5)}
    out = {name: {str(f): project(p, f) for f in (60, 70)} for name, p in points.items()}
    ratios = {str(f): math.tan(math.radians(f/2))/math.tan(math.radians(30)) for f in (60, 65, 70, 75, 90, 110)}
    for p in points.values():
        for world in (30, 70, 110):
            item = 60
            ratio = math.tan(math.radians(item/2))/math.tan(math.radians(world/2))
            old = (p[0], p[1], p[2]*ratio)
            new = (p[0]/ratio, p[1]/ratio, p[2])
            assert all(abs(a-b) < 1e-12 for a,b in zip(project(p,item),project(old,world)))
            assert all(abs(a-b) < 1e-12 for a,b in zip(project(p,item),project(new,world)))
    # Perspective correction changes only x/y; native depth terms remain identical.
    ratio = ratios["70"]
    correction = [[ratio,0,0,0], [0,ratio,0,0], [0,0,1,0], [0,0,0,1]]
    for p in points.values():
        native = matvec(projection(70), [*p,1])
        corrected = matvec(projection(70), matvec(correction, [*p,1]))
        desired = matvec(projection(60), [*p,1])
        assert max(abs(a-b) for a,b in zip(corrected,desired)) < 1e-12
        assert native[2:] == corrected[2:]
        x70,y70 = project(p,70)
        x60,y60 = project(p,60)
        assert abs(x60-x70*ratios["70"]) < 1e-12
        assert abs(y60-y70*ratios["70"]) < 1e-12
    return {"assumptions": "hypothetical view-space points; aspect=16/9; no animations/clip/GPU",
            "java60_over_nativeX": ratios, "points_ndc": out,
            "analytic_checks": "PASS: P70*C=P60; clip z/w unchanged; radial FOV ratio; old-z/new-xy tracer compensation"}


def pkm_rest(reference):
    path = reference / "TACZ-1.2.0/src/main/resources/assets/tacz/custom/tacz_default_gun/assets/tacz/geo_models/gun/pkm_geo.json"
    bones = {b["name"]: b for b in load(path)["minecraft:geometry"][0]["bones"]}
    # These selected paths have no rest rotation; do not pretend to evaluate animation.
    for name in ("box", "muzzle_flash", "idle_view"):
        b = bones[name]
        while b:
            assert not any(b.get("rotation", [0,0,0]))
            b = bones.get(b.get("parent"))
    cube = bones["box"]["cubes"][18]
    assert not any(cube.get("rotation", [0,0,0]))
    origin, size = cube["origin"], cube["size"]
    raw = {"box_cube18_center": [o+s/2 for o,s in zip(origin,size)],
           "box_cube18_corner": [origin[0], origin[1], origin[2]+size[2]],
           "muzzle_flash_pivot": bones["muzzle_flash"]["pivot"]}
    idle = bones["idle_view"]["pivot"]
    result = {}
    for name, p in raw.items():
        v = [(idle[0]-p[0])/16, (p[1]-idle[1])/16, (p[2]-idle[2])/16]
        result[name] = {"view_blocks": v, "ndc70": project(v,70), "ndc60": project(v,60)}
    return {"assumptions": "actual PKM rest geometry, no animation/attachments/sway, aspect=16/9; corner not a screenshot match", "landmarks": result}


def logs(directory):
    result = []
    for path in sorted(directory.iterdir()):
        if not (path.name.endswith(".log") or path.name.endswith(".log.gz")):
            continue
        opener = gzip.open if path.suffix == ".gz" else open
        samples = []
        with opener(path, "rt", encoding="utf-8", errors="replace") as stream:
            for number, line in enumerate(stream, 1):
                if "[ads-projection]" not in line:
                    continue
                fields = dict(re.findall(r"(nativeFov|targetFov|modelFov|viewProgress|nativeP22|nativeP32)=([^\s]+)", line))
                samples.append({"line": number, **fields})
        if samples:
            result.append({"file": path.name, "count": len(samples),
                           "nativeFov_counts": dict(Counter(s.get("nativeFov", "absent") for s in samples)),
                           "samples": samples})
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reference-root", type=Path, required=True)
    parser.add_argument("--logs-dir", type=Path)
    args = parser.parse_args()
    result = {"packs": {v: pack_stats(args.reference_root, v) for v in ("1.1.8", "1.2.0")},
              "synthetic": synthetic(), "pkm_rest": pkm_rest(args.reference_root)}
    if args.logs_dir:
        result["logs"] = logs(args.logs_dir)
    print(json.dumps(result, ensure_ascii=True, indent=2))


if __name__ == "__main__":
    main()
