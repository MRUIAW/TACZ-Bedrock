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
KEYS = re.compile(r"([A-Za-z][A-Za-z0-9_/.-]*)=([^\s]+)")
TRIAL_PREFIX = re.compile(r"\[crawl-trial\]")
INTENT_PREFIX = re.compile(r"\[crawl-intent\]")
COMMON = ("side", "phase", "world", "life", "dim", "runtime", "subId", "revision",
          "sequence", "localMonotonicMs", "serverTick", "clientCompletedTick",
          "packetInputTick", "currentUpdateTick", "replayTick")
FIELDS = ("start", "stop", "currentStart", "currentStop", "rawCrawl", "crawl", "swim", "sneak",
          "unblockedStand", "unblockedSneak", "unblockedCrawl", "aabbHeight", "eyeFromAabbMin",
          "actionsRaw", "candidateStart32", "candidateStop33", "tryRequest", "tryInjected", "tryRevision", "trySequence", "tryHold")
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


def parse_trial_events(lines):
    events = []
    for index, text in enumerate(lines, 1):
        text = ANSI.sub("", text)
        match = TRIAL_PREFIX.search(text)
        if match:
            row = dict(KEYS.findall(text[match.end():]))
            row["line"] = index
            events.append(row)
    # One client process only; these milliseconds are never compared to BDS.
    return sorted(events, key=lambda r: (number(r.get("localMonotonicMs")) or 0, r["line"]))


def no_injection_reason(key, following):
    if key is None:
        return "key-not-reached-module"
    if not truth(key.get("enabled")):
        return "trial-disabled"
    if not truth(key.get("eligible")):
        components = [name for name in ("conflict", "textboxFocused") if truth(key.get(name))]
        if number(key.get("modifiers")) not in (None, 0):
            components.append("modifiers")
        if not truth(key.get("inGameplay")):
            components.append("inGameplay")
        return "eligible=false:" + (",".join(components) or key.get("gateReason", "unavailable"))
    if not truth(key.get("scope.valid")):
        return "scope-invalid:" + key.get("scopeInvalid", "unavailable")
    cleared = next((r for r in following if r.get("event") == "key-event" and r.get("pending") == "none"
                    and (not truth(r.get("eligible")) or not truth(r.get("scope.valid")))), None)
    if cleared:
        return no_injection_reason(cleared, []) + ":cleared-on-later-key-event"
    skips = [r for r in following if r.get("event") == "skip"]
    # Prefer the terminal invalidation to earlier incidental non-Auth packets.
    for reason in ("scope-invalid", "scope-mismatch", "sender-mismatch", "subId-mismatch", "nativeStop-deferred", "non-auth-input"):
        row = next((r for r in reversed(skips) if r.get("reason") == reason), None)
        if row:
            return reason + (":" + row.get("scopeInvalid", "unavailable") if reason == "scope-invalid" else "")
    if key.get("pending") == "none":
        return "no-pending"
    return "pending-without-auth-input-evidence"


def intent_events(lines, emit):
    events = []
    for index, text in enumerate(lines, 1):
        text = ANSI.sub("", text)
        match = INTENT_PREFIX.search(text)
        if match:
            row = dict(KEYS.findall(text[match.end():]))
            row["line"] = index
            events.append(row)
    emit(f"intent-events count={len(events)} clock=process-local-only")
    for row in events:
        emit("  " + " ".join(f"{key}={value}" for key, value in row.items() if key != "line"))
    groups = defaultdict(list)
    for row in events:
        if row.get("side") == "server":
            groups[tuple(row.get(k) for k in ("world", "runtime", "dim", "subId", "sequence"))].append(row)
    if not groups:
        emit("intent=no-intent reason=no-server-evidence evidence=observed-log-only")
    for scope, rows in groups.items():
        label, reason = "no-intent", "no-owned-write-evidence"
        readbacks = [r for r in rows if r.get("event") == "readback"]
        # A single positive readback does not establish persistence. A cleared
        # readback is evidence even when the executor rewrites true afterward.
        if any(r.get("nextTickCrawl") in ("false", "0") for r in readbacks):
            label, reason = "cleared-by-engine", "next-tick-readback-false"
        else:
            held = [number(r.get("serverTick")) for r in readbacks if truth(r.get("nextTickCrawl"))]
            held = sorted(set(t for t in held if t is not None))
            longest = run = 0
            previous = None
            for current in held:
                run = run + 1 if previous is not None and current == previous + 1 else 1
                longest = max(longest, run)
                previous = current
            if longest >= 20:
                label, reason = "held", "20-consecutive-next-tick-readbacks"
            elif any(r.get("event") == "reject" or
                     (r.get("event") == "execute" and r.get("canCrawl") in ("false", "0")) for r in rows):
                label, reason = "rejected-by-checks", next((r.get("reason", "unavailable") for r in rows if r.get("event") == "reject" or r.get("canCrawl") in ("false", "0")), "unavailable")
            elif readbacks or any(r.get("write") == "true" for r in rows):
                reason = "insufficient-consecutive-readback-evidence"
        emit(f"intent={label} reason={reason} world={scope[0]} runtime={scope[1]} dim={scope[2]} subId={scope[3]} sequence={scope[4]} evidence=observed-log-only")
        if any((number(r.get("suppressed")) or 0) > 0 for r in rows):
            emit("intent-events warning=logs-suppressed missing-lines-do-not-prove-engine-clearing-or-rejection")


def trial_events(events, records, emit):
    emit(f"trial-events count={len(events)} clock=client-local-only")
    for row in events:
        emit("  " + " ".join(f"{k}={v}" for k, v in row.items() if k != "line"))
    # Each command starts a new bounded observation session, including repeated 1.
    sessions = []
    for row in events:
        if row.get("event") == "try" and row.get("action") == "on":
            sessions.append([])
        if sessions:
            sessions[-1].append(row)
    for session in sessions:
        summaries = [r for r in session if r.get("event") == "summary"]
        lossy = any(number(r.get("suppressed")) not in (None, 0) for r in summaries)
        has_injected_count = any((number(r.get("injected")) or 0) > 0 for r in session)
        keys = [i for i, r in enumerate(session) if r.get("event") == "key-event" and truth(r.get("down"))]
        if not keys:
            if not any(r.get("event") == "inject" for r in session) and not has_injected_count:
                reason = "events-suppressed" if lossy else "key-not-reached-module"
                emit(f"trial=no-injection reason={reason} tryRevision={session[0].get('revision')} evidence=observed-log-only")
        for pos, index in enumerate(keys):
            key = session[index]
            following = session[index + 1:keys[pos + 1] if pos + 1 < len(keys) else len(session)]
            if key.get("edge") in ("false", "0"):
                # Auto-repeat is already in the timeline; it does not define a
                # new request or truncate the preceding request's evidence.
                continue
            next_edge = next((j for j in keys[pos + 1:] if session[j].get("edge") not in ("false", "0")), len(session))
            following = session[index + 1:next_edge]
            injected = any(r.get("event") == "inject" for r in following)
            injected = injected or any(truth(r.get("tryInjected")) and r.get("tryRevision") == key.get("revision")
                                       and r.get("trySequence") == key.get("trySequence")
                                       and r.get("runtime") == key.get("runtime") and r.get("world") == key.get("world")
                                       for r in records)
            if not injected:
                reason = no_injection_reason(key, following)
                if lossy and has_injected_count:
                    emit(f"trial=inconclusive reason=injection-records-suppressed tryRevision={key.get('revision')} trySequence={key.get('trySequence')}")
                    continue
                emit(f"trial=no-injection reason={reason} tryRevision={key.get('revision')} trySequence={key.get('trySequence')} keyMs={key.get('localMonotonicMs')} evidence=observed-log-only")
        if lossy:
            emit("trial-events warning=logs-suppressed no-injection-means-no-recorded-injection-check-summary-counters")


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


def trials(records, malformed, emit, wait, events=()):
    """Match process-local scopes independently, then correlate by input tick.

    Durations use consecutive serverTick samples, not a stale currentUpdate tick.
    A native Stop is deliberately retained and can explain accepted-cleared.
    """
    sent = sorted((r for r in records if r.get("side") == "client" and r.get("phase") == "send-post"
                   and truth(r.get("tryInjected")) and r.get("tryRequest") == "enter"),
                  key=lambda r: number(r["sequence"]))
    # Independent trial injection is evidence even with diag disabled. It cannot
    # establish acceptance without the original paired probe state/summary.
    for event in events:
        if event.get("event") != "inject" or event.get("request") != "enter":
            continue
        if any(r.get("runtime") == event.get("runtime") and r.get("tryRevision") == event.get("revision")
               and r.get("trySequence") == event.get("trySequence") for r in sent):
            continue
        sent.append(dict(event, side="client", kind="input", phase="trial-inject", sequence=str(event["line"]),
                         tryInjected="true", tryRequest="enter", tryRevision=event.get("revision"),
                         trySequence=event.get("trySequence"), dim=event.get("dim", "unavailable"),
                         life="unavailable", start="true"))
    seen = set()
    for start in sent:
        key = (local_scope(start), start["revision"], start["runtime"], start.get("tryRevision"), start.get("trySequence"))
        if key in seen:
            continue  # repeated hold injections belong to one C request
        seen.add(key)
        anchor = tick(start)
        result, reason, delay, duration = "inconclusive", "missing-matched-receive", None, None
        receives = [r for r in records if r.get("phase") == "received-pre-native" and r["runtime"] == start["runtime"]
                    and r["dim"] == start["dim"] and r["subId"] == start["subId"] and tick(r) == anchor
                    and truth(r.get("start")) and not truth(r.get("stop"))]
        if anchor is not None and len(receives) == 1 and truth(start.get("start")):
            received = receives[0]
            scoped = [r for r in records if r["runtime"] == start["runtime"] and
                      (local_scope(r), r["revision"]) in ((local_scope(start), start["revision"]), (local_scope(received), received["revision"]))]
            summaries = [r for r in scoped if r["kind"] == "summary" and r["phase"] == "summary"]
            clean = not malformed and all(any(r["side"] == side for r in summaries) for side in ("server", "client"))
            clean = clean and all(number(r.get(k)) is not None for r in summaries for k in ("attempted", "emitted", "suppressed", "dropped"))
            clean = clean and all(number(r.get(k)) in (None, 0) for r in summaries for k in ("suppressed", "dropped", "globalDropped", "summaryDropped"))
            clean = clean and not any(r.get(k) in ("false", "0") for r in scoped if r["kind"] != "summary" for k in ("identityMatch", "installed"))
            server = sorted((r for r in scoped if r["side"] == "server" and r["kind"] == "state"), key=lambda r: number(r["sequence"]))
            baseline = [r for r in server if number(r["sequence"]) < number(received["sequence"])]
            samples = [r for r in server if number(r["sequence"]) > number(received["sequence"])]
            # Bound observations by the next explicit trial request or scope end.
            later = [tick(r) for r in scoped if r["side"] == "client" and r["phase"] == "send-post" and truth(r.get("tryInjected"))
                     and number(r["sequence"]) > number(start["sequence"]) and
                     (r.get("tryRequest") == "exit" or r.get("trySequence") != start.get("trySequence")) and tick(r) is not None]
            if later:
                samples = [r for r in samples if tick(r) is not None and tick(r) < min(later)]
            reason = "incomplete-window"
            if clean and baseline and baseline[-1].get("crawl") in ("false", "0") and samples:
                chain = [baseline[-1]] + samples
                ticks = [number(r.get("serverTick")) for r in chain]
                inputs = [tick(r) for r in samples]
                continuous = all(t is not None for t in ticks + inputs)
                continuous = continuous and all(b == a + 1 for a, b in zip(ticks, ticks[1:]))
                continuous = continuous and all(a <= b for a, b in zip(inputs, inputs[1:]))
                continuous = continuous and all(r.get("crawl") in ("true", "1", "false", "0") for r in samples)
                reason = "gaps-replay-or-unavailable"
                if continuous:
                    first = next((i for i, r in enumerate(samples) if truth(r.get("crawl"))), None)
                    if first is None:
                        reason = "observation-too-short"
                        if inputs[-1] >= anchor + wait:
                            result, reason = "rejected", "no-server-crawl-within-window"
                    else:
                        delay = inputs[first] - anchor
                        reason = "acceptance-outside-window"
                        if 0 <= delay <= wait:
                            cleared = next((i for i in range(first + 1, len(samples)) if not truth(samples[i].get("crawl"))), None)
                            end = cleared if cleared is not None else len(samples) - 1
                            duration = number(samples[end]["serverTick"]) - number(samples[first]["serverTick"])
                            reason = "held-less-than-20-or-cleared-after-2"
                            if duration >= 20:
                                result, reason = "accepted-held", "server-crawl-at-least-20-ticks"
                            elif cleared is not None and duration <= 2:
                                result, reason = "accepted-cleared", "server-cleared-within-2-ticks"
        emit(f"trial={result} tryRevision={start.get('tryRevision')} trySequence={start.get('trySequence')} runtime={start['runtime']} packetInputTick={anchor} waitTicks={wait} acceptedAfterInputTicks={delay} heldServerTicks={duration} reason={reason}")


def summarize(lines, emit=print, context=4, trial_wait=40):
    lines = list(lines)
    intent_events(lines, emit)
    records, malformed = parse(lines)
    events = parse_trial_events(lines)
    trial_events(events, records, emit)
    trials(records, malformed, emit, trial_wait, events)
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
    parser.add_argument("--trial-wait", type=int, default=40, help="input ticks allowed for trial acceptance/rejection (at least 20)")
    args = parser.parse_args()
    if args.context < 0:
        parser.error("--context must be nonnegative")
    if args.trial_wait < 20:
        parser.error("--trial-wait must be at least 20")
    lines = args.server.read_text(encoding="utf-8-sig").splitlines() + args.client.read_text(encoding="utf-8-sig").splitlines()
    summarize(lines, context=args.context, trial_wait=args.trial_wait)


if __name__ == "__main__":
    main()
