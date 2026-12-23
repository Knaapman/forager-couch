# Player and combat simulation

Run `tools\gametest\couch_actor_test\run.cmd` from the extracted source tree using Windows and Visual Studio x86 C++ build tools. The test compiles the production local player loop and actor code with fake world objects, game events, inventory, saves and pad reports. It covers bow aim and obstructions, tool changes, hunger and cooldown ticks, damage, revive, disconnect and room changes.

The pickaxe checks cover movement-only aim, a centered right stick, aiming opposite the direction of travel, the native marker sprite, size, offset and draw order and their visibility during personal menus and native transitions. They verify the controller's +140° left and −120° right swings through the actor pose and native tool rotation field, including a mid-swing reversal. A second executable also calls the production draw wrappers with synthetic mouse-coordinate reads at 360 headings. It checks P1 isolation and restores the previous draw context after a simulated exception. These checks use the bundled MinHook header and test doubles. Confirm game sprite orientation, resource depth, cursor animation and marker placement separately in a running world.

The rescue tests simulate 30, 38 and 60 frames per second, interrupted holds, pauses, controller reconnects and joining a reloaded world with zero saved health. They check that the original countdown continues during a disconnect and a fresh join can recover beside a living partner.

Additional cases cover View + Start during rescue, retained goals, a weapon or Quiver change during a shot, electric spike contact and two seconds of freeze after a damaging enemy ice bolt. Dodge and invulnerability should prevent the freeze. These are simulated events.

The synthetic world contains one resource, six enemy slots, water, a bridge and a movable wall. Tests cover 360 attack directions, four-target sword sweeps, high-tier resource harvesting, collision checks for blocked arrows, direct enemy contact, shared heart upgrades, recovery after both players fall and rescue line of sight. They exercise the production contact handler with fake enemy events. They do not execute the hook inside the game.

The combat fixture supplies a synthetic item table and checks that every attack requests the weapon selected by P2. It exercises fractional damage, permanent bonuses from spirit orbs, shared attack speed, glove and boot tiers, the Quiver, Ballistics, piercing Cosmic arrows, Renewal and Vampyr Wings. A separate stub checks that all five shovels route to one ground action in the overworld and suppress melee damage. The synthetic numbers let the tests distinguish individual tools. Actual damage comes from the installed game at runtime.

## Boss encounters

The simulation covers seven boss types, including Slime King and Toxic Guardian, which use a different object hierarchy from the other bosses. Sword and pickaxe swings can reach the near edge of a large boss's collision mask. Nearby smaller enemies can still take a sword hit. An ordinary four-target sword sweep never becomes a fifth strike. Hidden bosses, walls, missed attacks and a second hit on a defeated target are included in the checks.

The target's own game event handles a hit. It decides how much damage to apply, including the shared Destruction skill. The mod does not directly set a boss's health, change phases or assign its loot. The fixture emulates the event, so actual phase changes, rewards and damage multipliers need live verification.

Hostile skeleton arrows, boomerangs, Dark Beet shots and toxic projectiles can hurt P2 through the normal contact callback. An ice bolt must have an identifiable enemy owner. The tests cover missed, duplicate and friendly shots.

## P2 elemental rods

The actor fixture covers all six supported rods using synthetic targets, a chest, doors and electrical puzzle pieces. It checks unlocks, upgrades, a missing status field, Magic Scepter recovery, held-trigger timing, right-stick aim, energy use, walls, menus and the three-ray spread. These tests do not confirm a live puzzle solution or the behavior of an entire dungeon.

Use **LB / RB** to select a rod, aim with the **right stick** and hold **X** or **RT**. Rods use P2's own energy in the overworld and dungeons. Thunder and Storm consume 0.5 energy with a minimum 24-step wait. Ice, Blizzard, Fire and Meteor consume 0.75 energy with a minimum 36-step wait. The equipped Magic Scepter removes that extra delay. An upgraded rod casts three rays. Ballistics and arrows only apply to bows.

P2 casts follow the mod's line trace and use the game's damage event. Elemental effects depend on existing timers in the target. Thunder can energize supported receptors and Ice can freeze a small chest. Fire or Meteor can start the native melting animation on a frozen door or ice block. Direct hits on the frozen key or a frozen small chest in Crystal Cave remove up to 90 units of ice per cast. An initial 180 units requires two hits. The game decides when to allow interaction, solve the puzzle or grant loot. These casts differ from native projectiles. P1 still handles summoning, fishing and other special tools.

## Live checks still needed

Use only a disposable Classic world. In the overworld use **LT + X** on P2 to dodge. Hold the left stick for direction or use the aim direction when standing still. Verify the four-energy cost, the brief protection, cooldown and collisions near a bridge and dungeon doorway. Releasing LT while still holding X should never fire the bow.

Try a sword with several enemies ahead of P2 and one behind. Up to four distinct targets ahead may take damage. Cosmic and nuclear swords can also cut resources. Use an ordinary sword to leave vegetation alone. Check that loot, XP, enemy targeting, arrows and melee strikes agree with the actual game. The arc and weapon damage are mod behavior, so the exact native weapon effects and hitboxes can differ.

With Ballistics, aim at several separated enemies. P2 fires three rays per paid shot, with at most one hit per enemy in a volley. Try a Quiver with an empty backpack, then a Cosmic bow against two enemies in a line. Test a wall behind the first enemy. For shovels, aim the right stick to see an outline around the tile beneath P2. The outline shows the targeted ground cell even when the terrain cannot be dug.

Test both rescue directions. With a clear path, release A and have the survivor hold **A for 1.5 seconds** inside the default 12-second window. If separated, P2 can hold **LT + B** for 1.5 seconds to regroup. Start the rescue separately. Check the timer, interruption on movement or disconnect, wall blocking, recovery to half the maximum hearts rounded up and temporary protection. Verify that a timeout or both players falling triggers normal defeat and that P2 regroups after P1 respawns. Controller feel, advanced gear effects, world loading and recovery after a real respawn need live testing.
