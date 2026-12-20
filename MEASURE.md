# Compare two play sessions

The [offline report](tools/balance_report/report.py) reads local copies of Forager Couch logs. It needs Python 3.9 or newer and no third-party packages. It never starts Forager, writes to the logs or contacts a server.

## Run it

The 2.0 party alpha enables **Measure play** by default. To switch it off, press **View** on controller 2, use **LB / RB** to reach page three and change **Measure play** with the D-pad. Save with **A** or **B**. The alpha keeps this preference separately in `party-measure.txt`. A 1.3 installation retains its own preference and starts with measurement off.

The meter records local counts about once per simulated minute, or when the roster, mode, combat rules or XP pace change. It counts eligible player steps on islands and in the four supported dungeons. The Void, room changes and death can interrupt a sample. Save and return to the title for a final partial interval. An abrupt exit may lose an unfinished interval.

After quitting Forager, copy the relevant `coop_native_<number>.log` files from the game folder to a separate test folder. Keep the originals private and keep track of which run is which. From the project root in PowerShell, use your own filenames in place of these examples.

```powershell
python tools/balance_report/report.py .\runs\solo.log .\runs\together.log
python tools/balance_report/report.py --samples .\runs\together.log
python tools/balance_report/report.py --json .\runs\together.log > results.json
python tools/balance_report/test_report.py
```

You can also pass a directory. Only files matching `*coop_native_*.log` in that directory are included, in filename order. Each log has a separate numbered report. The header includes the mod build when the log contains a recognized version label. The output omits filenames and free-form log messages.

## Compare players in the party alpha

The text report shows the team totals and a line for each player. In JSON, look at `groups[].participants` for each player's `total` and `perActiveMinute`. XP belongs to the whole party.

- `players` is the party size. The report keeps distinct rosters separate. For example, P1/P2/P3 and P1/P3/P4 each have three people. Their `roster` values differ because each seat contributes its own number, 1, 2, 4 or 8 respectively for P1 through P4. All four together give 15.
- Each player has `hits`, `damage`, `scaled`, `bossHits` and `bossDamage` for direct melee. Damage counts HP lost and excludes overkill. The team report also tracks `meals`, `falls`, `revives` and `pickups`.
- Meals cover quick eating and the private food controls. The original full-screen menu can consume items outside these counters. The helper gets credit for a revive. A lethal hit can bypass the rescue window.
- Pickups count collection callbacks. A nearby guest can retry the same drop over many frames before it disappears. One callback can also represent a stack. Use inventory changes to measure actual yield. The team total includes pickups where the game did not identify a player, so it can exceed the sum of the player lines.
- Player labels follow local seats. If you hand the same controller to someone else, the report still counts the same seat. No names or accounts are recorded in these stats.

## Read the numbers

- **Activity** uses `couch: stats` rows, when present. Each row describes a separate interval. Divide each total by the combined active steps and multiply by 3,600 for the rate per simulated minute at 60 steps per second. Short intervals have proportionally less weight. Solo, co-op, pace, preset and available counters are grouped separately.
- **XP** shows base XP and the award passed to the game before its bonuses. Pace 0 means normal, 1 means 50% more effort and 2 means 80% more effort. Compare `xpAward` per active minute between otherwise matched runs. For example, 110 in co-op versus 100 solo means 10% more team XP in the same simulated time. These example numbers are hypothetical.
- **Combat** covers confirmed direct melee hits on enemies. In the raw rows, P2 uses `hits` and `damage`. P1 uses `p1Hits` and `p1Damage` where available. Arrows, rod casts and other sources are outside these counters. The totals cannot establish overall party damage or each player's percentage of a kill.
- **Adjusted hits** are the subset of damaging melee hits where the mod reduced the input to the native attack. Divide `p1Scaled` by `p1Hits` and `p2Scaled` by `hits` when the denominator is positive. These counts cannot determine the precise HP saved by the modifier after native calculations.
- **Boss melee** uses `p1BossHits`, `p2BossHits`, `p1BossDamage` and `p2BossDamage`. These are subsets of the melee totals across seven known boss types. Keep distinct encounters in separate logs for comparisons.
- **Legacy counters** cover P2 meals, P1 rescue windows, P2 downs, co-op revives and pickup callbacks. A fatal hit that bypasses the rescue window can go uncounted. A single pickup can contain several items. An event count cannot establish how many resources spawned.
- **Raw events** such as helping a partner and P2 boss hits are listed independently. Never add those counts to stats. Logs from 1.2 lack stats rows, so their rates are unavailable. A missing event may reflect a gap in logging. A player can also revive someone who fell in a previous run.
- **Legacy P2 boss HP loss** sums only HP decreases recorded inside individual P2 hits, clipped at zero remaining HP. These raw events can include ranged attacks. It ignores intervening HP changes and untyped targets. It cannot establish who landed the killing blow, how long the fight lasted or how much damage P1 dealt.

Use `--samples` to see each stats row or `--json` for all parsed samples and summaries. Truncated or invalid stats rows are skipped with their line numbers. Diagnostic markers flag some prepared encounters. Their absence does not prove a normal run.

## How much XP came from mining rods?

On an automated island the XP pace setting can have a smaller effect than you expect. Recognized mining rod awards pass through at full value. Newer logs show this breakdown in solo and co-op, including normal pace.

| Report field | Meaning |
| --- | --- |
| `rodAwards` | Number of positive XP callbacks matched to a lethal mining rod hit |
| `rodXp` | Matched rod XP already included in both `xpBase` and `xpAward` |
| `otherBase`, `otherAward` | All remaining XP before and after the pace setting, including any missed rod matches |
| `rodSharePercent` in JSON | Matched rod XP divided by total awarded XP across the group, or `null` if no XP was awarded |

For example, suppose a minute contains 90 base XP from matched rods and 90 from other activities. At +80% effort, the report could show 90 rod XP and 50 other XP for a total of 140. The rods supplied 64.29% of the award. Compare **otherAward per minute** to see how quickly the rest of play advances the team. Compare **xpAward per minute** to see the combined result.

The matcher checks the same island, resource and destruction event on the hit step or the next eligible step. It keeps up to 64 recent marks. Late, overwritten or unrecognized matches can remain in other XP. A zero count means no matches were observed. It cannot prove a player mined everything by hand. Older windows without these counters remain separate and have no breakdown.

## Potion and growth observations

During co-op the normal development DLL can report P1 [potion candidates](BUFFS.md) and the first check at which a candidate was inactive. The separate [study build](SPAWNING.md) also groups resource script calls by mode, caller, result and object. A cap means the trace is incomplete. Both features require Measure play. The growth study is excluded from the packaged DLL.

## Make a fair comparison

1. Use copies of the same disposable island at the same stage, with the same equipment, skills, supplies and automation. Keep diagnostic overrides and natural play in separate runs.
2. Compare equal active time on the same task. Try one solo run and one co-op run, then repeat in reverse order. Record play style separately for two people fighting together versus one fighting while the other builds.
3. Change one modifier at a time. Compare several matched pairs before drawing conclusions. Record actual supplies remaining and boss outcomes separately. No log can tell you whether combat felt tedious or whether one player had to wait for the other.
