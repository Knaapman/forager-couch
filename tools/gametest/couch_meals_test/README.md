# Full inventory meals

Run `run.cmd` with the MSVC x86 C++ build tools and Windows SDK installed.
Keep the sibling `couch_bag_test` folder alongside this folder. This test
shares its game doubles and compiles the production bag and controller code.
It does not launch Steam or Forager.

The test simulates the return address and arguments of the Steam 4.1.9
inventory's Use action. It checks which calls reach the original script,
whose health and energy change, and how many items and shares are spent.
The original script is a counting double. Native animation, menu focus,
script return handling and real controller timing need a running game.

Run `run.cmd party` for the shared inventory build. This adds simulated
assistance, food favorites, private options and the four-seat menu checks in
[`parity.inc`](parity.inc). Every seat reads the same synthetic native tables.
The fixture checks the 64 skill positions in each visibility state, 41 gear
slots, 103 feats, 319 inventory rows and fractional coin prices. It also
checks the team request and ping against changing NPCs, stock, rooms and
controller assignments. These checks cover panel state, text, drawing calls
and simulated inputs. They cannot establish real font fit or physical
controller behavior.

For a live party check, favorite food from the shared pack with **RT**, open
**L3** then **R3** to reorder it, and verify that **Down** restores just the
player who pressed it. Check the stock after a teammate consumes the last
portion. Have a different player open **Tools → Requests** and mark a
spoken NPC with **X**. Use **R3** there to toggle the shared objective.

## Legacy split inventory

For a live check, assign two berries to P2, leave both players low on energy
and record their starting energy. Let P2 use one berry from the full
inventory. Confirm that only P2 gains energy and both the total and P2's
share fall by one. Give the menu to P1 and try to eat the last berry.
With separate bags enabled, P1 should see that the berry belongs to P2.
