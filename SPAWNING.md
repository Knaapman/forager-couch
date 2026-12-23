# Natural spawns in local co-op

**Offline experiment only.** The mod does not change enemy or resource spawning. The scheduler in `native/src/couch_spawn.h` accepts simulated observations and answers whether it would consider one extra request. It has no connection to the game, settings, save files, or random number generator.

## Separate study build

The development package contains the source for an optional [observer](native/src/couch_growth.h). To compile it with the [Windows build prerequisites](COUCH.md#rebuild), use a separate working copy and run

    powershell.exe -NoProfile -File native\build.ps1 -Study -Version couch-1.3.0-study -Jobs 1

This produces `native\study\version.dll` separately. The packager and normal installer reject this diagnostic DLL. No live observations have been collected for this version.

In the study build, **Measure play** enables observations of the outermost ResourceSpawn or ResourceSpawnSingle call during measured overworld play. The observer forwards the original call once, preserves its result, and records the caller name and kind of returned object when readable. The [report reader](MEASURE.md) counts these records. Nested calls are skipped. The limit is 256 outer observations per measured world session, with a marker when exhausted. A call returning an object is insufficient to identify natural regrowth. The scheduler below remains disconnected.

## What the sources establish

Forager Couch 1.2.0 handles pickups in `native/src/local_events.cpp`. A pickup can come from harvesting, loot, crafting or an older drop. It does not tell us when a new tree or enemy appeared. Several upstream paths need to be distinguished before measuring or adjusting the rate.

| Upstream source at 861a0cf | Consequence for local co-op |
| --- | --- |
| [ResourceSpawn and ResourceSpawnSingle](https://github.com/melogo5/forager-coop/blob/861a0cf7ad0652aff2e3be46cc04c3cec29ea069/native/src/sync.cpp#L582-L613) | Network guests suppress growth. Callers can inspect the resulting instance. These wrappers do not establish which caller runs periodic growth or whether a second call is safe. DirtProcess also grows herbs. |
| [Object families](https://github.com/melogo5/forager-coop/blob/861a0cf7ad0652aff2e3be46cc04c3cec29ea069/native/src/sync.cpp#L48-L69) | Objects include both trees and buildings. Herbs include bushes and flowers. Resources include loose drops. Creature families include non-hostiles or bosses. Require a verified concrete kind and origin for each eligible observation. |
| [Creation and loading](https://github.com/melogo5/forager-coop/blob/861a0cf7ad0652aff2e3be46cc04c3cec29ea069/native/src/sync.cpp#L399-L474) | New instances include scroll summons, sigils, objects restored from a save and player actions. A generic creation counter overstates natural spawns. |
| [Island purchases](https://github.com/melogo5/forager-coop/blob/861a0cf7ad0652aff2e3be46cc04c3cec29ea069/native/src/land.cpp#L117-L138) and [Void generation](https://github.com/melogo5/forager-coop/blob/861a0cf7ad0652aff2e3be46cc04c3cec29ea069/docs/coop/VOID.md#L7-L18) | Both can populate an area with resources and enemies. The Void uses the same room as the normal island. Verify the zone independently, and exclude all transitions and generation. |
| [Camera culling](https://github.com/melogo5/forager-coop/blob/861a0cf7ad0652aff2e3be46cc04c3cec29ea069/native/src/mobs.cpp) | Off-screen objects may still exist while asleep. Camera changes can change the active count even if the actual population is constant. |

## How to measure before changing gameplay

1. In a separate diagnostic build, observe the two spawn scripts around their normal calls. Preserve their arguments, results and call count. Correlate nested calls to their outer invocation. Confirm a single new, live object and identify the caller before marking a success. Count rejected and ambiguous events separately. Never replay a spawn, clone an instance or advance the native random seed during observation.
2. Record aggregate counts per 3,600 active world steps and per elapsed minute. Track attempts, successes, unknown sources, population including sleeping objects, harvests or kills, relevant pickups, XP, empty stamina events, revives and frame times. Keep account identifiers, absolute paths and save data out of reports.
3. Use copies of the same Classic island at each stage. Compare solo, joined with P2 idle, two players working nearby and two exploring separately. Keep equipment, purchased land, skills, elapsed simulation steps and activity comparable. Repeat each case. Record time spent looking for resources as well as output. A party can double harvesting speed without needing twice the tree density.
4. Include negative controls for reloads, camera splits, joining and leaving, new land, farming, dirt, scrolls, sigils, boss adds, timed waves, dungeons and Void travel. Each should produce zero suggested extras from those sources. Reconcile observed creation counts against fresh population and removal counts over a short isolated interval. Keep the affected category disabled if attribution or capacity is uncertain.
5. Once classification is reliable, compare shadow requests with real supply shortages. Any eventual live adjustment needs a **separate** verified native opportunity that rechecks placement, population, ownership, collisions and world state. Extra enemies also affect drops and XP. Test one category at a time, keeping combat and XP settings fixed.

## Scheduler contract

Start a fresh epoch per world, party or settings change. Stop on disconnect, load or leaving the ordinary overworld. Supply an increasing serial per outer invocation, a monotonic simulation step, and an explicit ready signal. An unknown source, unidentified object, unsuccessful creation, nested observation or repeat serial earns no credit. Use `Source::Natural` only for a verified periodic creation. Exclude rare drops, structures, bosses, pets and quest entities by default.

Rates in the test range from 1% to 50%. At 25%, four eligible tree creations generate one suggestion. A suggestion can be lost to a shared cooldown or an occupancy limit. Unknown or full capacity clears fractional credit for that category. Blocked requests never accumulate in a queue. The scheduler does not promise a corresponding increase in actual population.

Run `tools\gametest\couch_spawn_test\run.cmd` from a Windows checkout with the documented C++ build prerequisites. The eight simulated groups exercise 100,000 rate samples plus invalid input, classification, repeat observations, session resets, capacity and timing. They do not validate native spawning behavior.
