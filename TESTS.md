# Forager Couch 0.7.0 playtest

Windows, Steam Forager 4.1.9, build 6160665. One instance, one disposable Classic world, English game text, 1280 × 720 game window. The tests below used two **virtual Xbox 360 controllers** connected to Windows XInput. They exercised the regular mod through Steam. The test game started with ordinary resources, with no lab commands or granted items. Physical controllers have not been tested.

## What ran in the game

These observations span successive 0.7.0 builds. The last release candidates repeated controller joining, both menu owners, the skill tree, side-by-side crafting, simultaneous bridge placement, solo return and saving and reloading.

| Scenario | Observed result |
|---|---|
| Join, move and gather | Start joined P2 in a Classic world. Both independently mined or gathered while the other moved, attacked or browsed a personal panel. Pickups appeared in the real backpack. |
| HUD and cameras | Each character had separate hearts and stamina. Checked shared, side-by-side and stacked views. The native XP bar remained visible. A skill point notice originally overlapped the new display. The updated build left it clear. |
| Two backpacks | Left sticks moved separate highlights on two 4 × 2 grids. Tested allocation, transfer and splitting. Simultaneous attempts to use the last citrus consumed one. P1 sent berries and P2 ate them. |
| Building | P1 built and walked on a bridge while P2 mined. P2 placed a furnace. Later the two controllers confirmed different bridge tiles in one synchronized input report. Both structures appeared. Ten wood became two, one allocated to each player. Both bridges survived reloading. |
| Crafting | P2 made coal for two wood. Both confirmed different jobs at the same furnace. One iron ingot started, ore went from 12 to 10 and coal from one to zero. The other player saw the busy state. P2 picked up the ingot. |
| Shared skills | P2 finished mining an ore deposit and the team reached level 2 with one skill point. Fixed a blocked Back button and a switch to the wrong controller in the skill room. On the final build P2 opened the tree, backed out of a skill preview, opened it again, held A to learn Industry and left with B. P1 separately opened and exited the same tree. Both players returned. |
| Shared unlocks | The same furnace went from seven recipes to nine on both controllers. P1 highlighted Steel while P2 highlighted Glass. Both saw all nine again after a reload. Only the recipe availability was checked for these two items. |
| Optional personal levels | With personal leveling enabled, P2 reached level 4 with 2 XP and a stamina cap of 106. Those values persisted across restart. Returning to the default shared mode followed team level 2, with a stamina cap of 102. Skills stayed shared. |
| Hunger and rescue | P2 exhausted stamina, lost three hearts and went down while P1 remained healthy and mobile. Moving P1 next to P2 restored P2 with two hearts and 30 stamina. P2 then built the furnace. |
| Disconnect and solo | Removed and reconnected each virtual pad individually. P2 could rejoin with Start. Reconnected both together. After P2 left with View + Start the solo menu worked. P2 could join again. |
| Saves | Across five process restarts and a return to the title, checked the partner’s current health, stamina, tool, stack shares and level. The final reload restored four allocated stacks and 28.3 stamina. Close saves reported no pending writes. |

The earlier 0.6.0 diagnostic build separately exercised enemy damage, P2 rescuing P1, both falling, a land purchase and forced dungeon entry and return. Those tests used simulated input and test setup commands. They are historical evidence only. The new P1 rescue countdown and temporary heart masking have offline coverage in 0.7.0.

## Offline verification

Run the following from the package root after installing the compiler prerequisites in [COUCH.md](COUCH.md#rebuild).

    powershell.exe -NoProfile -File tools\gametest\offline.ps1
    powershell.exe -NoProfile -File tools\gametest\couch_save_test\Recover.ps1 -SelfTest

The nine offline suites exercise 179 groups. Input 1, backpack and menu 79, actor 24, camera 11, crafting 19, placement 11, saving 21, backup 4 and deployment 9. The recovery command has its own check. These tests use fixtures. They do not measure real hardware, launch the game or change a Steam world.

## Before trusting a long campaign

- Use two physical controllers on a new Classic world. Check the actual TV’s legibility, stick drift, vibration, Steam Input ordering, waking from sleep and reconnection.
- Private panels keep the world live. Enemies and hunger remain a risk. Full menus, unique conversations, purchases and the skill tree can pause or move the whole game. A single station accepts one active job. Special rooms can temporarily remove P2.
- Late bosses, puzzles, rare weapons, every passive ability, every station, long sessions and all room transitions have not been played through. P2 is a separate local actor with custom movement and combat. Native mechanics can still target P1.
- Keep backups. P2’s profile lives on this PC. Real power loss, restoration across machines and arbitrary mod combinations are unverified. Report issues with the Steam build, controller models, display resolution, steps and which player opened the menu. Keep saves and personal account data private.
