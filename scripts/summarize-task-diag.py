#!/usr/bin/env python3
"""Summarize opt-in server [taskdiag] lines; Python 3, no dependencies."""

import argparse
import re
from collections import OrderedDict

# tests/ScriptTaskTimingTests.cpp, 20 TPS / phase 0..49ms, nested 600/8000/7000/8000.
MODEL_FINAL_MS = {1: (2871, 2920), 2: (2050, 2099)}
# Mode 2: ScriptTaskTimingTests output, pumpmodel mode=2 end=0 stage=4.
# Missing pump_mode is a legacy 0.4.55 log and means mode 1.
ANSI = re.compile(r"\x1b\[[0-?]*[ -/]*[@-~]")
FIELD = re.compile(r"([\w]+)=([^\s]+)")


def summarize(lines, out=print):
    chains = OrderedDict()
    gaps = []
    malformed = 0
    for line in lines:
        line = ANSI.sub("", line)
        if "[taskdiag] " not in line:
            continue
        payload = line.split("[taskdiag] ", 1)[1].strip()
        event = payload.split(" ", 1)[0]
        fields = dict(FIELD.findall(payload))
        if event == "tick_gap":
            gaps.append(fields.get("gap_ms", "?"))
            continue
        if "chain" not in fields:
            malformed += 1
            continue
        chain = chains.setdefault(fields["chain"], {"shoot": {}, "tasks": OrderedDict(), "shots": [], "budget": False})
        if event == "shoot":
            chain["shoot"] = fields
        elif event == "task_create":
            chain["tasks"].setdefault(fields.get("task", "?"), {"create": {}, "fires": []})["create"] = fields
        elif event == "task_fire":
            chain["tasks"].setdefault(fields.get("task", "?"), {"create": {}, "fires": []})["fires"].append(fields)
        elif event == "shoot_once":
            chain["shots"].append(fields)
        elif payload.startswith("budget exceeded"):
            chain["budget"] = True
    for cid, chain in chains.items():
        shoot = chain["shoot"]
        mode = shoot.get("pump_mode", "1")
        out(f"chain={cid} shooter={shoot.get('shooter', '?')} gun={shoot.get('gun', '?')} wall_ms={shoot.get('wall_ms', '?')} triggerTs={shoot.get('triggerTs', '?')} pump_mode={mode}")
        out("task parent req_delay_ms elapsed_ms over_ms since_shoot_ms ticks")
        for tid, task in chain["tasks"].items():
            create = task["create"]
            for fire in task["fires"] or [{}]:
                values = [tid, create.get("parent", "?"), fire.get("req_delay_ms", create.get("delay_ms", "?")),
                          fire.get("elapsed_ms", "pending"), fire.get("over_ms", "?"), fire.get("since_shoot_ms", "?"), fire.get("ticks", "?")]
                out(" ".join(values))
        out("shoot_once task spread_idx since_shoot_ms")
        for index, shot in enumerate(chain["shots"], 1):
            out(f"{index} {shot.get('task', '?')} {shot.get('spread_idx', '-')} {shot.get('since_shoot_ms', '?')}")
        # Identify the complete parent chain; never mistake heavy1/light for heavy2.
        final = None
        for tid, task in chain["tasks"].items():
            current = tid
            for delay in (8000, 7000, 8000, 600):
                node = chain["tasks"].get(current, {})
                create = node.get("create", {})
                if create.get("delay_ms") != str(delay):
                    break
                current = create.get("parent")
            else:
                shots = [s for s in chain["shots"] if s.get("task") == tid]
                if current == "0" and len(shots) >= 2:
                    try:
                        final = max(int(s["since_shoot_ms"]) for s in shots)
                    except (KeyError, ValueError):
                        pass
        bounds = MODEL_FINAL_MS.get(int(mode)) if mode in ("1", "2") else None
        if chain["budget"]:
            out("INCOMPLETE: budget exceeded; later events may be missing")
        if bounds is None:
            out(f"final={final if final is not None else '?'}ms: unknown pump_mode={mode}; no model comparison")
        else:
            low, high = bounds
            if final is None:
                out(f"final: no complete trident heavy2 chain; model_mode_{mode}={low}..{high}ms")
            else:
                relation = "within" if low <= final <= high else ("above" if final > high else "below")
                out(f"final={final}ms model_mode_{mode}={low}..{high}ms {relation} model mode {mode} delta_to_max={final-high:+d}ms")
        out("")
    out(f"tick_gap count={len(gaps)} gap_ms={','.join(gaps) or '-'} malformed={malformed} chains={len(chains)}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", nargs="?", default="logs/console.txt")
    args = parser.parse_args()
    with open(args.log, encoding="utf-8-sig", errors="replace") as source:
        summarize(source)


if __name__ == "__main__":
    main()
