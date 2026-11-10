"""Summarize read-only per-target melee diagnostics from a BDS console log."""
import argparse
from collections import Counter
from pathlib import Path
import re

ANSI = re.compile(r"\x1b\[[0-?]*[ -/]*[@-~]")
PREFIX = re.compile(r"\[meleediag\]\s+(target budget|target|resolve)\s+")
KEYS = re.compile(r"([A-Za-z][A-Za-z0-9_]*)=([^\s]+)")
STAGES = ("aabb", "inner", "angle", "los", "hit")
HINTS = {"inner": "贴脸，r<L", "angle": "夹角超半角，检查朝向或眼位"}


def parse(lines):
    records, malformed = [], 0
    for text in lines:
        text = ANSI.sub("", text)
        match = PREFIX.search(text)
        if not match:
            continue
        row = dict(KEYS.findall(text[match.end():]))
        row["kind"] = match.group(1)
        try:
            if int(row["sequence"]) <= 0:
                raise ValueError("sequence")
            if row["kind"] == "target":
                if row["stage"] not in STAGES:
                    raise ValueError("stage")
                for field in ("r", "degrees", "L", "halfAngle"):
                    float(row[field])  # nan is an intentional diagnostic value
                row["target"]
        except (KeyError, ValueError):
            malformed += 1
            continue
        records.append(row)
    return records, malformed


def summarize(lines, emit=print):
    records, malformed = parse(lines)
    swings = {}
    for row in records:
        # Existing request/accept uses requestSequence; target/resolve uses the
        # server actionSequence. Group only the latter, preserving file order.
        key = row["sequence"]
        swing = swings.setdefault(key, {"gun": "unknown", "targets": [], "resolve": None, "budget": False})
        if "gun" in row:
            swing["gun"] = row["gun"]
        if row["kind"] == "target":
            swing["targets"].append(row)
        elif row["kind"] == "resolve":
            swing["resolve"] = row
        else:
            swing["budget"] = True
    emit(f"swings={len(swings)} malformed={malformed}")
    emit("gun\tsequence\ttarget\tstage\tr\tdegrees\tL\thalfAngle\thint")
    counts = Counter()
    for sequence, swing in swings.items():
        for row in swing["targets"]:
            counts[row["stage"]] += 1
            emit("\t".join([swing["gun"], sequence, row["target"], row["stage"]]
                           + [row[k] for k in ("r", "degrees", "L", "halfAngle")]
                           + [HINTS.get(row["stage"], "")]))
        if not swing["targets"]:
            emit(f"{swing['gun']}\t{sequence}\t-\tno_target_rows\t-\t-\t-\t-\t")
        result = swing["resolve"]
        if result:
            emit(f"resolve sequence={sequence} targets={result.get('targets', '?')} "
                 f"hit={result.get('hit', '?')} damaged={result.get('damaged', '?')} "
                 f"overflow={result.get('overflow', '?')}")
        else:
            emit(f"resolve sequence={sequence} missing")
        if swing["budget"]:
            emit(f"sequence={sequence} target budget: 目标行已截断，统计仅覆盖已记录目标")
    emit("observed stages (记录目标数): " + " ".join(f"{stage}={counts[stage]}" for stage in STAGES))
    emit("observed failures: " + " ".join(f"{stage}={counts[stage]}" for stage in STAGES if stage != "hit"))
    if any(s["budget"] for s in swings.values()):
        emit("截断后的目标未计入失败统计；resolve 汇总保留整次结算计数。")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", nargs="?", type=Path, default=Path("logs/console.txt"))
    args = parser.parse_args()
    with args.log.open(encoding="utf-8-sig", errors="replace") as source:
        summarize(source)


if __name__ == "__main__":
    main()
