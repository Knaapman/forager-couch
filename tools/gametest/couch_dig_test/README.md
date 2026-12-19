# P2 shovel checks

Run `run.cmd` on Windows with the x86 MSVC Build Tools and Windows SDK installed.
The test compiles the production `couch_dig.cpp` against local doubles. It never starts Forager, loads a save or accesses a controller.

The ten checks cover all five shovel tiers, exact equipment on both actors, menu and room gates, malformed data, native script arguments, standing-tile drop attribution, multi-tile cost, a miss, exhaustion, a nested call, actor replacement, failed writes and exception cleanup. The fake runtime rejects any write outside the guest's temporary energy, energy-damage, meal and shovel cursor fields. It also checks that the cursor is private, that the native dirt selector is active during the swing and that the previous cursor value is restored afterward.

In a separate test world, equip an unlocked shovel, cycle P2's tool to it and move onto fresh ground. Use the normal attack control. Check that the outlined tile under P2 changes, P2 pays energy and P1's position, tool, inventory and stamina stay intact. Repeat on already dug ground and with an upgraded shovel. The fixture cannot establish actual native terrain behavior, drops, skill effects or controller feel.
