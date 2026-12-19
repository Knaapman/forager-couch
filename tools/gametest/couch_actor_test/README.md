# Player and combat simulation

Run `tools\gametest\couch_actor_test\run.cmd` from the extracted source tree using Windows and Visual Studio x86 C++ build tools. The test compiles the production local player loop and actor code with fake world objects, game events, inventory, saves and pad reports. It covers bow aim and obstructions, tool changes, hunger and cooldown ticks, damage, revive, disconnect and room changes.

The synthetic world contains one resource, six enemy slots, water, a bridge and a movable wall. Tests cover 360 attack directions, four-target sword sweeps, high-tier resource harvesting, collision checks for blocked arrows, direct enemy contact, shared heart upgrades, recovery after both players fall and rescue line of sight. They exercise the production contact handler with fake enemy events. They do not execute the hook inside the game.

## Live checks still needed

Use only a disposable Classic world. In the overworld use **LT + X** on P2 to dodge. Hold the left stick for direction or use the aim direction when standing still. Verify the four-energy cost, the brief protection, cooldown and collisions near a bridge and dungeon doorway. Releasing LT while still holding X should never fire the bow.

Try a sword with several enemies ahead of P2 and one behind. Up to four distinct targets ahead may take damage. Cosmic and nuclear swords can also cut resources. Use an ordinary sword to leave vegetation alone. Check that loot, XP, enemy targeting, arrows and melee strikes agree with the actual game. The arc and weapon damage are mod behavior, so the exact native weapon effects and hitboxes can differ.

If P2 falls far from P1, hold **LT + B** on P2 for 90 steps to regroup. Stay within reach of P1 for another 90 steps to revive. Verify that neither player can revive through walls and that the ordinary death screen still works if both players fall. GameMaker timing, real controller feel, advanced gear effects, world loading and recovery after a real respawn need live testing.
