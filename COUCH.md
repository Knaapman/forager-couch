# Forager Couch · 2.0.0-alpha.10-dev

One Steam instance, one TV/monitor, up to four local XInput controllers. Windows Steam 4.1.9 build 6160665 only. This is a playtest preview. See the [controller guide](START.md) and [test status](TESTS.md).

Alpha 10 ran at 4K with three virtual controllers in Steam Forager. Earlier previews ran with four virtual controllers. All four players completed land purchases. The family playtest used up to three physical controllers. A session with four physical controllers is still pending.

## Install or remove

Close Forager and back up `%LOCALAPPDATA%\Forager` and `%LOCALAPPDATA%\ForagerCouch\Profiles` if they exist. Extract the archive to a new writable folder and double-click **Install.cmd**. The script accepts a clean installation, the same build, the verified Forager Couch 1.2.0 DLL or specific recognized development builds. For earlier releases, run that version’s uninstaller first. During a direct upgrade the installer keeps a verified copy of the previous DLL in the extracted folder. An upgrade from the packaged Alpha 9 build creates **Forager-Couch-2.0.0-alpha.9-dev.rollback**. Keep the folder intact. Use **Rollback.cmd** there to restore the previous DLL, or **Uninstall.cmd** to remove local co-op. The scripts leave worlds and partner records in place. See [migration and recovery](tools/gametest/couch_save_test/README.md) before resuming an old island.

The installer locates app 751780 in the configured Steam libraries. It checks build 6160665 and the original Forager.exe and data.win hashes, checks the DLL and refuses an unknown version.dll or Workshop bridge. It stages the new DLL beside Forager.exe and writes an installation receipt in the package folder. Uninstall can remove the recognised mod after a Steam update. Keep the exact package used to install it. A rebuild can have a different checksum.

Launch Forager normally through Steam. On the main menu, look for green **Couch Co-op Ready** in the top right. **0 mods** is normal because the counter tracks Workshop mods separately. **Couch Co-op Off** means you can load a world and press **Start** on a guest controller to open co-op settings. Start a new Classic world without other mods or load your existing Classic co-op world. Once P1 can walk, let the other controllers rest briefly, then press **Start** on each one to join. Leave them idle for solo play. This design uses a single game license and Steam session.

## What runs independently

Every seat has its own controller, view assignment, tool selection, health, energy, private panel and menu cursor. Forager owns the shared inventory, coins, unlocks and world. Earlier builds used guest item allocations. This alpha ignores those labels without adding items to the native grid. A successful extra guest save combines the guest records under one world stamp. Keep a matching world and profile backup for rolling back to a two-player version.

Follow the player numbers and colors on the corner cards. They show individual hearts, stamina and belts. The team shares the XP bar and gold counter. **LB / RB** cycles the current player's belt. Guests can select their best tools plus supported items from their favorites or P1's toolbar. Tap **X** once to use a selected restorative on yourself.

Personal crafting and building show a compact filtered catalogue. The filters only work with recipes and structures the running game exposes to the mod. When everyone in a camera view opens a panel, the panels can expand for easier reading. Any player can use **D-pad Right → X** in the overworld to browse land, tap **A** to check a price and hold **A for one second** to spend shared gold.

A previously unseen or unsupported recipe may require the native menu. Vaults and Markets have private panels with one-second confirmation. Unsupported or ambiguous stacks may require P1 or P2 to use the original screen. Full-screen inventories, some stations, dialogue, travel and story events still have shared paths. Only P1 and P2 can open the full menu from the backpack by holding **Y alone for five seconds**. This can pause the whole party. During recognized boss encounters the mod blocks new personal and full menus.

The optional files `party-belts.txt` and `party-options.txt` under `%LOCALAPPDATA%\ForagerCouch\Profiles` store favorite IDs and player preferences. They hold no inventory or progression. Guest decorations use the existing world profile.

## Camera and rescue

Automatic view keeps your side when you cross paths or browse. Quick detours near the boundary usually keep the group together. A split starts with a crop of the old view and settles over about 0.3 seconds. A three-player group can take 60% of the screen when one player splits off. Stay together briefly to merge. An automatic reunion waits while it would move an open menu. Other views can still join on their side. The A prompt and name tag follow the camera where your character is visible.

A dedicated building view follows a distant cursor and points back to your character. In the overworld the camera can shift toward a nearby boss or show an orange **!** for one offscreen. Losing spare cameras can leave a guest offscreen without moving their character. **LT + B** regroups a guest with P1. Indoor movement still follows the original camera.

A distant fallen guest can hold **LT + B for 1.5 seconds** to return to a standing P1. The default 12-second timer keeps running. A nearby helper must still release **A** and hold it for **1.5 seconds** to revive them. See the [controller guide](START.md#split-and-reunite) for camera modes.

## Implementation notes

- `party_seats.h` distinguishes a participant, controller slot, local camera and connection. Game-thread scopes select guest state, including nested callbacks. A roster revision invalidates pending confirmations. The four seats are the total party limit.
- `couch_strip_hooks.h` targets the stock HUD draw calls for this build. `couch_home.cpp` draws the player cards and `couch_belt.h` defines their item order. The game still formats the coin counter and draws the team XP meter.
- `party_layout.h` groups nearby actors and assigns screen edges by their positions when they split. It keeps existing panes stable while separated. `couch_views.cpp` uses available GameMaker views and restores the original camera on exit.
- `party_rules.h` handles separate revival windows and group approval for sigils. `couch.cpp` samples the active boss objects, handles reconnects and runs one host update per game step. The game still owns its defeat, boss events and world transactions.
- `couch_bag.cpp` checks stock, connection, avatar and recipient vitals before using an item on another player. Normal food and Healing Potion 88 use the existing single-serving payment and meal logic. The private picker requires a visible, current selection. Quick assist checks distance, line of sight and target stability during a separate hold.
- `couch_trade.cpp` rechecks the station, quote, inventory and confirming player before a Vault or Market transfer. Sale proceeds arrive through the game's own coin drops. A changed offer requires a new hold.
- `couch_craft.cpp` tracks active stations and recipe selections. `party_ping.h` limits markers to the current room and party. `couch_favorites.h` stores item choices separately from the shared item counts.
- `couch_sample.h` flushes intervals on roster changes. [Local measurements](MEASURE.md) distinguish group sizes and participants without uploading play data.
- The connection field is preparation for a possible future host with several participants per computer. There is no remote transport, player authentication, replication, prediction or online crossplay in this build. A future host must validate incoming commands and synchronize results. Local actor and camera identifiers must stay local.

## Compatibility

The DLL checks the original game files again at launch. Local item collection and XP handling replace the upstream network handlers. The mod draws the installed game’s heart sprite, panel borders, icons and font. The package excludes game artwork, audio and maps.

Based on [melogo5/forager-coop](https://github.com/melogo5/forager-coop/tree/861a0cf7ad0652aff2e3be46cc04c3cec29ea069) with MinHook v1.3.4 at c3fcafdc10146beb5919319d0683e44e3c30d537. See LICENSE and native/third_party/minhook/LICENSE.txt. This package contains the native build sources and vendored dependency. The entry points in local.cpp and couch*.cpp reuse the upstream character, puppet and world event hooks. The local build excludes the online session, guest save exchange and Workshop bridge. The source list is in `native/local-sources.txt`. The public package omits the private lab server and live diagnostic commands. All sources required to rebuild the release and run offline checks are included. No Steam client or ownership check is modified.

## Rebuild

Build in a separate copy of the package to keep the installer and rollback files intact. On Windows, install Visual Studio 2019 Build Tools with x86 C++ and Windows SDK 10.0.19041.0 or a compatible later toolchain. Extract to a short local path. In PowerShell from the package root run

    powershell.exe -NoProfile -File native\build.ps1 -Version couch-2.0.0-alpha.10-dev -Jobs 1
    .\tools\GamepadCheck\Build.cmd
    .\tools\GamepadCheck\ControllerCheck.exe --self-test

The first command builds `native\build\version.dll`, its checksum and `version.dll.manifest`. The manifest records the build version and checksums for the DLL and its native source files. The next two build the optional standalone controller checker with the .NET Framework x86 compiler and run its self-test. Compiler timestamps can change hashes. Compiling and running the offline checks in TESTS.md do not need game files, a running Steam client or controllers. Use the original installation folder to remove a previously installed custom build before switching to a new custom build.

Run the offline suites and Python 3.9+ checks from the same directory. The audit134 folder contains regression tests for problems found in 1.3.4-dev. Run these on the new build too.

    powershell.exe -NoProfile -File tools\gametest\offline.ps1
    powershell.exe -NoProfile -File tools\gametest\couch_save_test\Recover.ps1 -SelfTest
    python -B tools\balance_report\test_report.py
    python -B tools\catalogue\test_audit.py
    python -B tools\audit134\run.py
    python -B tools\gametest\deploy_test\package_test.py

The optional [silent controller replay](tools/gametest/couch_hidden_test/README.md) runs separately. It checks controller routing, movement and camera framing using fake pads and a hidden software renderer.

    tools\gametest\couch_hidden_test\run.cmd

For a read-only check of your installed game’s object IDs, event numbers and parent objects, follow the [object catalogue instructions](tools/catalogue/README.md). This separate check needs the supported Windows game files.

To make a fresh ZIP after both builds, run `python tools\pack_couch.py path-to-new-package.zip`. The script checks the DLL and native source files against the build manifest, then verifies each archived file. If you change a native source file, rerun the native build before packaging. The ZIP includes the build sources, controller checker, scripts and tests. Existing archives are preserved. Lab binaries, installation receipts, screenshots and game data stay outside the package.

## Diagnostic startup

For offline checks, run the commands above. They do not need Steam. For the separate diagnostic DLL, use `powershell.exe -NoProfile -File native\build.ps1 -Lab -Jobs 2`. It builds into `native\lab`. Keep that DLL out of the installation package. The diagnostic build uses separate guest profiles but the game still uses the normal world storage. Use a disposable Classic island.

Diagnostic startup uses the upstream logo hooks and a one-shot controller choice. Only a neutral simulated report for device zero receives Right on the input selection screen. After the game polls Right and a release, one A confirms. Focus loss, a missing release or manual input on that pad cancels the automatic confirmation. Other devices, the title and the slot picker receive no scripted choices. Simulated inputs are local text reports in `%LOCALAPPDATA%` named `ForagerCouchInput1.txt`, `ForagerCouchInput.txt`, `ForagerCouchInput3.txt` and `ForagerCouchInput4.txt`. A connected neutral report is `1 0 0 0 0 0` with fields for connection, left X/Y, right X/Y and button mask. The regular DLL excludes these hooks and files.
