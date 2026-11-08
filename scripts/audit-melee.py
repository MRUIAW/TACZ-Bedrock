"""Read-only melee metadata audit. Never builds, executes Lua, or writes into packs.

python scripts/audit-melee.py --reference-root F:/MyProject/Minecraft/TaCZ-Bedrock/_reference --gunpacks <directory>
Counts are index-based; known blade IDs are reviewed classifications, not a melee-field heuristic.
"""
import argparse
from collections import Counter
import json
import math
from pathlib import Path
import re


# Reviewed blade weapons; two additional melee weapons use the same shoot mechanism.
BLADES = {
    "cyber_armorer:mantis_blade", "cyber_armorer:mantis_blade_maxtac",
    "sfms:katana", "sfms:sword_life",
}
MELEE_ITEMS = BLADES | {"sfms:emergency_baton", "sfms:trident_dea"}


def load(path):
    text = path.read_text(encoding="utf-8-sig")
    # Preserve strings/URLs; accept the JSONC, trailing commas and positive numeric
    # literals found in this input set. This is NOT the production Gson parser.
    text = re.sub(r'"(?:\\.|[^"\\])*"|//[^\r\n]*|/\*[\s\S]*?\*/',
                  lambda m: m[0] if m[0].startswith('"') else " ", text)
    text = re.sub(r'"(?:\\.|[^"\\])*"|,\s*(?=[}\]])|(?<=[\[:,])\s*\+(?=\d)',
                  lambda m: m[0] if m[0].startswith('"') else " ", text)
    return json.loads(text)


def resource(pack, identifier, kind):
    ns, name = identifier.split(":", 1)
    return pack / "data" / ns / kind / (name + ".json")


def span(rows, *keys):
    values = []
    for row in rows:
        obj = row["data"]
        for key in keys:
            obj = obj.get(key) if isinstance(obj, dict) else None
        if isinstance(obj, (int, float)) and not isinstance(obj, bool) and math.isfinite(obj):
            values.append(obj)
    return f"{min(values):g}..{max(values):g} (n={len(values)})" if values else "absent"


def audit(label, pack):
    rows, errors = [], []
    for index in sorted(pack.glob("data/*/index/guns/**/*.json")):
        try:
            info = load(index)
            data_path = resource(pack, info["data"], "data/guns")
            data = load(data_path)
            ns = index.relative_to(pack / "data").parts[0]
            name = index.relative_to(pack / "data" / ns / "index/guns").with_suffix("").as_posix()
            rows.append({"id": ns + ":" + name, "index": str(index), "file": str(data_path),
                         "type": info.get("type"), "data": data})
        except (OSError, ValueError, KeyError) as error:
            errors.append({"file": str(index), "error": str(error)})
    print(f"\n## {label}: {len(rows)} readable indexes, {len(errors)} index errors")
    counts = Counter()
    for row in rows:
        data = row["data"]
        melee = data.get("melee")
        blade = row["id"] in MELEE_ITEMS
        counts["blade_subset"] += row["id"] in BLADES
        counts["melee_items"] += blade
        counts["other_items"] += not blade
        counts["melee_object"] += isinstance(melee, dict)
        counts["melee_missing_or_null"] += melee is None
        for key in ("default", "bayonet", "stock", "melee_cooldown"):
            counts["melee." + key] += isinstance(melee, dict) and key in melee
        counts["top.melee_cooldown"] += "melee_cooldown" in data
        counts["melee.damage"] += isinstance(melee, dict) and "damage" in melee
        active = isinstance(melee, dict) and isinstance(melee.get("default"), dict)
        counts["melee_item_default"] += blade and active
        counts["other_default"] += not blade and active
        counts["stock_animation"] += active and melee["default"].get("animation_type", "melee_push") == "melee_stock"
        counts["push_animation"] += active and melee["default"].get("animation_type", "melee_push") == "melee_push"
    print(json.dumps(dict(counts), ensure_ascii=True, sort_keys=True))
    print("| indexes | melee items (blade subset) | ordinary guns with default | melee objects | default | stock animation | push animation |")
    print("|---:|---:|---:|---:|---:|---:|---:|")
    print(f"| {len(rows)} | {counts['melee_items']} ({counts['blade_subset']}) | {counts['other_default']} | "
          f"{counts['melee_object']} | {counts['melee.default']} | {counts['stock_animation']} | {counts['push_animation']} |")
    for prefix in (("melee",), ("melee", "default")):
        print(" | ".join([".".join(prefix)] + [f"{key}={span(rows, *prefix, key)}"
              for key in ("distance", "cooldown", "damage", "range_angle", "knockback", "prep")]))
    defaults = [r for r in rows if isinstance(r["data"].get("melee"), dict)
                and isinstance(r["data"]["melee"].get("default"), dict)]
    totals = [(r["data"]["melee"].get("distance", 1) + r["data"]["melee"]["default"].get("distance", 1),
               r["data"]["melee"].get("cooldown", 1) + r["data"]["melee"]["default"].get("cooldown", 0))
              for r in defaults]
    if totals:
        print(f"effective default distance={min(x[0] for x in totals):g}..{max(x[0] for x in totals):g}; "
              f"cooldown={min(x[1] for x in totals):g}..{max(x[1] for x in totals):g}")
    print("reviewed melee items:", ", ".join(r["id"] for r in rows if r["id"] in MELEE_ITEMS) or "none")
    print("melee object without default:", ", ".join(r["id"] for r in rows
          if isinstance(r["data"].get("melee"), dict) and not isinstance(r["data"]["melee"].get("default"), dict)) or "none")
    print("all index IDs:", ", ".join(r["id"] for r in rows))
    print("name/ammo/short-life candidates (manual review, not automatic classification):")
    for row in rows:
        data = row["data"]
        text = " ".join(str(data.get(k, "")) for k in ("script", "ammo")) + " " + row["id"]
        life = data.get("bullet", {}).get("life", 100)
        if re.search(r"katana|mantis|knife|blade|sword|melee|axe|fist", text, re.I) or (isinstance(life, (int, float)) and life < .25):
            print(json.dumps({"id": row["id"], "type": row["type"], "file": Path(row["file"]).name,
                              "script": data.get("script"), "ammo": data.get("ammo"),
                              "life": life, "has_melee_object": isinstance(data.get("melee"), dict)}, ensure_ascii=True))
    attachments = []
    for path in sorted(pack.glob("data/*/data/attachments/**/*.json")):
        try:
            data = load(path)
            if isinstance(data.get("melee"), dict):
                attachments.append({"file": path.name, "melee": data["melee"]})
        except (OSError, ValueError) as error:
            errors.append({"file": str(path), "error": str(error)})
    print("standalone melee attachment files:", ", ".join(a["file"] for a in attachments) or "none")
    for key in ("distance", "cooldown", "damage", "range_angle", "knockback", "prep"):
        values = [a["melee"][key] for a in attachments
                  if isinstance(a["melee"].get(key), (int, float))
                  and not isinstance(a["melee"][key], bool) and math.isfinite(a["melee"][key])]
        print(f"attachment {key}: {min(values):g}..{max(values):g} (n={len(values)})" if values else f"attachment {key}: absent")
    exclusive = [(row["id"], name) for row in rows
                 for name, data in (row["data"].get("exclusive_attachments") or {}).items()
                 if isinstance(data, dict) and isinstance(data.get("melee"), dict)]
    print("exclusive melee entries:", json.dumps(exclusive, ensure_ascii=True))
    for error in errors:
        print("ERROR", json.dumps(error, ensure_ascii=True))
    print(f"total read errors (indexes and attachments): {len(errors)}")
    return len(errors)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reference-root", type=Path, required=True)
    parser.add_argument("--gunpacks", type=Path, required=True)
    args = parser.parse_args()
    errors = 0
    for version in ("1.1.8", "1.2.0"):
        pack = args.reference_root / ("TACZ-" + version) / "src/main/resources/assets/tacz/custom/tacz_default_gun"
        if not pack.is_dir():
            parser.error(f"missing reference: {pack}")
        errors += audit("reference " + version, pack)
    if not args.gunpacks.is_dir():
        parser.error("gunpacks must exist")
    for pack in sorted(args.gunpacks.iterdir()):
        if pack.is_dir() and (pack / "gunpack.meta.json").is_file():
            errors += audit(pack.name, pack)
    if errors:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
