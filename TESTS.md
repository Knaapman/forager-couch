# Forager Couch 1.3.0-dev test results

Steam Forager 4.1.9 on Windows, build 6160665. Two sets of tests ran in one game process at a time. We used Windows virtual controllers on the installed build and simulated input on a separate instrumented build. Physical controllers and the full campaign remain untested. See the [settings](BALANCE.md) and [build instructions](COUCH.md#rebuild).

## Shared-screen polish

We launched Steam with the packaged 1.3.0-dev DLL, SHA-256 `4AFC6E7C8B45AB57631845ED0350CB4B0AFEA6BF1100433B654FBEC9EAD34108`. The inputs came from two virtual Xbox controllers. The game used its regular Steam and save paths, with a separate Classic test island.

| Check | In-game observation |
| --- | --- |
| Startup | The main menu displayed Couch Co-op Ready alongside the game's Workshop count of zero. P2 joined on Start. The combat page let us change an existing 18-second rescue setting to 12 seconds without changing damage, XP or camera settings. |
| Two private menus | Both pads tapped B together and opened independent packs. Both opened the same furnace with LT+A. Each showed seven quick recipes and nine in the book. Both had the Industry unlock hint for locked recipes. |
| Planning together | P1 pinned two steel and followed the gold ingot ingredient. P2 pinned two glass and saw the combined list with four iron ingots, four gold ingots, eight coal and four sand. |
| Crafting during play | P1 gathered three wood while P2's furnace remained open. P2 started one coal as P1 opened Build. The log showed a single debit of two wood, from three to one. |
| Reviewing land | With zero coins P1 reviewed a 30-coin lot while P2 cut a tree, gained two wood and grew shared XP from 21 to 24. P2 then reviewed a 60-coin lot while P1 viewed Industry. Both purchases stayed blocked. |
| Shared progression | P2 finished a tree, taking level 1 at 78/80 to level 2 at 2/92. P1 held A for 0.69 seconds. P2 saw a warning and the point remained. P2 then held A for 1.26 seconds. Both saw Industry learned. The game logged one point spent and one successful unlock. |
| Save and reload | After Save and Exit, we loaded the test island and rejoined. Both skill panels still showed Industry, no available points and one of 64 learned. The wood count stayed at 17 with three for P1 and 14 for P2. |
| Native menu handoff | First P1, then P2, held Y to take the native inventory. After each exit the log and display showed the other player's private backpack reopening. |
| Reconnect and build | When the virtual pad test process expired, P2 left. After reconnecting both virtual devices, Start on P2 rejoined. P2 then placed a furnace for 13 stone while P1 kept Team Skills open. Stock went from 16 to three. Both furnaces now offered nine recipes. |
| Concurrent jobs | Both pressed A on the same frame at distinct furnaces. P1 started gold and P2 started iron. Each spent two of the correct ore and one coal. Coal went from 24 to 23 to 22. We collected both ingots and saw one of each in inventory. |
| Tool direction | Frame captures on the same tile showed P2 striking left and right when the right stick changed direction. |

We archived the disposable island outside the save directory. All 15 original game data files matched their backup hashes. In the regular co-op profile, 71 files were unchanged. Only the combat preferences changed, from 18 seconds to 12 for either rescue.

An earlier cue build also showed both target markers together and the installed A glyph at a P2-only furnace target. We checked P2's cue placement in side-by-side and top-and-bottom views.

### Rescue and meals in an instrumented Steam session

We used a private test build to deliver a lethal hit or set P1 to the native zero-health boundary on a disposable Classic island. Two virtual Xbox controllers drove the actual menus and revives. These diagnostics are excluded from the packaged DLL.

| Scenario | In-game observation |
| --- | --- |
| Release and retry | Releasing A partway cleared the progress. The original 60-step timer took about 19.6 seconds to expire on this machine. We changed both holds and rescue windows to use elapsed active time. |
| Rescue in either direction | With the revised clock, a 1.76-second A press by the nearby survivor completed the 1.5-second hold in both directions. Each returned with two of three hearts. Neither opened the nearby furnace. |
| Timeout or both down | The game log measured 12.031 seconds for P1 and 12.016 seconds for P2 from the down event to the native death check. Both led to Game Over. Simultaneous zero health went directly to Game Over in the first test build. |
| Classic reload | We reproduced a zero-heart P2 join after Game Over. After the fix, we let P2 time out again, reloaded the island, and pressed Start. Both had one heart, with no rescue pending. |
| Independent meals | At full energy a berry could not help a player missing hearts. We split two berries and swung both tools. With 71.3 energy on each player, P1 pressed Down and reached 72 while P2 stayed at 71.3. P2 then pressed Down and reached 72. Both berries were gone and both heart counts stayed at one. |

### What still needs a couch test

Use physical pads to check reconnection, vibration, aim, menu readability and the short B tap. Real controller disconnects during rescue, door and return routes, a successful land purchase, vault and market previews, laser collisions and an entire campaign are outside this run. The native inventory and some shared actions can still pause the party. Timed potions remain limited to P1. A native autosave during P1's rescue can capture the temporary one heart.

### Offline checks for this build

All **467 groups in 17 suites** passed. Input 18, backpack and menus 131, actor 73, camera 19, crafting 57, trade previews 9, placement 11, saving 29, backup 6, skills 10, XP 16, digging 10, meals 15, combat 25, timed potions 15, spawn scheduler 8 and installer 15. The recovery and controller self-tests and 16 report reader tests passed separately. The offline checks include both travel initiators, stale prices and blocked paths. Use `tools\gametest\offline.ps1` from the extracted package to repeat them.

## Previous recipe book and building cost build

The installed DLL has SHA-256 `6827B5EAA1252F02516C61A4FD73FD097296727CB0807141AD21CFF526C0FA57`. We ran it through Steam using two virtual Xbox controllers on a disposable Classic island. This is the packaged mod without test input files or game commands.

| Check | Observed in the game |
| --- | --- |
| Two players at one furnace | Both regular panels showed seven recipes and a material warning. Start opened nine verified recipes for each player. P1 viewed two locked glass batches and P2 viewed two locked steel batches. They could pin both. A and a held Y in the book left both panels open with 24 coal still in stock. |
| Different panels | P1 planned two coal while P2 inspected a furnace costing 13 stone and a forge costing four iron ingots and four bricks. P2 tracked the forge alongside steel. After closing, both goals rotated on P2’s side. |
| Gathering and spending | P2 chopped two trees. P1’s list went from missing four wood to missing two, then showed four of four wood and materials ready while P2 was still playing. A in the book made no order. Back at the original quantity of one, A spent exactly two wood and started one coal. The pinned quantity of two showed a shortage of two wood again. |
| Running job and exit | P1 viewed the book during crafting, unpinned and returned after completion. Stock reached 25 coal. P2 left and the test slot closed with no pending partner writes. The test island was archived. All 15 existing game files and 72 profile files in the active profile backup matched their pre-test hashes. |

The live check covered this furnace and early building list. Other stations, storage, recipe unlock changes and unusual screen sizes have simulated coverage only for this feature. We have not tried this version with physical controllers.

## Earlier personal menus and controller update

The previous DLL had SHA-256 `4FB4A333904BE0C4CD72D18536ED690A3F1C3B67C13589B6AADC8D3C55146CD1`. The checks below used one disposable Classic island. This release has no simulated input files or test commands.

| Where | What happened |
| --- | --- |
| Installed DLL, two Windows virtual Xbox controllers | Launched through Steam and reached the menu with controllers alone. Reopened the island, restored P2's inventory and joined with Start. P1 walked and used a tool with P2's land picker open. Both players viewed the same furnace independently. P1 could view Team Skills while P2 browsed recipes. Pressing Down on both controllers produced two separate meal notices. Saved and exited cleanly. |
| Controller order | An earlier build with four XInput devices needed a mouse click at the opening picker. In the revised build each virtual controller could start a separate launch without a mouse. The log confirmed a manual P1 switch at the title screen. The exact initial slot reassignment was observed only in simulation. |
| Earlier candidate, virtual controllers | P2 landed a hit with P1's pack open. Split six berries evenly. Both pressed Down, leaving four. Removed the virtual P2 device and joined again after reconnecting it. |
| Instrumented version, simulated reports | Held Down separately for each player. Each eligible press consumed one berry and restored five energy only to its owner. Pressing together used two berries. The party reloaded in its previous positions with the expected energy and food. |
| Independent panels | Both players browsed different skills. P2 moved with P1's pack open. P1 used A on a furnace without paying for the highlighted recipe. P2 moved and collected an item while P1 previewed 24 coal from 48 wood. Confirming once spent the 48 wood. A short Y press stayed local. A fresh hold opened the full menu, and P2's land panel resumed after closing it. No land or skill purchase was tested on this island. |
| Rewards and tools | Captured P2 targeting and swinging in opposite directions. A test chest by a running furnace showed the Shield card with its text clear. Down and Left did nothing underneath it. P2 dismissed it with A. A new buff card also hid the overlay. Other dialogue, seed messages and every possible travel screen have not all been checked live. |

### Earlier installed build with two virtual Xbox 360 controllers

The packaged DLL had SHA-256 `561D3EC25E393A5E030EA02D9AC0AC4A00D6E9259BB7B4E37762E6167A49BD24`. We launched through Steam, chose Controller and created a disposable Classic island with cheats off.

- Start on controller 2 joined the second player. Disconnecting the second Windows device left P1 in control. Reconnecting and pressing Start brought P2 back. Walking apart switched to two cameras.
- P2 felled a tree while P1 browsed a personal backpack. P1 finished mining ore while P2 viewed a berry card. We split four berries evenly. P2 ate one and P1 ate one, leaving one each. Both players independently browsed the shared skill tree. P2 could review land while P1 played. There were no coins or skill points for a purchase.
- Two Normal harvest intervals passed 9/9 and 10/10 XP. Two +80% intervals passed 4/8 and 5/9. A solo rock passed 5/5. These intervals were short and involved different starting resources.
- The world reloaded with P1 holding three wood and P2 holding seven. With 12 stone, the two players confirmed furnaces on different tiles in the same step. One was built and two stone remained. P2 spent ten wood on five coal. We saved with all five in progress. After reload, P2 monitored the furnace while P1 chopped a tree. P2 collected four coal and then the fifth. The final save contained one idle furnace and five coal.

## Earlier instrumented build with simulated input

| Check | Result and limits |
| --- | --- |
| Mining rods | Before the fix, six identified kills on the +80% setting passed 8 of 15 base XP. After the fix, two groups of five trees per mode passed 23/23 solo, 23/23 together on Normal and 24/24 together at +80%. Each destruction matched a lethal hit one step earlier. We excluded one extra tree. We increased rod power and shortened the cooldown to check attribution. These are per-resource checks, not production rates. |
| Manual XP | Five groups of nine single-point test awards plus five nine-point awards moved the team total by 50 at +80%. A pickaxe tree passed 2 of 4 and carried the fraction. Interleaving nine test points with rod kills passed another 5 and left that carry intact. |
| Furnaces | Two simultaneous queues, competing for one station, cancelling, disconnecting and racing on the last affordable stack accounted for 18 wood and 9 coal. A remaining open preview required closing before the next test. The island reloaded with two furnaces and nine coal. The final stack came from the backpack. Vault contention is unverified. |
| Slime King | Starter pickaxes took 1 HP per hit from either seat on Original. Balanced applied 2/3 HP on qualifying team hits from both seats. Challenging applied 4/7 before P1 fell. These were short samples, with periodic healing. We saw P1 rescue P2, then a later wipe showed four attempts left. |
| Boss finish | In a second attempt we raised attack speed and damage and used periodic healing. P2 landed the last hit. One Slime King XP award, Slime Regicide, one Legendary Gem and four chests followed. After restoring attack settings, saving and reloading, both players were present with team level 8, seven skill points, one gem and all four chests. This checks reward handling. The boosted fight says little about difficulty. |
| Timed potions | P1 consumed one Ana's Delight per use. The effect appeared after the card and the second drink refreshed the timer. The revised delayed observer has offline coverage only. P2 timed potions remain unsupported. |

A separate disposable copy of a level-65 island from 4.1.6 produced a missing-content warning. All five factories advanced during the mixed solo, nearby and split-screen session. The three electronics, two plastic and one fiberglass added to vaults agreed with the decrease in queued jobs. This does not establish exact throughput per mode. Older saves can trigger Steam achievement unlocks on the active account. Use a fresh world when testing with another profile.

## Offline checks for this build

The 16 offline suites passed **423 simulated groups**. Input 16, backpack and menus 128, actor 63, camera 18, crafting 50, placement 11, saving 23, backup 4, skills 10, XP 16, digging 10, meals 14, combat 25, timed potions 15, spawn scheduler 8 and installer 12. The partner recovery self-test and 16 report reader tests passed separately.

The combat tests exercise the production event handler with a mock game, including a simulated exception, a replaced target and an immune phase. One group varies attack speeds, attack powers and the modifier across 1,296 combinations. This checks the arithmetic with direct damage and no game bonuses. The potion and spawn fixtures use invented data. The installer uses temporary files and fixture hashes.

# Forager Couch 1.2.0 test results

Steam Forager 4.1.9 on Windows, build 6160665. One game process, English, 1280 Ã— 720, a disposable Classic island and **two virtual Xbox 360 controllers** through Windows XInput. No physical controllers or full campaign were tested. These runs test specific mechanics. They do not measure boss difficulty.

## Installed Windows builds

We launched through Steam and chose Controller. For the combat checks we used an island prepared with sigils, levels and gear. Damage, death and rescue ran normally without the diagnostic healing or attack overrides.

| Check | Observed result |
| --- | --- |
| First 1.2 candidate | Releasing A early left the sigils intact. P1 held A on a Skull Sigil, the count fell from two to one and Skeleton King appeared. |
| Rescue in both directions | P2 regrouped with LT + B and held A to revive P1. A boomerang took P2 from three hearts to zero. P1 stood close and revived P2. The next wipe left four attempts. |
| Revised HUD | We replaced the overlapping prompts with one instruction and progress bars. The final DLL loaded the same boss again. P2 joined on Start. The countdown stayed below the fight. A boomerang took P2 down during the rescue. Forager showed three attempts left. |
| Rejoin after a wipe | P2 loaded with no hearts and revived beside P1. P1 then fell. Holding A on pad 2 brought P1 back. We saw both rescues again in a subsequent fight. |
| Second summon during combat | Both players inspected Slime Sigils and pressed A with Skeleton King present. Both cards showed **Boss already here**. There was no second activation. Forager announced the boss would despawn after the last failed attempt. |
| Summoning after despawn | Ordinary enemies stayed near the spawn area. After moving out of danger and reviving P2, P2 held A on a Slime Sigil. The count went from two to one. Slime King spawned. The final DLL logged three hits by P2, from 1,498 HP to 1,495. The team fell and the game showed four attempts left. |

We did not defeat Skeleton King or Slime King on the release build. If P2 reloads down, move P1 to a safer area before P2 joins and stand together to revive.

## Live diagnostic encounters

We used separate, instrumented builds of the mod in the Steam game. We positioned players near targets and prepared keys, gear, skills and materials as needed. For the three dungeon victories we used frequent health refills, an attack speed override and a damage bonus. Those commands and overrides are excluded from the release. The game ran the boss fights, hit events, gates, chests and return trips.

| Encounter | What happened |
| --- | --- |
| Slime King | P2 released A early without spending a sigil. A full hold spent one Slime Sigil and created a 1,500 HP boss. P2 landed a Meteor hit. |
| Crystal Cave | P2 thawed the boss key with two Meteor hits, taking ice from 180 to 90 to zero. P2 tapped A twice to take the key. It followed P1 to the gate. An ice bolt cost P2 one heart. P2 finished the 500 HP Ice Wizard with a sword and opened the Frozen Seal chest. P1 advanced the reward in that build. |
| Ancient Tomb | P2 took the key, P1 approached the gate and both entered. P2 defeated the 300 HP Thunder Elemental with a sword. After the reward input change P2 opened the chest and used separate A presses for the Ancient Seal and Spirit Orb. Both players returned to the island. |
| Fire Temple | P2 picked up red and white keys. The gate used the white key and left the red key following P1. Both players fought the 700 HP Great Demon. One P2 swing hit the boss and a minion. P2 opened the chest. P1 advanced the Fire Seal and P2 advanced the Spirit Orb. |
| Skull Maze | P2 saw the blue chest confirmation. We did not claim this prize. |
| Galaxy rooms | After direct placement in each of the four rooms, P2 confirmed the exit with A twice. This checks return trips only. |
| Save and reload | After the Ancient Tomb and Fire Temple runs we saved and reloaded. Two Spirit Orbs, five unspent skill points, level eight, 19 coins and P2â€™s item shares persisted. |

The full route through each dungeon, the four tower entry puzzles, the Void, live Beet and Toxic Sigil fights and every projectile or rod interaction still need playtesting. A prepared world can unlock Steam achievements. Keep that in mind when choosing a test account.

## Offline checks

With the [build prerequisites](COUCH.md#rebuild), run these from the package root.

    powershell.exe -NoProfile -File tools\gametest\offline.ps1
    powershell.exe -NoProfile -File tools\gametest\couch_save_test\Recover.ps1 -SelfTest

All **338 groups in 13 suites** passed. Input 12, backpack and menus 123, actor 57, camera 16, crafting 35, placement 11, saving 22, backup 4, skills 10, XP 13, digging 10, meals 13 and deployment 12. The separate recovery self-test passed. Tests include all four supported sigils, release and interruption, changing stock, both players choosing the same item, active bosses, both travel states, reward input, key ownership, rescue timing and disconnects. These checks use simulated fixtures.

Previous live reports cover [backpacks, rods and crafting in 1.1.0](https://github.com/Knaapman/forager-couch/blob/v1.1.0/TESTS.md), [simultaneous meals and camera changes in 1.0.0](https://github.com/Knaapman/forager-couch/blob/v1.0.0/TESTS.md), [land purchases, skill purchases and XP in 0.8.0](https://github.com/Knaapman/forager-couch/blob/v0.8.0/TESTS.md) and [building in 0.7.0](https://github.com/Knaapman/forager-couch/blob/v0.7.0/TESTS.md).

## What stays shared

- Each player can use a personal panel while the other plays. Hunger and enemies stay active. Full menus, reward screens, dialogue and the original skill tree can pause play or move the camera. Both characters travel in the same room.
- P1 approaches the gate with the key and handles unusual transitions, the original toolbar and some special tools, potions and interactions. Some P2 effects differ from P1â€™s.
- Item shares divide one stock. A station handles one active job. Stay in reach with the panel open for a follow-up batch.
- Back up the world and partner profile together. The P2 record is local. Power loss, recovery across PCs, other mods and long campaigns remain unverified. When reporting issues include the Steam build, controller models, resolution, steps and which player opened the menu. Keep personal files and account information private.
