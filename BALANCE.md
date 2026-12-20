# Forager Couch · Alpha 6 balance

The party shares a backpack, gold, skills and unlocks. Levels are shared by default. Each player has their own hearts, stamina and belt. Using a food item or a Healing Potion spends one serving and benefits only the recipient.

The previous two-player presets are a starting point for testing larger groups. Record actual party size, time in combat and damage per seat before drawing conclusions about difficulty. See [settings](START.md#balance-and-local-measurements) and [local reports](MEASURE.md).

## Team XP pace

P2 can change **Team XP pace** on page one of the View menu. The default **80% more effort** gives the party **5/9 of eligible manual XP** while any guest is active. The mod carries fractional credit forward. The same multiplier applies with two, three or four players. Solo XP and identified mining rod XP keep their full value.

Suppose each person can earn 90 base XP per minute on their own and everyone works at that same pace. Here is how the settings compare for manual work alone.

| Players | Normal | 50% more effort | 80% more effort (default) |
| --- | ---: | ---: | ---: |
| 1 | 90 | 90 | 90 |
| 2 | 180 | 120 | 100 |
| 3 | 270 | 180 | 150 |
| 4 | 360 | 240 | 200 |

In this example, the default setting lets two equal gatherers earn about 11% more together than one alone. Four gatherers could earn over twice as much. Automation, travel and time spent in menus all affect the result. A mining rod still runs once for the island.

## Combat and rescue

After P2 joins with **Start**, tap **View / Back** on controller 2. Use **LB / RB** to reach **3 / 3**. From the first page, one press of **LB** gets you there. Use the D-pad to select a row and change its value. Press **A** or **B** to save. The world stays live.

| Combat preset | Melee vs enemies | Melee vs bosses | Time per fallen player |
| --- | ---: | ---: | ---: |
| Original (default) | 100% | 100% | 12 sec |
| Casual | 100% | 100% | 18 sec |
| Balanced | 100% | 67% | 12 sec |
| Challenging | 80% | 57% | 12 sec |

All four presets use **Team hits**. The percentages show the lowest share of ordinary melee power under each rule, rounded to the nearest percent. Use **Original** to restore the previous combat settings. Presets leave Team XP, incoming damage, inventories and logging alone.

- **Team hits** applies to the same enemy only. The first hit lands at full strength. Each player's latest damaging hit can affect one follow-up by another player within 180 gameplay steps, about three seconds. Hits on different targets stay at full power. A missed or immune hit does not use up a follow-up.
- **Two alive** applies the selected power to every supported hit while at least two characters are standing. Use this for a tougher fight even when a teammate is busy building.
- **Custom** appears if your combination differs from a preset. Choose 100%, 80%, 67%, 57% or 50% separately for enemies and bosses. Choose 9, 12 or 18 seconds for each rescue. Stand close and hold **A** for 1.5 seconds to revive. The timer stops during a shared pause. If a timer expires or everyone falls, Forager handles defeat. Changing the setting cannot extend a rescue in progress.

The mod saves these preferences in `%LOCALAPPDATA%\ForagerCouch\Profiles\balance.txt`. They apply to this Windows login. The world, partner record, controller preferences and XP pace keep their existing formats.

## Why start with Balanced for testing?

Suppose each player normally hits a boss for 15. With **Balanced**, a sustained alternating sequence starts at 15, then 10, 10 and 10 before native bonuses or rounding. Two equal attackers would settle near 1.33 times solo damage. If one partner deals just 1 point, the next 15-point attack keeps 14.5. Further attacks from the same player return to 15 until the partner hits again.

The calculation divides a qualifying hit by 1.5 for Balanced bosses. In Team hits, the reduction is also capped at half of the partner's last observed HP loss on that boss. The equivalent factors for 80%, 57% and 50% are 1.25, 1.75 and 2.0, with caps of 25%, 75% and 100% of that loss. These are arithmetic examples. Actual fights include bonuses, timing, other damage sources and immune phases.

## Scope of this experiment

- Only identified direct pickaxe and sword attacks against enemies are eligible. Boss targets are Slime King, Toxic Guardian, Skeleton King, Great Demon, Thunder Elemental, Ice Wizard and Dark Beet. Their HP, phase thresholds, drops and rewards are left to Forager.
- Scaling is limited to the main island world and the four supported dungeon rooms. Fewer than two standing players, the Void and transitions bypass it. Recent hits expire when changing rooms, combat settings or party state.
- Combat settings leave harvesting, projectiles, rods, companions, potion recipes, spawn rates, crafting and prices unchanged. Timed P2 potions are still experimental work in [the separate timer tests](BUFFS.md). The [spawn study](SPAWNING.md) has its own build and cannot request extra spawns.
- **Measure play** defaults to on for this alpha. Turn it off on page three to stop adding [local statistics](MEASURE.md) to the mod log. If the optional combat hook cannot load, the menu reports that melee adjustments, rod XP detection and logging are unavailable. Unrecognized XP follows your selected team pace.

## Next live checks

1. With two physical pads on a disposable Classic island, compare Original solo and co-op against the same target with identical equipment. Confirm that tapping Start, disconnecting, rejoining and leaving never leave a damage modifier behind.
2. Repeat on Balanced and Challenging. Alternate hits, attack different enemies and have one player stop to build. Check a weaker weapon, a blocked hit and a ranged attack. Inspect the counters for both players.
3. Repeat the Slime King finish with ordinary gear and no test healing. Check a dungeon boss. Exercise a phase change, finishing blow, reward pickup, rescue and room transition. Extend to the other bosses only after the baseline agrees with the log.
4. Save, reload and verify that co-op preferences, shared items and progression survive. Check rollback on a disposable install. Compare the same tasks over matched active time before changing defaults.
5. Repeat with four physical controllers. Check the [test status](TESTS.md) before comparing a replay with a family session.

Forager Couch is an unofficial fan project, purely vibe coded for fun. Based on [melogo5/forager-coop](https://github.com/melogo5/forager-coop). See [LICENSE](LICENSE) and [MinHook's licence](native/third_party/minhook/LICENSE.txt).
