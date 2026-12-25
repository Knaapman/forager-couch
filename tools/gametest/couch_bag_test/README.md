# Offline backpack, furnace and menu tests

On Windows, install the Visual Studio C++ x86 build tools and Windows SDK. Run this command from the repository root in PowerShell.

```powershell
.\tools\gametest\couch_bag_test\run.cmd
```

The script compiles the production backpack, furnace and menu code into two standalone tests, runs 169 groups and returns zero on success. The compiler writes to the local ignored `build` directory. A failed check reports its source line and exits with a nonzero status.

The test simulates a 40-column grid with item IDs and counts in separate rows. It checks transfers in both directions, pickups, changing inventory while the menu is open, food and arrow consumption, shared mode and recovery from stale counts.

P1 can eat via X in Tools or LT in Supplies. P2 has the same shortcuts plus A in Supplies and D-pad Down in the world. The quick meal prefers a healing food when hurt and sticks to berries, citrus, beets, cactus fruit, bread, cooked fish and cooked meat. Supplies previews the selected item's hearts and energy. Press LT twice for an eligible mineral after learning Calciverous. An intervening stock change cancels the offer. Automatic meals never select gems, minerals, rare artifacts or bottled fairies.

The meal tests use simulated nutrition rows, hearts, energy and item removal. Both pads use the installed game's item effects and shared Gluttony skill. The XP fixture checks the base award passed to the game's GainXp handler, which handles the team pace and other bonuses. P1's energy access uses the named helpers or the verified energy fields. With neither available P1 can only restore missing hearts. The suite also checks failed and competing meal requests, held triggers, stick navigation, emergency meal priority, protection against accidental gem spending and restoring P2 with one bottled fairy from an eligible share. Hardware, actual item data and the engine's full damage and XP paths require in-game testing.

Furnace tests cover distance, cancellation, recipe locks, batch limits, competing confirmations, and refunds after failed payments or queue writes. Concurrent panel tests check independent selections, held directions, paging and resource conservation.

Build material checks cover named costs, storage, missing stock, changing prices, paged shortages and both players across 15 screen layouts. Build tests use a synthetic structure table, calculated prices and simulated unlocks. They cover separate categories and material labels, changed prices at confirmation, missing data, a malformed recipe, failed cursor creation and simultaneous requests for two distinct placement cursors. The controller simulation checks that the full build menu receives one tab edge and the native land map receives two without any automatic A. The fixture cannot test collision, actual placement, land ownership or payment by the game.

The private placement double tracks two preview instances with separate IDs, owners and structure selections. The harness checks independent cancellation with B in either order, partner movement and browsing, preview reuse after cancellation, and cleanup of both cursors on full menu or disconnect. Cursor motion, rendering and interactions with the game's placement object need live testing.

The land panel double simulates an adjacent tile and an unavailable map. X requests only the private map. A keeps the interaction local and B returns to the previous build selection. The separate view suite covers private offers and confirmation. If the private map is unavailable, the original map still needs a fresh five-second Y hold. Manual navigation cancels delayed sign focus. They check tab and focus timing through the production dispatcher. Actual map discovery, sign selection and purchases require live testing.

`menu.cpp` compiles the production `couch_items.cpp` separately. The test drives `HostStep` followed by `Tick` for each simulated frame, in the same order used by the game integration. It checks which player can still move, which controller requests the full menu, what happens when both confirm on the same frame and whether control returns after placement, timeout or disconnect.

The harness simulates GameMaker calls, controller reports, display output and profile storage. No game installation, network, saves or controllers are required. A pass verifies menu decisions and movement flags. Actual movement, native menus, controller hardware and rendered screens still require gameplay tests.

The second executable, flow.cpp, connects the production XInput filter to these menu functions and the help and settings code. It feeds simulated reports into both device slots. The backpack, build and land handoff checks use the real five-second Y filter with a simulated clock. They verify that the panel is still private at 4.9 seconds and that a simultaneous request has only one owner. A small test runner models native B and RB presses and records drawing anchors. It cannot confirm actual game frame ordering, screen text widths, native character movement or hardware routing.

The suite also checks returning to the correct selection after a shared menu, compact backpacks, supply transfers, native interaction prompts and ten puzzle events. An ordinary P2 interaction can look past a non-interactive structure for a nearby usable station, while still checking walls. Chests and NPCs require A alone for confirmation. The animal doubles check an inclusive 16-pixel collision gap, motion, invisibility, failed distance reads, blockers, animal cooldowns, droid targeting and a shared pet. They verify dispatch to the native event using P2. Real item drops and the appearance of the A glyph still require a game test. A deterministic stress test interleaves 40,000 private actions over 20,000 simulated inventory frames and compares every stack to the expected inventory. The separate placement suite exercises the actual placement implementation.

The controller tests cover two players eating the same food on one frame. Separate servings can both succeed. Two held triggers on the last shared berry remove just one berry and leave the next row untouched. A change to your own share still cancels the action.

The shortcut tests cover both controllers tapping D-pad Down together, holding it, mixing it with a trigger and trying to eat while navigating menus. They also check pending conversations, separate shares, a last shared berry and a healing potion that must stay untouched. D-pad Left opens independent views of the same Team Skills tree. The fixture checks that holding the opening press leaves both cursors still, that B returns to gameplay after a shortcut and that the same behavior survives a shared menu. Opening skills through Tools still returns to Tools.

## Dungeon progression

The fixture models the normal boss key interaction in Ancient Tomb, Crystal Cave and Fire Temple. P2 can claim a loose key for the party by tapping A, reading the offer and tapping A again. A frozen key or chest shows a thaw hint. The game attaches the key to P1 and its own gate logic handles unlocking. Neither the mod nor this fixture spends a regular inventory key for this action.

The blue reward chest uses the same object as a locked chest. The tests change its sprite during confirmation and check that P2 sees a new offer whenever the cost changes. Frozen Crystal Cave chests need a thawed, grounded and usable state. Four Galaxy tower routes require matching destination, gear and dungeon fields. Their return portals wait for the game's reward chest check. Both use the game's own interaction event.

The fixture verifies event selection and expected arguments. Actual gate opening, reward delivery, portal destinations, room transitions and camera behavior need live checks.

## Interaction regressions

The menu fixture also checks the native controller sprite call for a chicken, traps, banks, shrines and slot machines. It substitutes a simulated sprite sheet and inventory. Test cases change the wallet, cooldown, wall, screen visibility and controller focus between selection and confirmation. A simulated native handler records the number of events and owns the test payment.

The flow fixture checks hidden side panels, team warnings over settings, character vitals during placement and the available space for confirmations with either partner browsing. These checks cover button routing and draw coordinates. They cannot verify actual sprite placement on screen.
