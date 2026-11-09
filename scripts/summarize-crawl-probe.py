"""Read-only crawl probe timeline. Python 3, UTF-8; no third-party modules.

Ticks are aligned by packetInputTick only, never by process-local milliseconds.
Labels are candidates describing correlations, not causal/gameplay conclusions.
"""
import argparse
from collections import defaultdict
from pathlib import Path
import re

ANSI = re.compile(r"\x1b\[[0-?]*[ -/]*[@-~]")
PREFIX = re.compile(r"\[crawl-probe-(input|state|summary)\]")
KEYS = re.compile(r"([A-Za-z][A-Za-z0-9_/]*)=([^\s]+)")
COMMON = ("side", "phase", "world", "life", "dim", "runtime", "subId", "revision",
          "sequence", "localMonotonicMs", "serverTick", "clientCompletedTick",
          "packetInputTick", "currentUpdateTick", "replayTick")
FIELDS = ("start", "stop", "currentStart", "currentStop", "rawCrawl", "crawl", "swim", "sneak",
          "unblockedStand", "unblockedSneak", "unblockedCrawl", "aabbHeight", "eyeFromAabbMin",
          "actionsRaw", "candidateStart32", "candidateStop33")
LABELS = {
    "prediction-request-confirmation": ("客户端预测/请求与服务端状态变化相关", "不能证明 start 单独足够或排除服务端独立推导"),
    "request-refusal": ("收到 start 后服务端未降低姿态且本人同步仍为 false 的候选", "不能归因于开阔地或某一资格；send 不证明交付"),
    "server-recompute": ("本观察窗口未见 start 而服务端改变姿态的重算候选", "缺样/其他原生动作/初始同步/上一 tick 未排除，不能断言不使用 AuthInput"),
    "automatic-stand": ("允许站立时 stop 与起身相关，自动起身可能妨碍保持", "不能排除所有无新 hook 的主动方案"),
    "blocked-stop": ("低顶收到 stop 后仍低姿态的碰撞安全拒绝候选", "不能据此强清 flag 或撑大 AABB"),
    "geometry-prediction-gap": ("flag 与几何/眼位可能不同步", "单次采样相位、发送/动画不能证明物理失败或预测因果"),
    "transient-actions-unobserved": ("包有 40/41 而采样 actions 为零，瞬态动作可能不在该相位可见", "不能断言无 action 路径；doIntentTick 须另批"),
    "insufficient-positive-control": ("有效输入/原生转换阳性或完整窗口不足", "不能判 SDK/原生 crawl 不可用或开阔地注入能否保持"),
}


def number(value):
    try:
        return int(value)
    except (ValueError, TypeError):
        return None


def truth(value):
    return value in ("true", "1")


def known(value):
    return value not in (None, "unavailable", "absent")


def parse(lines):
    records, malformed = [], 0
    for index, text in enumerate(lines, 1):
        text = ANSI.sub("", text)
        match = PREFIX.search(text)
        if not match:
            continue
        row = dict(KEYS.findall(text[match.end():]))
        row["kind"], row["line"] = match.group(1), index
        if any(key not in row for key in COMMON) or row.get("side") not in ("server", "client"):
            malformed += 1
            continue
        if any(number(row.get(key)) is None for key in ("revision", "world", "life", "runtime", "sequence")):
            malformed += 1
            continue
        records.append(row)
    return records, malformed


def local_scope(row):
    return tuple(row.get(k) for k in ("side", "world", "life", "dim", "subId"))


def tick(row):
    # Do not substitute lastReceivedTick, serverTick, completed tick or replayTick.
    return number(row.get("packetInputTick"))


def pose(row):
    if row["kind"] != "state" or not known(row.get("crawl")):
        return None
    return tuple(row.get(k, "unavailable") for k in ("crawl", "swim", "sneak"))


def candidates(rows, before, after, complete):
    """Conservative candidate labels. Missing measurements never become false."""
    tags = []
    inputs = [r for r in rows if r["kind"] == "input"]
    received = [r for r in inputs if r["phase"] == "received-pre-native"]
    starts = [r for r in received if truth(r.get("start"))]
    stops = [r for r in received if truth(r.get("stop"))]
    server = [r for r in rows if r["side"] == "server" and pose(r) is not None]
    client = [r for r in rows if r["side"] == "client" and pose(r) is not None]
    crawls = [r for r in server if truth(r.get("crawl"))]
    changed = before is not None and after is not None and pose(before) is not None and pose(after) is not None and pose(before) != pose(after)
    sent_starts = {tick(r) for r in inputs if r["side"] == "client"
                   and r["phase"] == "send-post" and truth(r.get("start")) and tick(r) is not None}
    matched_starts = [r for r in starts if tick(r) in sent_starts]
    if (complete and matched_starts and any(truth(r.get("crawl")) for r in client)
            and any(tick(c) is not None and tick(c) >= tick(s) for s in matched_starts for c in crawls)):
        tags.append("prediction-request-confirmation")
    actor_data = [r for r in rows if r["phase"] == "actor-data-send" and r.get("ownerRuntime") == r.get("packetRuntime")]
    if (starts and server and all(r.get("crawl") in ("false", "0") for r in server)
            and len({r.get("aabbHeight") for r in server}) == 1 and all(known(r.get("aabbHeight")) for r in server)
            and any(r.get("metadataCrawl") in ("false", "0") for r in actor_data)):
        tags.append("request-refusal")
    if complete and changed and after["side"] == "server" and truth(after.get("crawl")) and received and not starts and all(r.get("currentStart") in ("false", "0") for r in server):
        tags.append("server-recompute")
    if stops and any(truth(r.get("unblockedStand")) for r in server) and any(r.get("crawl") in ("false", "0") for r in server) and crawls:
        tags.append("automatic-stand")
    if stops and any(r.get("unblockedStand") in ("false", "0") and truth(r.get("crawl")) for r in server) and any(truth(r.get("metadataCrawl")) for r in actor_data):
        tags.append("blocked-stop")
    if before and after and before.get("crawl") != after.get("crawl"):
        heights = [before.get("aabbHeight"), after.get("aabbHeight")]
        eyes = [before.get("eyeFromAabbMin"), after.get("eyeFromAabbMin")]
        if all(known(v) for v in heights + eyes) and heights[0] == heights[1] and eyes[0] == eyes[1]:
            tags.append("geometry-prediction-gap")
    states = [r for r in rows if pose(r) is not None]
    if any(truth(r.get("start")) or truth(r.get("stop")) for r in inputs) and states and all(r.get("actionsRaw") == "0" * 39 for r in states):
        tags.append("transient-actions-unobserved")
    if not complete or not inputs or not changed or not server or not client:
        tags.append("insufficient-positive-control")
    return tags


def summarize(lines, emit=print, context=4):
    records, malformed = parse(lines)
    groups = defaultdict(list)
    for row in records:
        # revision is process-local. Equal revisions are a grouping candidate;
        # require one scope per side before merging their input-tick timeline.
        if row["runtime"] != "0":
            groups[(number(row["revision"]), number(row["runtime"]))].append(row)
    emit(f"crawlprobe records={len(records)} malformed={malformed}; alignment=packetInputTick-only; labels=candidates-only")
    emit("revision is local to each process; verify paired group numbers/runtime. localMonotonicMs is never subtracted across processes.")
    for (revision, runtime), rows in sorted(groups.items()):
        scopes = {side: {local_scope(r) for r in rows if r["side"] == side} for side in ("server", "client")}
        ambiguous = any(len(s) > 1 for s in scopes.values())
        summaries = [r for r in rows if r["kind"] == "summary" and r["phase"] == "summary"]
        missing_counts = any(number(r.get(k)) is None for r in summaries
                             for k in ("attempted", "emitted", "suppressed", "dropped"))
        lossy = malformed > 0 or missing_counts or any(number(r.get(k)) not in (None, 0) for r in summaries for k in ("suppressed", "dropped", "globalDropped", "summaryDropped"))
        invalid_identity = any(r.get("identityMatch") in ("false", "0") or r.get("installed") in ("false", "0") for r in rows if r["kind"] != "summary")
        complete = not ambiguous and not lossy and not invalid_identity and all(any(s["side"] == side for s in summaries) for side in scopes)
        emit(f"revision={revision} runtime={runtime} complete={complete} ambiguousScope={ambiguous} lossy={lossy}")
        if ambiguous:
            emit("candidate=insufficient-positive-control supports=scope变化不能拼接 cannot=不能跨world/life/dim/subId对齐；拆分日志后重测")
            continue
        aligned = [r for r in rows if tick(r) is not None]
        unaligned = len(rows) - len(aligned)
        emit(f"aligned={len(aligned)} unaligned={unaligned}; server state uses currentUpdate as sampled, not ACK")
        transitions = []
        for side in ("server", "client"):
            previous = None
            # Sequence orders each process; packetInputTick may replay/backtrack.
            for row in sorted((r for r in rows if r["side"] == side), key=lambda r: number(r["sequence"])):
                if pose(row) is None:
                    continue
                if previous is not None and pose(previous) != pose(row):
                    transitions.append((previous, row))
                previous = row
        for before, after in transitions:
            anchor = tick(after)
            emit(f"transition side={after['side']} sequence={after['sequence']} packetInputTick={anchor} pose={pose(before)}->{pose(after)}")
            nearby = [r for r in aligned if anchor is not None and abs(tick(r) - anchor) <= context]
            for row in sorted(nearby, key=lambda r: (tick(r), r["side"], number(r["sequence"]))):
                values = " ".join(f"{k}={row.get(k, 'unavailable')}" for k in FIELDS)
                emit(f"  packetInputTick={tick(row)} side={row['side']} phase={row['phase']} sequence={row['sequence']} {values}")
            for tag in candidates(nearby, before, after, complete):
                support, cannot = LABELS[tag]
                emit(f"candidate={tag} supports={support} cannot={cannot}")
        if not transitions:
            support, cannot = LABELS["insufficient-positive-control"]
            emit(f"candidate=insufficient-positive-control supports={support} cannot={cannot}")
    if not groups:
        emit("no runtime-scoped crawlprobe samples; insufficient-positive-control")
    return records


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("server", type=Path, help="BDS logs/console.txt")
    parser.add_argument("client", type=Path, help="client logs/latest.log")
    parser.add_argument("--context", type=int, default=4, help="packet input ticks before/after each transition")
    args = parser.parse_args()
    if args.context < 0:
        parser.error("--context must be nonnegative")
    lines = args.server.read_text(encoding="utf-8-sig").splitlines() + args.client.read_text(encoding="utf-8-sig").splitlines()
    summarize(lines, context=args.context)


if __name__ == "__main__":
    main()
