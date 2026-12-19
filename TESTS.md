# Forager Couch 1.0.0 test results

Tested through Steam on Windows with Forager 4.1.9, build 6160665. One game process, English, 1280 × 720, a disposable Classic world and **two virtual Xbox 360 controllers** connected through Windows XInput. Physical controllers and the full campaign still need playtesting.

## Installed release

We ran the Windows download's DLL on a copy of the 0.8.0 test island. We did not grant items, XP, skills or travel in this run.

| Check | Result |
|---|---|
| Upgrade | Tested the installer, rollback to the verified 0.8.0 DLL and reinstall. The final build loaded the level 3 island with 10 coins. Start on pad 2 brought back P2 with two hearts and 24.4 energy. |
| Ownership | Both players held their left stick buttons to exchange controller assignments, moved and swapped back. The two character records stayed separate. |
| Meals | P2 ate one berry. With five left both players held LT. Two debits occurred on the same frame and three berries remained. Each player gained five energy for that simultaneous bite. |
| Original Items screen | P2 ate the next two berries and could not use P1's last one. Closing Items returned control to P1. |
| Last serving | Both players held LT. Only P1 ate the last berry. Citrus stayed at two. With six berries eaten in total, the displayed energy went from 49 to 59 for P1 and from 24 to 44 for P2. Hearts stayed at three and two. |
| Reload and menus | Saved and loaded solo, then rejoined. The meters, remaining citrus and shared Industry unlock persisted. Opened both skill panels and then the land map beside P2's forge preview. P1 could walk with P2 still browsing. |
| Disconnect | Removed the second virtual pad during building, moved solo, reconnected and pressed Start. Both characters could move and swing. |
| Mining and cameras | P2 broke an ore node from 8 to 0 health. P2 received one stone and three iron ore. The view split top and bottom, then merged on approach. |
| Second reload | After saving and rejoining, the two grids showed 50 stone (24 and 26) and 36 iron ore (17 and 19). The final save closed with no partner writes pending. |

[Photo guide](https://github.com/Knaapman/forager-couch/blob/v1.0.0/docs/PLAY.md#one-berry-one-player) · [Earlier tests of buying land, crafting, skill purchases and XP](https://github.com/Knaapman/forager-couch/blob/v0.8.0/TESTS.md) · [Building and rescues](https://github.com/Knaapman/forager-couch/blob/v0.7.0/TESTS.md)

## Separate in-game diagnostics

Development builds used a disposable world, test equipment, stat changes and forced travel. The public mod excludes these commands.

- In the original Items menu P2 spent one berry and gained 5 energy. P1 stayed at 46.4. After changing control P1 spent another berry and reached 51.4 while P2 stayed at 33.5.
- Checked the effect of changes in maximum hearts and energy, movement, idle stamina, upgraded pick damage, rescue in both directions and recovery after both players fell. P2 dug up sand with a shovel at a stamina cost to P2 alone.
- Entered Crystal Cave with a test command, moved both characters and opened both packs. P2 turned a mirror and P1 used the regular exit to bring both back to the island. No complete dungeon run was attempted.

## XP balance

The default pace is **80% more effort** while P2 is joined. Nine base XP become five before skill bonuses. Small awards carry their fractional remainder into the next award at that pace. Equal output from both players would give about 11% faster progress than solo. Actual timing depends on how you play. The previously earned level and XP remain intact. P2 can change the pace with **View**. Solo uses the normal rate.

## Offline verification

With the [build prerequisites](COUCH.md#rebuild), run these from the package root.

    powershell.exe -NoProfile -File tools\gametest\offline.ps1
    powershell.exe -NoProfile -File tools\gametest\couch_save_test\Recover.ps1 -SelfTest

All 292 groups passed across thirteen suites. Input 11, backpack and menus 108, actor 46, camera 15, crafting 30, placement 11, saving 22, backup 4, skills 8, XP 10, digging 10, inventory meals 5 and deployment 12. The separate recovery self-test also passed. These checks use fixtures and simulated input.

## Before trusting a long campaign

- Start on a new Classic world. Test both physical pads, Steam Input ordering, waking from sleep, TV legibility, stick drift, vibration and reconnection.
- Private panels keep the world moving, including hunger and enemies. Full menus, dialogue and the original skill tree can pause play or move the camera. Use the original tree for Pet. P1 leads through doors. Both players stay in one room.
- Both players draw from one stock of items. A station handles one active job. Stay in reach with the panel open for a follow-up batch. The original toolbar, rods and some effects and interactions still target P1. Some rare foods and potions are unavailable for P2. Direction markers can briefly overlap a character in split view. Coverage of weapons, skill effects, bosses, puzzles, stations and door combinations is incomplete.
- Keep local backups of the world and partner profile together. The P2 record is local. Power loss, recovery across PCs, long campaigns and other mods remain unverified. When reporting issues include the Steam build, controller models, resolution, steps and which player opened the menu. Keep personal files and account information private.
