# Forager Couch

One Steam instance, one TV/monitor, up to four local XInput controllers. Windows Steam 4.1.9 build 6160665 only. This is a playtest preview. See the [controller guide](START.md) and [test status](TESTS.md).

**Quick start in Alpha 20.** Connect a controller before launching through Steam. Leave the controls at rest to go straight to the main menu. Forager still handles loading and initial setup. You choose Play and your save. Hold Shift during startup for manual input selection. If your pad connects late, choose Controller with Right and A.

A guest whose saved profile is temporarily busy can press Start again after the file is available. If a world changes to a known earlier revision while you play, the mod pauses profile updates to protect your saved party. Close Forager before restoring files. The game checks which controller is pressing Start before assigning a new guest. Everyone can still join together. Closing a queued order with B keeps it waiting. The station stays reserved while the next batch starts. You can check the queue on your phone. See [what each player can do](START.md#what-each-player-can-do) and the [family playtest](START.md#ten-minute-family-playtest). The family playtest used up to three physical controllers. A session with four physical controllers is still pending.

## Install or remove

Close Forager and back up `%LOCALAPPDATA%\Forager` and `%LOCALAPPDATA%\ForagerCouch\Profiles` if they exist. Extract **Forager-Couch.zip** to a new writable folder and double-click **Install.cmd**. This installs couch co-op and phone menus together. Every menu is usable with a controller. The script accepts a clean installation, the same build, the verified Forager Couch 1.2.0 DLL or specific recognized development builds. For other releases, run that version’s uninstaller first.

During a direct upgrade the installer keeps a verified copy of the previous DLL in the extracted folder. When upgrading from Alpha 11 or 12 on the same drive, it moves matching older phone folders there for rollback. It leaves changed folders in place. Starting with Alpha 13 the host uses a single folder. An upgrade from Alpha 13 through 20 verifies and archives that folder alongside the DLL. Changed files stop the upgrade. Keep the extracted folder intact. Use **Rollback.cmd** there to restore the previous DLL, or **Uninstall.cmd** to remove local co-op. Both leave worlds and partner records in place. See [migration and recovery](tools/gametest/couch_save_test/README.md) before resuming an old island.

The installer locates app 751780 in the configured Steam libraries. It checks build 6160665 and the original Forager.exe and data.win hashes, checks the DLL and refuses an unknown version.dll or Workshop bridge. It stages the DLL and the verified `ForagerCouch.Phones` directory beside Forager.exe and writes a receipt in the package folder. Uninstall and rollback remove the matching phone folder and leave unfamiliar files intact. Uninstall can remove the recognised mod after a Steam update. Keep the exact package used to install it. A rebuild can have a different checksum.

Launch Forager normally through Steam. On the main menu, look for green **Couch Co-op Ready** in the top right. **0 mods** is normal because the counter tracks Workshop mods separately. **Couch Co-op Off** means you can load a world and press **Start** on a guest controller to open co-op settings. Start a new Classic world without other mods or load your existing Classic co-op world. Once P1 can walk, let the other controllers rest briefly, then press **Start** on each one to join. Leave them idle for solo play. This design uses a single game license and Steam session.

## Phones on the home network

Everyone can play with controllers alone. Any guest can leave the party with **Select (View/Back) + B** during open play.

1. Use the same trusted Wi-Fi as the PC. With P2 in the game, hold **Select (View/Back) + Start** on P2’s controller for **3 seconds**. This starts local sharing and shows P2’s view-only QR code.
2. Tap **Scan QR code** in Couch Companion and point at the TV. Or use your phone’s regular camera to play in a browser without installing anything. Press **B** on the player list to resume.

**Another player?** Press **B** on P2’s code to see the player list. Choose a joined player, press **A**, choose access and confirm with **A**. For an already paired phone, select its player to change access. **Use and craft** lets the phone spend shared supplies.

**Need the Android app?** Press **Y**, scan the download code with your regular camera and install the APK. Press **Y** again to return. For manual pairing, tap **Enter address instead** and use the PC address and six digits on TV. Player codes work once and expire after two minutes.

On the player list, **LB** opens the PC controls. **X** then **A** disconnects the selected phone. **RB** then **A** stops sharing for the party. See [pairing, item use and crafting](companion/README.md).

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
- All characters and controllers stay local to the PC. The phone helper pairs each device with an existing player for menu access over the home network. The game checks item use and crafting against the current player, inventory and station. See the [host protocol](companion/server/README.md).

## Compatibility

The DLL checks the original game files again at launch. Local item collection and XP handling replace the upstream network handlers. The mod draws the installed game’s heart sprite, panel borders, icons and font. The package excludes game artwork, audio and maps.

Based on [melogo5/forager-coop](https://github.com/melogo5/forager-coop/tree/861a0cf7ad0652aff2e3be46cc04c3cec29ea069) with MinHook v1.3.4 at c3fcafdc10146beb5919319d0683e44e3c30d537. See LICENSE and native/third_party/minhook/LICENSE.txt. This package contains the native build sources and vendored dependency. The entry points in local.cpp and couch*.cpp reuse the upstream character, puppet and world event hooks. The local build excludes the online session, guest save exchange and Workshop bridge. The source list is in `native/local-sources.txt`. The public package omits the private lab server and live diagnostic commands. All sources required to rebuild the release and run offline checks are included. No Steam client or ownership check is modified.

## Rebuild

Build in a separate copy of the package to keep the installer and rollback files intact. On Windows, install Visual Studio 2019 Build Tools with x86 C++ and Windows SDK 10.0.19041.0 or a compatible later toolchain. Extract to a short local path. In PowerShell from the package root run

    powershell.exe -NoProfile -File native\build.ps1 -Version couch-2.0.0-alpha.21-dev -Jobs 1
    .\tools\GamepadCheck\Build.cmd
    .\tools\GamepadCheck\ControllerCheck.exe --self-test

The first command builds `native\build\version.dll`, its checksum and `version.dll.manifest`. The manifest records the build version and checksums for the DLL and its native source files. The next two build the standalone controller checker with the .NET Framework x86 compiler and run its self-test. The ZIP packer requires this checker. Direct installation from a built checkout works without it. Compiler timestamps can change hashes. Compiling and running the offline checks in TESTS.md do not need game files, a running Steam client or controllers. Use the original installation folder to remove a previously installed custom build before switching to a new custom build.

A clean checkout also needs the phone runtime and APK, even for controller-only play. The built ZIP already includes both. The fetch script verifies the archive and executable from the [official Node distribution](https://nodejs.org/en/download). For Android SDK and signing instructions see [the Android guide](companion/android/README.md). From a clean source checkout run

    python tools\fetch_phone_runtime.py
    powershell.exe -NoProfile -File companion\android\build.ps1
    python tools\phone_files.py

Rerun the APK build after changing Android or public files. Run `python tools\phone_files.py` from the repository root after every APK build and after changing any host, public or runtime files. Keep the approved component list in Deploy.ps1 in sync when adding files. Never include a signing key.

Run the offline suites and Python 3.9+ checks from the same directory. The audit134 folder contains regression tests for problems found in 1.3.4-dev. Run these on the new build too.

    powershell.exe -NoProfile -File tools\gametest\offline.ps1
    powershell.exe -NoProfile -File tools\gametest\couch_save_test\Recover.ps1 -SelfTest
    python -B tools\balance_report\test_report.py
    python -B tools\catalogue\test_audit.py
    python -B tools\audit134\run.py
    python -B tools\gametest\deploy_test\package_test.py
    .\companion\runtime\node.exe --test companion\server\server.test.mjs companion\tests\demo.test.mjs
    powershell.exe -NoProfile -File companion\native-tests\actions.ps1
    powershell.exe -NoProfile -File companion\native-tests\smoke.ps1
    powershell.exe -NoProfile -File companion\native-tests\phone-host.ps1

The optional [silent controller replay](tools/gametest/couch_hidden_test/README.md) runs separately. It checks controller routing, movement and camera framing using fake pads and a hidden software renderer.

    tools\gametest\couch_hidden_test\run.cmd

For a read-only check of your installed game’s object IDs, event numbers and parent objects, follow the [object catalogue instructions](tools/catalogue/README.md). This separate check needs the supported Windows game files.

To make a fresh ZIP after building all components, run `python tools\pack_couch.py Forager-Couch.zip`. The script checks the DLL and native source files against the build manifest, then verifies each archived file. If you change a native source file, rerun the native build before packaging. The ZIP includes the build sources, controller checker, bundled host, Android APK, runtime notices, scripts and tests. Existing archives are preserved. Lab binaries, installation receipts, screenshots and game data stay outside the package.

## Startup

On the supported Windows build the mod asks the game to move past both logo rooms. The first input picker can select a connected, idle controller while the game is in front. The picker saves that choice and handles the transition using its own Destroy event. A missing controller, a held control or a manual choice leaves input selection to the player. There is no automatic Play, save selection or guest join. Steam, game loading, other setup screens and Workshop initialization still take their usual time.

## Diagnostic startup

For offline checks, run the commands above. They do not need Steam. For the separate diagnostic DLL, use `powershell.exe -NoProfile -File native\build.ps1 -Lab -Jobs 2`. It builds into `native\lab`. Keep that DLL out of the installation package. The diagnostic build uses separate guest profiles but the game still uses the normal world storage. Use a disposable Classic island.

Diagnostic startup uses the upstream logo hooks and a one-shot controller choice. Only a neutral simulated report for device zero receives Right on the input selection screen. After the game polls Right and a release, one A confirms. Focus loss, a missing release or manual input on that pad cancels the automatic confirmation. Other devices, the title and the slot picker receive no scripted choices. Simulated inputs are local text reports in `%LOCALAPPDATA%` named `ForagerCouchInput1.txt`, `ForagerCouchInput.txt`, `ForagerCouchInput3.txt` and `ForagerCouchInput4.txt`. A connected neutral report is `1 0 0 0 0 0` with fields for connection, left X/Y, right X/Y and button mask. The regular DLL excludes simulated input and the scripted button sequence.
