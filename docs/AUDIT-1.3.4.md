# Forager Couch 1.3.4-dev follow-up audit

> Historical findings from 1.3.4-dev. See [the fixes, live retests and limits in 1.3.5-dev](AUDIT-1.3.5.md).

[Source examined](https://github.com/Knaapman/forager-couch/commit/66d286f0eb3b2af1a6e77dc9f3403cb193a03d02) · [Run the probes](../tools/audit134/run.py) · [Previous Steam playtest](../TESTS.md)

**Keep this build in testing.** The most visible problem is a mismatch between the A icon and the object it activates. The highest stakes are shared spending and a P2 session that can remain unsaved. If you see *P2 save off*, check the active Steam profile and reopen the island before playing on. Release A if a warning disappears.

A fresh GitHub checkout built the Windows DLL, controller checker and 180-file ZIP. All 528 groups in 17 offline suites passed. Recovery, packaging, the controller self-test, 16 balance-report tests and seven catalogue tests passed too. The new experiments target situations those checks missed.

**Evidence limits.** The 38 numbered cases below include controls and several ways to trigger the same issue. They exercise mod code with simulated game objects, input and rendering. P12 and P13 include the mod’s controller filtering and HUD. These results tell us what the code does under the stated conditions. They cannot establish how often those conditions occur in Steam. This pass did not launch the game, use physical pads or load any player saves.

## Fix first

| Cases | Observation | Acceptance check |
| --- | --- | --- |
| P02 | After switching aim from a chicken to an NPC, the A icon stayed over the chicken for up to four tested ticks. Pressing A immediately selected the NPC. Both agreed at tick five. | Change aim every frame. A should act on the displayed target or wait for a fresh prompt. |
| P01, P11, P12 | Both players could spend 11 coins on slots with the last three warning draws missing. With P2’s full input path, 56 warnings appeared before ambient text hid the rest. A longer interruption reset the meter but holding A could still restart slots, a shrine or a door. | Require the matching warning on the preceding frame. After interruption, require release and a fresh press. |
| P06, P13 | A second press sent the open command to a key chest while its warning was hidden. The fixture records dispatch only. | Hide the second prompt, press A and confirm zero open commands. Then restore visibility and retry. |
| C05 | A missing account or partial profile marker on the first frame left P2 saving disabled even after verification recovered before joining. The warning appeared. Changing a synthetic stack from 21 to 42 produced no recovery copy. The old 21 remained intact. | Retry verification before joining an untouched session. Never assign unverified changes to a different profile. |
| C01 | An already connected pad pressing Start and RT together joined, moved and spent an arrow during discovery and reward cards. A normal full menu blocked joining. | Block the first gameplay frame under every protected card and consume held input until release. |
| R7–R10 | Rare food could be confirmed across focus changes, while holding A or after switching from separate to shared bags. R9b let P1 arm a P2-only serving, then eat it with one more LT after the switch. A and Start together also ate an ordinary serving. | Bind confirmation to actor, item, ownership, bag mode and focus. Require a clean input and recheck availability. |

Relevant code includes [interaction selection and warnings](../native/src/couch_items.cpp#L620), [HUD suppression](../native/src/couch_home.cpp#L548), [session binding](../native/src/couch_save.cpp#L629), [join handling](../native/src/couch.cpp#L772) and [Supplies](../native/src/couch_supplies.h#L41).

## More controller and menu cases

- **P03, P04** — An unsupported NPC blocked a ready chicken. A door disabled by P1’s open panel blocked a usable NPC. Removing the door restored the NPC prompt. Rank usable neighbours first.
- **P07–P09** — At 45 pixels from a museum pedestal, a bobbing bundle showed A but did nothing. Both paths agreed at 44. Crossing an exit left a bookcase icon active. A thawed key kept the old fire hint for at least one tick. Share range, anchor, exit and state checks between display and use.
- **P05, P10** — P1 taking a stack silently blocked P2 starting a shrine hold. A and X together still rang a puzzle bell. Decide which mixed inputs are intentional and explain blocked actions.
- **C03** — Reconnecting after 290 exhaustion ticks cleared ice and delayed hunger damage. After 20 more frames P2 had three hearts versus two in the connected control. Preserve the same player’s timers on a short reconnect.
- **C07** — Interrupting settings after changing XP pace left the new value active and the old one saved. Closing with B persisted the change. Make both paths consistent.

## Faults that need a live reachability check

These deliberately alter engine responses or event order. Prioritize payment and recovery safeguards even if the faults are rare.

| Cases | Injected condition and outcome |
| --- | --- |
| R1 | A rejected withdrawal plus an unreadable final count looked like a one-to-zero debit. In three separate trials a meal, fairy revive or arrow authorization succeeded while one unit remained. Validate numeric counts and the actual debit before granting effects. |
| R2, R6, R11 | A vault-first debit reduced P2’s share despite an unchanged backpack. A malformed quantity erased a share. In shared mode, P1 eating the last berry left a P2 share of one. Reacquiring a berry before the next reconciliation could give it to P2. |
| R3–R5 | A knockout inside payment allowed food to restore P2 from zero. Invalid nutrition data passed a rare item to the original handler. Alternate caller paths also forwarded actions as designed. Native consumption and ownership still need observation. |
| C02, C04, C06 | A simulated replacement host on room change renewed a two-second P2 rescue to twelve. With the same host it continued at 1.98. A missing slot sample cleared either rescue. Forcing updates in the skill room also changed rescue state. Verify real transitions and distinguish a new world from a temporary interruption. |
| L01–L03 | For either player, a failed balance read just after paying left 70 of 100 coins with no island. An unreadable ownership result after spawning refunded all 30 coins despite an island appearing, with no explicit save. A failed spawn plus a five-coin callback left 75. Distinguish an unknown outcome from a confirmed failure before refunding or retrying. |
| L05, L06 | After the initial land quote, suppressing the buyer’s last four panel draws while keeping the partner warning visible allowed payment. Moving only the right stick also allowed payment. Check whether these inputs and draw paths should cancel the hold. |

The ordinary land purchase and failed-spawn refund controls (L00, L04) ended at 70 with an island and 100 without one. The existing missed-partner-warning test still blocked payment. Two simultaneous meals, competition for a last serving and a stale transfer after a native meal also behaved correctly in the controls.

Inspect [bag accounting](../native/src/couch_bag.cpp#L87), [native meals](../native/src/couch_meals.cpp#L40), [party continuity](../native/src/couch.cpp#L803), [interrupted settings](../native/src/couch_home.cpp#L337) and [land settlement](../native/src/couch_land.cpp#L218).

## Remaining P2 coverage

A read-only [object catalogue](../tools/catalogue/README.md) check against Steam 4.1.9 found 327 objects. Among 156 classified entries, 30 are independent, 45 shared, 71 need verification and ten lack a mapped P2 route. The ten are bed, Void Portal, signpost, obelisk, locomotive, Sleeping Statue, Blood Altar, Slime Portal, Gem Socket Pillar and minecart. These are existing coverage gaps. Some require shared travel or decisions about who pays.

## Reproduce

Use the full development checkout on Windows with Python 3.9 or newer and Visual Studio x86 C++ Build Tools. Follow the [build guide](../COUCH.md#rebuild) for the standard tests. From a short, writable checkout path run

    python -B tools/audit134/run.py

The runner builds disposable copies of the fixtures and checks that every numbered case emitted output. A zero exit means all scenarios ran. Compare the printed outcomes with the tables above. The fixtures target this source revision and may need updating if the underlying tests move. No game installation is required for these probes.

For live verification, use a throwaway Classic island and both seats. First test rapid retargeting and crowded objects, then hide a spending prompt with dialogue, interrupt a food confirmation, join during a reward and reconnect while exhausted. Finally save, restart and compare both bags, team unlocks and the wallet.
