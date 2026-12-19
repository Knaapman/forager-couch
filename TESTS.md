# Forager Couch 1.3.0-dev offline results

**Pending live tests.** No 1.3.0-dev test has used a running copy of Forager, a Steam session or a physical controller. See [the playtest plan](BALANCE.md#next-live-checks) and [build instructions](COUCH.md#rebuild).

The 16 offline suites passed **382 simulated groups**. Input 12, backpack and menus 124, actor 59, camera 16, crafting 35, placement 11, saving 23, backup 4, skills 10, XP 14, digging 10, meals 14, combat 20, timed potions 10, spawn scheduler 8 and installer 12. The partner recovery self-test and 13 report reader tests passed separately.

The combat tests exercise the production event handler with a mock game, including a simulated exception, a replaced target and an immune phase. One group varies attack speeds, attack powers and the modifier across 1,296 combinations. This checks the arithmetic with direct damage and no game bonuses. The potion and spawn fixtures use invented data. The installer uses temporary files and fixture hashes.

# Forager Couch 1.2.0 test results

Steam Forager 4.1.9 on Windows, build 6160665. One game process, English, 1280 × 720, a disposable Classic island and **two virtual Xbox 360 controllers** through Windows XInput. No physical controllers or full campaign were tested. These runs test specific mechanics. They do not measure boss difficulty.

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
| Save and reload | After the Ancient Tomb and Fire Temple runs we saved and reloaded. Two Spirit Orbs, five unspent skill points, level eight, 19 coins and P2’s item shares persisted. |

The full route through each dungeon, the four tower entry puzzles, the Void, live Beet and Toxic Sigil fights and every projectile or rod interaction still need playtesting. A prepared world can unlock Steam achievements. Keep that in mind when choosing a test account.

## Offline checks

With the [build prerequisites](COUCH.md#rebuild), run these from the package root.

    powershell.exe -NoProfile -File tools\gametest\offline.ps1
    powershell.exe -NoProfile -File tools\gametest\couch_save_test\Recover.ps1 -SelfTest

All **338 groups in 13 suites** passed. Input 12, backpack and menus 123, actor 57, camera 16, crafting 35, placement 11, saving 22, backup 4, skills 10, XP 13, digging 10, meals 13 and deployment 12. The separate recovery self-test passed. Tests include all four supported sigils, release and interruption, changing stock, both players choosing the same item, active bosses, both travel states, reward input, key ownership, rescue timing and disconnects. These checks use simulated fixtures.

Previous live reports cover [backpacks, rods and crafting in 1.1.0](https://github.com/Knaapman/forager-couch/blob/v1.1.0/TESTS.md), [simultaneous meals and camera changes in 1.0.0](https://github.com/Knaapman/forager-couch/blob/v1.0.0/TESTS.md), [land purchases, skill purchases and XP in 0.8.0](https://github.com/Knaapman/forager-couch/blob/v0.8.0/TESTS.md) and [building in 0.7.0](https://github.com/Knaapman/forager-couch/blob/v0.7.0/TESTS.md).

## What stays shared

- Each player can use a personal panel while the other plays. Hunger and enemies stay active. Full menus, reward screens, dialogue and the original skill tree can pause play or move the camera. Both characters travel in the same room.
- P1 approaches the gate with the key and handles unusual transitions, the original toolbar and some special tools, potions and interactions. Some P2 effects differ from P1’s.
- Item shares divide one stock. A station handles one active job. Stay in reach with the panel open for a follow-up batch.
- Back up the world and partner profile together. The P2 record is local. Power loss, recovery across PCs, other mods and long campaigns remain unverified. When reporting issues include the Steam build, controller models, resolution, steps and which player opened the menu. Keep personal files and account information private.
