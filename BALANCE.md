# Four-player alpha balance

The party shares one backpack and one progression track. Characters have their own health and energy. A single berry affects the eater. Eligible manual XP uses a 5/9 multiplier whenever a guest is active. The multiplier stays the same for two, three or four players. Solo XP and identified mining rod XP retain full value.

The previous two-player presets are a starting point for testing larger groups. Record actual party size, time in combat and damage per seat before drawing conclusions about difficulty. See [settings](START.md#balance-and-local-measurements) and [local reports](MEASURE.md).

## Historical two-player notes

# Forager Couch 1.3.0-dev

**Local test build for Steam Forager 4.1.9 on Windows.** Steam checks covered the installed build with two virtual Xbox controllers and a separate instrumented build. See [test results](TESTS.md) for what we checked. Physical controller testing is pending.

[Controls](START.md) · [Install, remove and rebuild](COUCH.md) · [Offline checks](TESTS.md) · [Measure a session](MEASURE.md)

## Keep playing while your partner browses

Load a Classic world and press **Start** on the second controller. Either player can use these controls while walking.

| Control | Action |
| --- | --- |
| D-pad Up | Open your personal pack |
| D-pad Left | Browse the shared skill tree |
| D-pad Right | Browse buildings. Press X here for land |
| D-pad Down | Eat one available serving from your share |
| A | Use the selected object. Supported stations open a personal panel |
| LT + A | Look for a station when something else is in the way |
| B | Go back or close your panel |

The world keeps running while you browse. Enemies can still hit you. For the original full screen, release the buttons and **hold Y for 0.45 seconds** inside a personal panel. Full menus, story scenes and rewards can pause both players.

## See what you still need

At a station, tap **Start** in your personal panel for the [recipe book](START.md#plan-a-recipe-before-you-have-the-materials). Browse with **LB / RB** and plan a batch with **Left / Right**. Even locked recipes show exact shortages when the game data matches a known recipe. Click the **right stick** to pin the list and go gathering. Each player gets a separate pin. **B** returns to your unchanged order. Planning costs nothing and the world keeps moving.

For buildings, tap **D-pad Right**. The materials table shows your shared stock, the current building price and how much you’re short. Click the **right stick** to track a building as well.

## Play together at your own pace

After P2 joins with **Start**, tap **View / Back** on controller 2. Use **LB / RB** to reach **3 / 3**. From the first page, one press of **LB** gets you there. Use the D-pad to select a row and change its value. Press **A** or **B** to save. The world stays live.

| Combat preset | Melee vs enemies | Melee vs bosses | Time to rescue either player |
| --- | ---: | ---: | ---: |
| Original (default) | 100% | 100% | 12 sec |
| Casual | 100% | 100% | 18 sec |
| Balanced | 100% | 67% | 12 sec |
| Challenging | 80% | 57% | 12 sec |

All four presets use **Team hits**. The percentages show the lowest share of ordinary melee power under each rule, rounded to the nearest percent. Use **Original** to restore the previous combat settings. Presets leave Team XP, incoming damage, inventories and logging alone.

- **Team hits** applies to the same enemy only. The first hit lands at full strength. Each player's latest damaging hit can affect one follow-up by the other player within 180 gameplay steps, about three seconds. Hits on different targets stay at full power. A missed or immune hit does not use up a follow-up.
- **Both alive** applies the selected power to every supported hit while both characters are standing. Use this for a tougher fight even when your partner is busy building.
- **Custom** appears if your combination differs from a preset. Choose 100%, 80%, 67%, 57% or 50% separately for enemies and bosses. Choose 9, 12 or 18 seconds to rescue either player. Stand close and hold **A** for 1.5 seconds to revive. The timer stops during a shared pause. A timeout or two players down sends the party through Forager’s normal Game Over. Changing the setting cannot extend a rescue in progress.

The mod saves these preferences in `%LOCALAPPDATA%\ForagerCouch\Profiles\balance.txt`. They apply to this Windows login. The world, partner record, controller preferences and XP pace keep their existing formats.

## Why start with Balanced for testing?

Suppose each player normally hits a boss for 15. With **Balanced**, a sustained alternating sequence starts at 15, then 10, 10 and 10 before native bonuses or rounding. Two equal attackers would settle near 1.33 times solo damage. If one partner deals just 1 point, the next 15-point attack keeps 14.5. Further attacks from the same player return to 15 until the partner hits again.

The calculation divides a qualifying hit by 1.5 for Balanced bosses. In Team hits, the reduction is also capped at half of the partner's last observed HP loss on that boss. The equivalent factors for 80%, 57% and 50% are 1.25, 1.75 and 2.0, with caps of 25%, 75% and 100% of that loss. These are arithmetic examples. Actual fights include bonuses, timing, other damage sources and immune phases.

**Team XP pace** stays on page one. At the default 80% more effort, most co-op actions credit 5/9 of base XP, with fractional credit carried forward. A mining rod that breaks a resource on the island keeps full base XP when we can match the kill to its XP award. It runs once for both of you. Two players doing equal amounts of manual work would earn about 11% more together than one working alone. Actual rates depend on how much you automate and how you divide tasks. Skills, land and unlocks stay shared. Hearts and stamina stay individual. Food still benefits the player who eats it.

## Scope of this experiment

- Only identified direct pickaxe and sword attacks against enemies are eligible. Boss targets are Slime King, Toxic Guardian, Skeleton King, Great Demon, Thunder Elemental, Ice Wizard and Dark Beet. Their HP, phase thresholds, drops and rewards are left to Forager.
- Scaling is limited to the main island world and the four supported dungeon rooms. Solo play, a downed or missing partner, the Void and transitions bypass it. Recent hits expire when changing rooms, combat settings or party state.
- Combat settings leave harvesting, projectiles, rods, companions, potion recipes, spawn rates, crafting and prices unchanged. Timed P2 potions are still experimental work in [the separate timer tests](BUFFS.md). The [spawn study](SPAWNING.md) has its own build and cannot request extra spawns.
- **Measure play** defaults to off. Enable it on page three to add [local statistics](MEASURE.md) to the mod log. If the optional combat hook cannot load, the menu reports that melee adjustments, rod XP detection and logging are unavailable. Unrecognized XP follows your selected team pace.

## Next live checks

1. With two physical pads on a disposable Classic island, compare Original solo and co-op against the same target with identical equipment. Confirm that tapping Start, disconnecting, rejoining and leaving never leave a damage modifier behind.
2. Repeat on Balanced and Challenging. Alternate hits, attack different enemies and have one player stop to build. Check a weaker weapon, a blocked hit and a ranged attack. Inspect the counters for both players.
3. Repeat the Slime King finish with ordinary gear and no test healing. Check a dungeon boss. Exercise a phase change, finishing blow, reward pickup, rescue and room transition. Extend to the other bosses only after the baseline agrees with the log.
4. Save, reload and verify that co-op preferences, individual items and shared progression survive. Check rollback on a disposable install. Compare the same tasks over matched active time before changing defaults.

Forager Couch is an unofficial fan project, purely vibe coded for fun. Based on [melogo5/forager-coop](https://github.com/melogo5/forager-coop). See [LICENSE](LICENSE) and [MinHook's licence](native/third_party/minhook/LICENSE.txt).
