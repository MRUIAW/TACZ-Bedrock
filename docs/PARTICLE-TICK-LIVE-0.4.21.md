# Tick observer live evidence — 0.4.21

Observed 2026-11-04 in hi2, after integrated dev commit `92e1287`.
Client DLL SHA256: `60B3E096FEF3DD16F52222363C57CC728BDE9E2CBBBE3B9F239A50E2E6E01465`.
Integrated client Release build and 451 tests / 1,253,020 assertions passed.
Only client binaries/manifest were deployed; main-instance manifest remains disabled.

Source: hi2 `logs/latest.log`, world loaded at 14:22:17.538;
status at 14:23:22.009 reports `boundaryHook=true`, world=3, pack=1.
User ran one stream, window 1, from 14:23:33.286 to 14:23:43.286.

| Observation | Result |
| --- | --- |
| Requests / API returns / observed appends | 8 / 8 / 8 |
| API errors / missing initializers | 0 / 0 |
| API mean / maximum | 5.2875 / 8.5 microseconds |
| Initializer delay mean / maximum | 516.9875 / 573.7 microseconds |
| Tick enter / exit / normal returns | 2044 / 2044 / 2044 |
| Initializer enter / exit | 8 / 8 |
| Render enter / exit | 2044 / 2044 |
| Overlap / cross-thread overlap | 8 / 0 |
| Engine fingerprints / unfinished / lock contention | 1 / 0 / 0 |
| Dropped observations | 3774 |
| First-clock / paused / tick errors | 0 / 0 / 0 |

Sampled tick, render and token-1 initializer share engine fingerprint
`14659374716165600432` and thread hash `5013317133086912661`.
The token-1 initializer has `overlap=true crossThread=false`: it is nested
inside an observed tick on the same thread. This is not evidence of a race.

The 4096 accepted-call limit was reached about 5.2 seconds into the window
(2044 ticks + 2044 renders + 8 initializers). Subsequent calls were dropped;
the summary therefore does not cover the entire ten-second interval.
The last sampled tick at 14:23:38.292 reports sequence 1945.
Normal returns count engine calls, not 20 Hz game ticks or proven distinct
simulation steps. No paused or first-clock call was observed in this window.

These results establish that the authorized hook runs and that observed
probe initialization occurs within the tick boundary. They do not establish
exclusion of all native writers/getter cache mutations, absence of outstanding
jobs after tick return, or engine lifetime identity across address reuse.
`E=unread P=unread drain=unknown` remains the result. Probe `leases=0` is
diagnostic bookkeeping, not proof of native emitter reclamation.

Next investigation: inspect the matched Windows tick's task submission/join
and return paths plus create/clear/getter-cache access contracts. No additional
hook or getter read is authorized by this observation. Repeating the same
stream alone cannot resolve the missing contracts. Production caps, distance
policy and AWP first-segment behavior are unchanged.

## Follow-up disposition

The bounded tick-contract and owner-contract investigations completed on
2026-11-04. The current tick-tail E/P getter route is blocked and investigation
of adjacent scheduling calls has stopped. The engine is owned by the proxy's
unique_ptr; renderer NonOwner references and their validity flag provide no
proven access lease. No common writer/cache exclusion contract or usable
engine/scope generation contract was established. This is a missing proof,
not evidence that the game itself has a concurrency defect or particle leak.

Direct actual-emitter destruction observation remains a design candidate,
not a ready implementation: it lacks a supported typed destructor resolver,
stable token association, and scope invalidation coverage. An additional hook
would require user approval after those prerequisites are made concrete;
RVA installation is not approved. Destruction of associated emitters would
also be a weaker acceptance target than aggregate E/P continuously zero,
and would not by itself distinguish natural expiry from clear/teardown.

No further stream run or sampling-budget change is requested. Production smoke
integration and AWP remain unfinished; visual acceptance is retained separately.
Full offline reports and hashed evidence are under the approved temp directory:
`particle-probe-evidence/tick-contract-20261104/REPORT.md` and
`particle-probe-evidence/owner-contract-20261104/REPORT.md`.
