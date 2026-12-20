# Timed potions for the second player

**P2 timer prototype.** P2 can already use Healing Potions. The eight timed potions below are still handled by P1. The independent P2 [timer code](native/src/couch_buffs.h) runs in a standalone test and contains no live effect definitions.

## Optional observation in 1.3.0-dev

With both players joined and **Measure play** on, the [P1 probe](native/src/couch_probe.h) observes timed potion use through the native item routine. It samples before and after the original call and follows one newly active row at a time. It never uses an extra item or writes an effect. Use the [report reader](MEASURE.md) to review observations.

The native effect can start after a confirmation screen. If the table was entirely inactive both before and immediately after the drink, the probe checks it every six eligible P1 steps for up to 300 steps. It reports a delayed candidate only when the same single new row appears in two consecutive samples with a stable or decreasing positive value. A second drink during that wait, a timer increase, an unexpected table change or a missed deadline makes attribution ambiguous. Pending observations cannot cross player, room, party or measurement sessions.

Every 30 eligible player steps the probe checks the identified row for expiry. Steps count from the drink and can include a delay before activation. The first inactive sample gives an upper bound on expiry. A candidate is a correlation. Another effect, such as a shrine, could start during the wait. Repeat isolated tests before relying on any mapping.

## What is known

In a private diagnostic run on Steam 4.1.9, P1 consumed Ana's Delight twice. The native use call returned before a change was visible in the buff table. After the effect screen, row 1 contained 17,886 while the HUD showed 4:58. A later dose raised that row to 17,974. This suggests a countdown and refresh. Neither the duration nor the row is hard-coded into gameplay. The delayed observer itself has been checked with simulated samples.

The [cauldron recipe list](native/src/couch_craft.cpp) maps these item numbers to names. A recipe ID alone does not establish how the effect works.

| Item | Name | Item | Name |
| --- | --- | --- | --- |
| 89 | Thunderstrike | 93 | Mandragora |
| 90 | Ana's Delight | 94 | Bloodfury Cocktail |
| 91 | Liquid Luck | 95 | Dragon Philtre |
| 92 | Wisdom Draught | 96 | Greedy Mixture |

The [upstream character code](https://github.com/melogo5/forager-coop/blob/861a0cf7ad0652aff2e3be46cc04c3cec29ea069/native/src/character.cpp) reads the player's buff array in slot `0xD2`. It copies up to 64 rows with four columns per row. The first column indicates activity. This is a useful starting point for observation. It does not show which row a given potion uses or what drives expiration. The [upstream skill list](https://github.com/melogo5/forager-coop/blob/861a0cf7ad0652aff2e3be46cc04c3cec29ea069/docs/coop/SKILLS.md) describes Spellbind as extending buffs by 50% and awarding XP on use.

## What the offline fixture checks

Run `tools\gametest\couch_buffs_test\run.cmd` from the project root using the [Windows build prerequisites](COUCH.md#rebuild). The fixture uses invented rows and short lifetimes. It does not launch Forager.

- Immediate and delayed samples must identify exactly one new active row. The delayed tests include refreshes, multiple rows, expiry during confirmation, missing data, changed sessions and timeout.
- Payment requires the same item, world session, stack, share and inventory mode shown when selected. The debit callback runs at most once per attempt. An active effect blocks another purchase while the refresh rules remain unknown.
- Each timer belongs to the logical player. Advancing one timer set leaves the other player's timers untouched. Independent effects expire separately. Pausing spends no gameplay steps. Changing the session clears all timers.

## Evidence needed from a live test

1. Use a disposable Classic island. For each potion, record P1's baseline, the first active step and the first inactive step. Record stock before and after the drink, any XP and the observable gameplay effect. Repeat with Spellbind. Record an ordinary Healing Potion separately as a control.
2. Compare the observed rows with `NewlyActive`. Test a second drink while active, two distinct effects, a nearby shrine, a room transition, a pause and a save/reload. Check whether a duration refreshes, stacks or refuses the second dose. Until this is known the fixture blocks duplicate charges.
3. Give each verified effect a P2 adapter. [P2 weapon hits](native/src/couch_actor.cpp) use explicit tool and skill calculations. [Puppet lookups](native/src/puppet.cpp) can route some native buff queries to P2, but the puppet skips parts of the normal player step. A timer alone cannot implement lightning, aura, loot, XP or weapon effects. Compare P1 and P2 with one player drinking at a time and verify that the other player remains unaffected.
4. Route a fresh P2 button press from either item menu through one transaction. Recheck the actor and owned stock at payment. The [existing consume helper](native/src/couch_bag.cpp) verifies a one-item decrease. Do not follow that debit with a second native use. On a failed or uncertain payment, refresh stock before accepting another press. Apply the observed XP once through the shared XP path. Leave P1's ordinary inventory and toolbar behavior intact.
5. Bind timers to a fresh session generation for each loaded world, even when reloading the same slot. Preserve the generation across controller swaps and room changes. Advance timers on gameplay steps while personal panels are open. Check pauses, disconnects, downed states and recovery against live P1 timing before enabling an effect. Save restoration of timed effects remains unimplemented.
