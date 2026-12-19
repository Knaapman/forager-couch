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

For a live check, assign two berries to P2, leave both players low on energy
and record their starting energy. Let P2 use one berry from the full
inventory. Confirm that only P2 gains energy and both the total and P2's
share fall by one. Give the menu to P1 and try to eat the last berry.
With separate bags enabled, P1 should see that the berry belongs to P2.
