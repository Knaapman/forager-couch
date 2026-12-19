# Timed potions for the second player

**Offline prototype.** P2 can already use Healing Potions. The eight timed potions below are still handled by P1. The new [timer code](native/src/couch_buffs.h) runs in a standalone test. It has no connection to the installed game and contains no live effect definitions.

## Optional observation in 1.3.0-dev

With both players joined and **Measure play** on, the [P1 probe](native/src/couch_probe.h) observes timed potion use through the native item routine. It samples before and after the original call and follows one newly active row at a time. It never uses an extra item or writes an effect. Use the [report reader](MEASURE.md) to review observations.

An unchanged effect, a refresh or multiple changed rows may produce an ambiguous result. A new successful drink replaces the current observation. Every 30 eligible player steps the probe checks the candidate. The first inactive sample gives an upper bound on expiry. A new room, changed actor, missing data or timeout can interrupt tracking. Live verification is still needed for each effect.

## What is known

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

- A pair of samples must identify exactly one new active row. Missing or ambiguous data rejects the observation.
- Payment requires the same item, world session, stack, share and inventory mode shown when selected. The debit callback runs at most once per attempt. An active effect blocks another purchase while the refresh rules remain unknown.
- Each timer belongs to the logical player. Advancing one timer set leaves the other player's timers untouched. Independent effects expire separately. Pausing spends no gameplay steps. Changing the session clears all timers.

## Evidence needed from a live test

1. Use a disposable Classic island. For each potion, record P1's baseline, the first active step and the first inactive step. Record stock before and after the drink, any XP and the observable gameplay effect. Repeat with Spellbind. Record an ordinary Healing Potion separately as a control.
2. Compare the observed rows with `NewlyActive`. Test a second drink while active, two distinct effects, a nearby shrine, a room transition, a pause and a save/reload. Check whether a duration refreshes, stacks or refuses the second dose. Until this is known the fixture blocks duplicate charges.
3. Give each verified effect a P2 adapter. [P2 weapon hits](native/src/couch_actor.cpp) use explicit tool and skill calculations. [Puppet lookups](native/src/puppet.cpp) can route some native buff queries to P2, but the puppet skips parts of the normal player step. A timer alone cannot implement lightning, aura, loot, XP or weapon effects. Compare P1 and P2 with one player drinking at a time and verify that the other player remains unaffected.
4. Route a fresh P2 button press from either item menu through one transaction. Recheck the actor and owned stock at payment. The [existing consume helper](native/src/couch_bag.cpp) verifies a one-item decrease. Do not follow that debit with a second native use. On a failed or uncertain payment, refresh stock before accepting another press. Apply the observed XP once through the shared XP path. Leave P1's ordinary inventory and toolbar behavior intact.
5. Bind timers to a fresh session generation for each loaded world, even when reloading the same slot. Preserve the generation across controller swaps and room changes. Advance timers on gameplay steps while personal panels are open. Check pauses, disconnects, downed states and recovery against live P1 timing before enabling an effect. Save restoration of timed effects remains unimplemented.
