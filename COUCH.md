# Forager Couch 0.8.0

A Windows prototype for **one Steam instance, two XInput controllers and one TV**. Start with the [TV guide](Quick%20start.html) or [full controls](START.md). See [test results](TESTS.md) for what has run in Steam Forager 4.1.9, what uses simulated game objects and what still needs physical controllers.

## Install or remove

Close Forager and back up `%LOCALAPPDATA%\Forager` and `%LOCALAPPDATA%\ForagerCouch\Profiles` if they exist. Extract the archive to a new writable folder and double-click **Install.cmd**. The script accepts a clean installation, the same release or the exact supported 0.7.0 DLL. During an upgrade it keeps a verified copy in **Forager-Couch-0.7.0.rollback** in the extracted folder. Keep the folder intact. Use **Rollback.cmd** there to restore the previous DLL, or **Uninstall.cmd** to remove local co-op. The scripts leave worlds and partner records in place. See [migration and recovery](tools/gametest/couch_save_test/README.md) before resuming an old island.

The installer locates app 751780 in the configured Steam libraries. It checks build 6160665 and the original Forager.exe and data.win hashes, checks the DLL and refuses an unknown version.dll or Workshop bridge. It stages the new DLL beside Forager.exe and writes an installation receipt in the package folder. Uninstall can remove the recognised mod after a Steam update. Keep the exact package used to install it. A rebuild can have a different checksum.

Launch Forager normally through Steam. Start a new Classic world without other mods or load your existing Classic co-op world. Once P1 can walk, press **Start** on the second pad. For solo play, leave P2 unjoined. This design uses a single game license and Steam session.

## Changes in 0.8.0

- Either player can buy adjacent land from a private map. Both players spend the same coins.
- Each player has a cursor in **Team skills**. Either player can learn a skill for both from a private panel in the overworld. Forager’s full tree remains available.
- **Team XP pace** adjusts shared experience while both players are joined. The default adds 80% to the work needed for the same XP. Solo play keeps the ordinary rate.
- A running station can have one follow-up order while its owner stays nearby with the panel open. The mod can also recognise eligible recipes after two separate single crafts.
- P2 can follow P1 through dungeon and interior transitions, use a private backpack and attempt a rescue. Support covers rooms 14–24. The whole party shares one camera there.
- Matching 0.7.0 partner profiles carry over without conversion. The mod clears indoor coordinates before saving an overworld position on return.

## Supported actions and limits

- P2 uses A for private crafting at supported stations. Both players can use LT + A in the overworld. Four early furnace recipes are supported. Another 36 candidates depend on English labels, IDs, stock, unlocks and native fields. A busy station shows progress when available and X toggles its reminder. Y triggers the game's own station action, which may interrupt a job. [Crafting notes](tools/gametest/couch_craft_test/README.md) list the conditions and sources.
- P2 can try nearby NPCs and ordinary treasure chests. A second press needs a displayed prompt and unchanged target and cost. Native dialogue and reward screens may still pause both players. Unsupported requests, frozen chests, gates requiring a scene change, blood altars and inventory-funded puzzles may need P1. Ten free puzzle interactions include mirrors, braziers, terminals, pillars, bells, lanterns and cubes. These were tested primarily with synthetic events. One live check targeted an already lit lantern.
- P2 can dodge, hit several enemies with a sword and return for a revive if stranded. The shared-level option uses the host's permanent heart upgrades as a minimum. When both fall, the game handles P1's death. P2 still needs help after P1 returns. Mod weapon effects, cooldowns, meals and levelling can differ from vanilla.
- Both players have their own 4 × 2 inventory grid, supplies, tools, filters, build tracking, four controller help pages, island pins and nearby request lists. Browse with the stick or Up and Down. D-pad Left gives one and Right takes one. X in Tools or LT in Supplies lets either player eat. Spending from the backpack on a P2 quick craft, placement or immediate NPC/chest action draws on P2's allocation first. Native actions and storage still use shared totals.
- The inactive controller can sort shares in a small backpack while a native menu is open. An interrupted personal panel can return with new data. Building cursors never confirm themselves on return. World actors are kept in the camera bounds during map handoff where possible. Both status indicators show portraits and island codes when Extra HUD is on. The compact layout leaves room for the native settings on a 4K screen.
- The full skill screen uses a separate avatar in room 9. Return to the same world slot and release both pads so P2 can resume. Press Start again if needed. A saved pad swap only applies to joined play.

## What runs independently

- Both controllers have their own backpack panel, help page, selection, item-share controls and quick crafting panel. Neither personal panel requests a pause. The overworld camera leaves space for personal panels. In Auto, two nearby players browsing at once share a view between the panels. The camera can split when you move apart or one person keeps walking. The rest of the world stays live. The controller tester is an exception and captures both controllers.
- Quick crafting checks the installed recipe data, quantities, ingredient counts, unlock and idle state. It supports the four early furnace recipes and batches of up to ten. The native inventory provides the materials. Forager advances each accepted job and grants the output. If two people choose one furnace, only one job can start. P1 is checked first on a simultaneous frame. A stale selection or changed inventory can require a fresh selection or confirmation.
- D-pad Right opens a personal structure list. LB and RB change categories. A starts an independent placement preview. Aim with the D-pad or stick, press A to build and B to cancel. Both cursors use the game’s placement rules and shared stock. Two players can confirm on the same frame. The first accepted placement can use the last materials or occupy a tile.
- Press **A** on a running job to choose the next recipe and quantity, then **A** to queue it. Stay close with that panel open. The queue holds one follow-up across both players at a station. Materials remain available until the station is free. The mod rechecks the full order before starting. **B** cancels the follow-up. Losing the station, leaving, disconnecting, opening a shared screen or running short on materials can also cancel it.
- To teach a recipe, use **LT + A → Y** on an idle station and make a batch of two stackable items from backpack stock. For singles, make one item, collect it into the pack and keep it. Use the same shortcut at the same idle station and make another single. Two matching paid singles teach only a one-at-a-time recipe. The station, item, ingredients, payment and duration must match. These extra recipes last until co-op ends or the room changes.
- **D-pad Right → X** opens a private land map in the overworld. Choose a tile sharing an edge with owned land. Release the stick, tap **A** to review and **A again** to spend from the actual shared wallet. **B** cancels the offer. The game supplies the price. Confirmation checks the current offer, biome, ownership, adjacency and funds again. A purchase invalidates both players’ previous offers. If the private offer is unavailable, **Y** opens the shared map. Check the highlighted sign and price before buying there.
- **D-pad Up → click left stick (L3) → RT** opens your skill panel. Both players see the same point count and unlocks. Browse with the D-pad or stick. In the overworld, choose an available skill, release other controls and hold **A alone** for 75 steps. A change to the shared tree can cancel the hold. Check for **Learned** and a decrease of one point. To use the original tree, including for Pet, press **Y → LB** for **Gear → Skills**. Select the skill, tap A to inspect, then hold A to learn. B returns to Tools on the private panel.
- The full inventory, full Build and land map, save screen, full skill tree and most station screens can pause both players. A full menu suspends eligible panels and cancels placement cursors and follow-up orders. The shared map can pan away from characters. Click P2’s left stick to return borrowed controls manually.
- P2 has separate health, energy, a tool selection, colour and decoration. The main bar shows Team XP. By default P2 follows that level. In Personal mode the extra cyan bar tracks P2’s progress from damaging enemies and harvesting resources. A hit grants one personal XP, or three for a finishing blow. The threshold is ten times the current level, capped at level 100. The partner level affects P2’s maximum health and stamina. It grants no separate skill points. Skills, gear and world unlocks remain shared. Friendly fire starts off. P2 can switch unlocked weapon classes without changing P1's active selection. Some special tools, advanced gear effects, enemy interactions and foods are unsupported. P2 arrows use a line trace.
- Item allocations divide the real backpack. A stack is never duplicated into a second save. Both players' materials remain available to native crafting and host actions. P2’s share is capped against current totals. Vault stock stays shared.

## Team XP pace

On controller 2 tap **View**. Find **Team XP pace** on the first page, one row below **Co-op**. Use Left or Right and save with A or B. **Normal** credits the full amount. **50% more effort** credits two thirds, and **80% more effort** credits five ninths. The last option is the default for fresh installations and upgrades.

If each player does as much work as a solo player, the default credits 10/9 as much XP in the same time, about 11% faster than solo. The pace changes future team gains. Forager still applies bonuses and rounds individual awards. The optional cyan P2 bar is controlled separately under **P2 level** on page two.

## Rooms and rescues

The overworld supports Auto zoom, split and merge, plus Shared view with a distance limit. **P1 leads through doors.** Both characters occupy one room. Dungeons (14–21), the Wizard Tower (22), Druid Tree (23) and Museum (24) use the original shared camera. Release sticks and buttons during the transition so the controls can rearm. P2 regroups near P1. Either player can reopen a private backpack with Up. Return to the overworld for building, purchases and quick crafting.

P2 can try the tower bookcase, P1’s wardrobe, museum bundles, the archaeologist and eligible reward chests. Aim nearby with a clear path, tap A alone, check the prompt and tap A again within 2.4 seconds. The game handles menus, donations and rewards. Unsupported interactions and exits stay with P1. Testing is incomplete for puzzles, late bosses, doors, very large islands and long sessions.

**If P2 falls**, P1 stands beside P2 for 90 game steps. **If P1 falls** in Classic play, look for the empty heart and timer. P2 holds A nearby for 90 steps within a 720-step window. These rules also apply in party rooms 14–24. A stranded P2 can hold LT + B for 90 steps to regroup, then start the rescue separately. Keep a clear path. A brief P2 disconnect leaves only the remaining time. If both fall or the timer expires, Forager handles P1’s death. An arrival, shared screen, co-op settings or the 600-step cooldown after a rescue can skip the window. Internally the game holds P1 at one heart during a rescue, so an autosave could capture that state.

## Saves and backups

Forager owns world objects, shared stock, currency, active crafting jobs and the P1 save. The mod stores `controls.txt` and the partner record under `%LOCALAPPDATA%\ForagerCouch\Profiles`. Controls are shared on this Windows login. Changing Team XP pace creates `xp-pace.txt` in the same folder so the controls file stays readable after a rollback. The partner record stores stats, location, tool, cosmetic, personal level and item shares. It stays on this PC. Steam Cloud can sync the world separately. A rejoin tries the previous nearby walkable position or regroups by P1.

**Upgrading from 0.7.0** uses the existing profile format. Load the same world under the same account on the same PC. No helper is needed when the record matches. For 0.6.0 or earlier, remove the old DLL with that release’s uninstaller and follow the [recovery guide](tools/gametest/couch_save_test/README.md) only if you want to carry over an unstamped partner.

The mod checks the active Steam account and the local Auto-Cloud marker when present. An unverified account suspends P2 saving. It matches records by account, slot, folder creation time and a stamp of `Data.cin`. Existing records can follow normal solo saves after a match. An old unstamped record, a different world in the same slot or changes made elsewhere can cause a new P2 profile to appear. The old copy is preserved. Identical world contents cannot be distinguished. Replacing files while Forager is running can look like a normal autosave.

The mod checks for changes about every two seconds and on normal return to the menu. A new world may need its first autosave before P2 can save. An unreadable, externally changed or missing file can suspend writing. The partner record is replaced atomically but Forager saves the world separately. A crash or cloud rollback can put the two out of step. With automatic backups on, successful profile changes normally keep one earlier revision with the suffix `.previous`. If a final save fails, the mod tries to store a separate file in `Profiles\Recovery`. A write failure or forced exit can still lose unsaved changes.

Automatic local snapshots are enabled by default for directory-based worlds. On joining and about every 20 minutes in co-op on the island, the mod tries to capture the last on-disk .cin files, plus existing partner and controls files. It checks headers and table bounds, compares the world file list and timestamps, then reads each new file back before publishing a timestamped folder in **Profiles\Backups**. Skip any .partial folder. The 64 MiB world limit and 512 MiB backup budget can stop further snapshots. No previous snapshot is pruned automatically. The synchronous copy may cause a brief hitch. This is supplementary protection and does not capture unsaved play.

For manual backups, close Forager and copy both folders named under Install or remove together. To recover progress, preserve the current files and read [Partner saves and recovery](tools/gametest/couch_save_test/README.md). The included `Recover.ps1` prepares a partner record from copies of a previous and current profile. It cannot verify the island is the same. It never rewrites the world or automatically installs the result.

## Rebuild

The DLL checks the original game files again at launch. Local item collection and XP handling replace the upstream network handlers. The mod draws the installed game’s heart sprite, panel borders, icons and font. The package excludes game artwork, audio and maps.

Based on [melogo5/forager-coop](https://github.com/melogo5/forager-coop/tree/861a0cf7ad0652aff2e3be46cc04c3cec29ea069) with MinHook v1.3.4 at c3fcafdc10146beb5919319d0683e44e3c30d537. See LICENSE and native/third_party/minhook/LICENSE.txt. This package contains the native build sources and vendored dependency. The entry points in local.cpp and couch*.cpp reuse the upstream character, puppet and world event hooks. The local build excludes the online session, guest save exchange and Workshop bridge. The source list is in `native/local-sources.txt`. The public package omits the private lab server and live diagnostic commands. All sources required to rebuild the release and run offline checks are included. No Steam client or ownership check is modified.

Build in a separate copy of the package to keep the installer and rollback files intact. On Windows, install Visual Studio 2019 Build Tools with x86 C++ and Windows SDK 10.0.19041.0 or a compatible later toolchain. Extract to a short local path. In PowerShell from the package root run

    powershell.exe -NoProfile -File native\build.ps1 -Version couch-0.8.0 -Jobs 1
    .\tools\GamepadCheck\Build.cmd

The second command builds the optional standalone controller checker with the .NET Framework x86 compiler. The first builds native\build\version.dll and the accompanying checksum. Compiler timestamps can change hashes. Compiling and running the offline checks in TESTS.md do not need game files, a running Steam client or controllers. Use the original installation folder to remove a previously installed custom build before switching to a new custom build.

Run the eleven offline suites and the separate recovery check from the same directory.

    powershell.exe -NoProfile -File tools\gametest\offline.ps1
    powershell.exe -NoProfile -File tools\gametest\couch_save_test\Recover.ps1 -SelfTest

To make a fresh ZIP after both builds, use Python 3 and run python tools\pack_couch.py path-to-new-package.zip. Existing archives are preserved. The packaging script includes the build sources, controller checker, scripts and tests. It checks the release digest and excludes lab binaries, installation receipts, screenshots and game data.
