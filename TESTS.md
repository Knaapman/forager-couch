# Forager Couch 1.1.0 test results

Steam Forager 4.1.9, Windows build 6160665. One game process, English, 1280 × 720, a disposable Classic island and **two virtual Xbox 360 controllers** connected through Windows XInput. No physical controllers or full campaign were tested.

## Installed Windows release

We upgraded the 1.0.0 mod with the installer and ran the release DLL on a copy of the previous test island. We used the normal Steam launch, normal controller selection and the game's own save screen. No diagnostic commands were available in this build.

| Check | Observed result |
|---|---|
| Join | The level 3 island loaded with 10 coins. Start on pad 2 brought back P2 with two hearts, 37.2 energy and four allocated stacks. |
| Two private menus | Both players opened backpacks with D-pad Up and pressed Start. P1 browsed to Citrus with LB while P2 used RB to inspect Stone. Both characters were visible. |
| Food | P1 held LT for 430 ms. The two pieces of Citrus became one. P2’s card stayed open. |
| Independent play | P1 closed the left panel, walked, mined and collected a drop. The total on P2's open card changed from 50 to 51 stone. P1’s share rose from 24 to 25 and P2 kept 26. |
| Disconnect | Removing virtual pad 2 closed its card and returned the game to solo view. Reconnecting and tapping Start brought P2 back without reopening the old card. |
| Controller swap | Both players held their left stick buttons. Controller two opened P1’s backpack. Repeating the gesture restored the original mapping. |
| Save and reload | We saved, loaded solo and rejoined. P2 had two hearts and 37.2 energy again. The two cards showed one Citrus and 51 stone, still split 25 and 26. The final save closed with no pending partner write. |

[See the three screenshots](https://github.com/Knaapman/forager-couch/blob/v1.1.0/docs/PLAY.md#read-while-your-partner-mines)

## Additional Steam checks during development

These sessions used instrumented builds and separate copies of the test island. Test setup supplied items, skill availability, equipment, health values, locations or structures. The actions below used virtual controller input. These runs exercise the live game, but do not establish that every unlock, route and interaction works in a normal campaign.

| Feature | Observed result |
|---|---|
| Party travel | At a test Druid Tree, P2 confirmed entry and return. Both characters went from the overworld to the interior and back. After starting inside Crystal Cave, P2 led both players out through its return door. Other entrances still need live coverage. |
| Team Pet | P2 held A to learn Pet from the private skill panel while P1 could move. Shared points dropped from two to one. The game created one companion. A later overworld check after reloading still found one. |
| Rod combat | P2 selected elemental rods. A Meteor Rod cast reduced a live enemy from four health to three. Resource nodes did not take damage in the earlier trials. This check does not establish parity with the original projectiles or puzzle effects. |
| Healing Potion | P2 opened a private card and used one of two potions. Hearts went from one to three and energy went from 10 to 72. P1 stayed at three hearts and 52.1 energy. |
| Rare food | Holding LT once on Skeleton Fish left two in stock. Two deliberate presses in Supplies consumed one, restoring P2 from one heart and 9.9 energy to three and 72. P1 stayed at three hearts and 52.1 energy. |
| First mill job | A newly created mill initially refused a first quick order. After the fix, P2 could browse ten recipes and start Berry Seeds before any native order. The first job took six of 24 berries. RT previewed a repeat and A queued it without charging. The second charge took the stack from 18 to 12 when the first job finished. P2 collected eight seeds. |

## Offline checks

With the [build prerequisites](COUCH.md#rebuild), run these from the package root.

    powershell.exe -NoProfile -File tools\gametest\offline.ps1
    powershell.exe -NoProfile -File tools\gametest\couch_save_test\Recover.ps1 -SelfTest

All **314 groups in 13 suites** passed. Input 11, backpack and menus 116, actor 51, camera 16, crafting 35, placement 11, saving 22, backup 4, skills 10, XP 10, digging 10, meals 6 and deployment 12. The separate recovery self-test passed. These checks use fixtures and simulated input.

Previous live reports cover [simultaneous meals, mining and camera changes in 1.0.0](https://github.com/Knaapman/forager-couch/blob/v1.0.0/TESTS.md), [land purchases, skill purchases and XP in 0.8.0](https://github.com/Knaapman/forager-couch/blob/v0.8.0/TESTS.md) and [building and rescues in 0.7.0](https://github.com/Knaapman/forager-couch/blob/v0.7.0/TESTS.md).

## What still needs playtesting

- Try both physical pads on a new Classic world. Check Steam Input ordering, waking from sleep, TV readability, stick drift, vibration and reconnection.
- Private panels keep the world moving, including hunger and enemies. Full menus, dialogue and the original skill tree can pause play or move the camera. Both characters travel in the same room.
- P1 handles boss doors, unusual transitions, the original toolbar and some special tools, potions and interactions. Not all rods, puzzles, bosses, stations, quest branches or door combinations have been exercised in Steam.
- Item shares divide one stock. A station handles one active job. Stay in reach with the panel open for a follow-up batch. A recipe can be absent if the game’s table or unlocks do not match the checks.
- Keep backups of the world and partner profile together. The P2 record is local. Power loss, recovery across PCs, other mods and long campaigns remain unverified. When reporting issues include the Steam build, controller models, resolution, steps and which player opened the menu. Keep personal files and account information private.
