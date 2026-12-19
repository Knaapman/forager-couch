# Offline backpack, furnace and menu tests

On Windows, install the Visual Studio C++ x86 build tools and Windows SDK. Run this command from the repository root in PowerShell.

```powershell
.\tools\gametest\couch_bag_test\run.cmd
```

The script compiles the production backpack, furnace and menu code into a standalone test, runs it and returns zero on success. The compiler writes to the local ignored `build` directory. A failed check reports its source line and exits with a nonzero status.

The test simulates a 40-column grid with item IDs and counts in separate rows. It checks transfers in both directions, pickups, changing inventory while the menu is open, food and arrow consumption, shared mode and recovery from stale counts.

The meal tests use simulated host hearts, energy and item removal. P1 can eat via X in Tools or LT in Supplies. P2 can use the same controls or A in Supplies. Both see their own allocation and total. Without the named energy accessors, P1 can only heal a missing heart. The tests cover this fallback, competing meal requests, held triggers, compact single-item transfers, returning to a nested selection and resuming interrupted placements in the blueprint picker. Host energy access and the actual meal effects need live verification.

Furnace tests cover distance, cancellation, recipe locks, batch limits, competing confirmations, and refunds after failed payments or queue writes. Concurrent panel tests check independent selections, held directions, paging and resource conservation.

Build tests use a synthetic structure table, calculated prices and simulated unlocks. They cover separate categories and material labels, changed prices at confirmation, missing data, a malformed recipe, failed cursor creation and simultaneous requests for two distinct placement cursors. The controller simulation checks that the full build menu receives one tab edge and the native land map receives two without any automatic A. The fixture cannot test collision, actual placement, land ownership or payment by the game.

The private placement double tracks two preview instances with separate IDs, owners and structure selections. The harness checks independent cancellation with B in either order, partner movement and browsing, preview reuse after cancellation, and cleanup of both cursors on full menu or disconnect. Cursor motion, rendering and interactions with the game's placement object need live testing.

The land panel double simulates an adjacent tile and an unavailable map. Its A action only tests the fallback. The separate view suite covers the private offer and confirmation flow. The tests verify that B returns to the previous build selection, A and Y request the native map, failed previews fall back to the native menu, and manual navigation cancels delayed sign focus. They check tab and focus timing through the production dispatcher. Actual map discovery, sign selection and purchases require live testing.

`menu.cpp` compiles the production `couch_items.cpp` separately. The test drives `HostStep` followed by `Tick` for each simulated frame, in the same order used by the game integration. It checks which player can still move, which controller requests the full menu, what happens when both confirm on the same frame and whether control returns after placement, timeout or disconnect.

The harness simulates GameMaker calls, controller reports, display output and profile storage. No game installation, network, saves or controllers are required. A pass verifies menu decisions and movement flags. Actual movement, native menus, controller hardware and rendered screens still require gameplay tests.

The second executable, flow.cpp, connects the production XInput filter to these menu functions and the help and settings code. It feeds simulated reports into both device slots. A small test runner models native B and RB presses and records drawing anchors. It cannot confirm actual game frame ordering, screen text widths, native character movement or hardware routing.

Preview 3 also checks returning to the correct selection after a shared menu, compact backpacks, supply transfers, native interaction prompts and ten puzzle events. A deterministic stress test interleaves 40,000 private actions over 20,000 simulated inventory frames and compares every stack to the expected inventory. The separate placement suite exercises the actual placement implementation.
