# Forager Couch 0.8.0 playtest

Tested through Steam on Windows with Forager 4.1.9, build 6160665. One game process, English, 1280 × 720, a disposable Classic world and **two virtual Xbox 360 controllers** connected through Windows XInput. Physical controllers and the full campaign still need playtesting.

## Installed release

We used the same DLL as the Windows download. We continued a 0.7.0 test world with two bridges and a furnace. No items, XP, coins, travel or points were granted in this run.

| Scenario | What happened |
|---|---|
| Upgrade and join | Loaded solo. Start on pad 2 brought back the earlier partner with three hearts, 24.7 stamina and four allocated stacks. |
| Two players | Both moved, gathered, attacked and ate. RT divided berries. The camera split both vertically and horizontally as we moved apart and merged when we regrouped. |
| Team level | The team went from level 2 to 3 and earned one point. We started with 80% more effort, tried Normal during part of gathering and restored the default before buying. This run does not measure the time to level at a single setting. |
| Team skills | P1 highlighted Carpentry and P2 highlighted Economy at the same time. P2 learned Economy for the team. The point was spent once and the shared wallet gained 40 coins. |
| Land | P1 reviewed and bought the eastern island for 30 coins while P2 browsed buildings. The wallet showed 10. P1 explored the new island while P2 stayed near the furnace. |
| Reload | Saved and loaded solo. The new island, level 3 and 10 coins remained. P2 rejoined with two hearts, 28.6 stamina and five allocated stacks. We could see Economy learned and Storage available. |
| Reconnect | Disconnected the virtual second controller while building. P1 returned to solo. After reconnecting, Start brought P2 back and movement worked. The last save reported no pending writes. |

[See the screenshots](https://github.com/Knaapman/forager-couch/blob/v0.8.0/docs/PLAY.md) · [Earlier tests of building, crafting, rescues and the full skill tree](https://github.com/Knaapman/forager-couch/blob/v0.7.0/TESTS.md)

## Separate in-game diagnostics

Development builds used a disposable profile with test grants, scripted awards, upgraded equipment and forced room travel. The public build excludes the diagnostic commands.

- **Skill contention.** After Magic, both pads tried to learn Combat together. Two points became one. Combat revealed Evasion and Renewal in both the compact and original trees after a reload. When two different purchases competed, the second hold cancelled. P2 released A and learned Renewal while P1 walked. The upgraded pickaxe survived the purchase and reload. P2's tested damage increased from two to three after Combat.
- **Land and crafting.** P2 bought land while P1 moved, then P1 bought another plot. The wallet went from 165 to 135 to 75 and survived a reload. At the furnace we tried coal, an iron ingot and a queued coal batch. The last two wood were deducted when the furnace became available.
- **Rooms.** Tested party movement and both backpacks in the Wizard Tower, Druid Tree, Museum and Ancient Tomb. Checked P2 rejoin, attacks in the tomb, one ordinary door exit and P2 control of the bookcase, wardrobe and museum bundle screens. No museum donation was completed.

### XP measurements

Each setting scales future base awards before the game's bonuses. The mod carries fractions between awards to handle small gains. Switching pace or resetting play clears the fraction. Solo keeps the original rate. The saved XP and level requirement stay intact.

| Team XP pace | Base rate | Nine separate 1 XP awards with Magic | One 9 XP award with Magic |
|---|---|---:|---:|
| 80% more effort | 5/9 | 5 | 6 |
| 50% more effort | 2/3 | 6 | 7 |
| Normal | Full | 9 | 11 |

Forager applies the Magic bonus and rounds down per award. When each player matches a solo player's output, the default works out to roughly 11% faster team progress before bonuses and rounding. World automation, travel and time spent in menus can change that estimate.

## Offline verification

With the [build prerequisites](COUCH.md#rebuild), run these from the package root.

    powershell.exe -NoProfile -File tools\gametest\offline.ps1
    powershell.exe -NoProfile -File tools\gametest\couch_save_test\Recover.ps1 -SelfTest

All 238 groups passed across eleven suites. Input 1, backpack and menus 96, actor 32, camera 15, crafting 30, placement 11, saving 22, backup 4, skills 8, XP 10 and deployment 9. The separate recovery self-test also passed. These checks use fixtures and simulated input.

## Before trusting a long campaign

- Start on a new Classic world. Test both physical pads, Steam Input ordering, waking from sleep, TV legibility, stick drift, vibration and reconnection.
- Private panels keep the world moving, including hunger and enemies. Full menus, dialogue and the original skill tree can pause play or move the camera. Use the original tree for Pet. P1 leads through doors. Both players stay in one room.
- Both players draw from one stock of items. A station handles one active job. Stay in reach with the panel open for a follow-up batch. Some effects and interactions still target P1. Coverage of weapons, skill effects, bosses, puzzles, stations and door combinations is incomplete.
- Keep local backups of the world and partner profile together. The P2 record is local. Power loss, recovery across PCs, long campaigns and other mods remain unverified. When reporting issues include the Steam build, controller models, resolution, steps and which player opened the menu. Keep personal files and account information private.
