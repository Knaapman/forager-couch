# Forager couch co-op review

Use the first five checks when a feature changes. Start with a concrete expectation a player could verify on screen. Repeat the scene with players swapped. For a shared purchase or encounter, reverse the order of the inputs too.

| What to check | Scene to replay | What should happen |
|---|---|---|
| Prompt and input belong together | Put P2 beside a chicken and P1 beside a furnace. Press A on one pad. Walk the two players past one another and repeat. | The prompt, chosen object, button press and result all belong to the same player. Neither pad can activate a distant object through its partner. |
| Drawing a second view changes no gameplay | Walk behind a tree while swinging left, then right. Cross the camera split and merge points in both directions. Open an item reward during the transition. | Compare the frame before, during and after each change. Both markers follow the same depth rules. The reward stays readable. One hit produces one damage event even when both views show it. |
| Personal actions stay personal | P1 browses unavailable recipes as P2 moves, then P2 eats while P1 has low health. Swap roles. | Browsing leaves the other player in control. The recipe shows missing materials. One item is consumed and only the eater receives its effects. Shared progress stays in sync. |
| Shared effects have one outcome | Use two different sigils at once. Separately, try buying two different skills with one point. Also try two unrelated personal actions with ample stock. | One encounter or one skill purchase can succeed. Charge only the accepted action. The other player can still use their menu. Independent actions can both succeed. |
| An interrupted hold cannot complete later | Just before a shared confirmation finishes, cover the warning, disconnect the initiating pad or switch rooms. Reconnect with A held. Try again after releasing A. | No silent spend or transfer of control. A fresh confirmation works once the action is available and the warning is visible. Verify counts after saving and reloading a test world. |

The marker and prompt scenes come from physical controller feedback. Keep before, transition and after screenshots for those scenes. A log recording a draw call cannot tell us whether the marker covered the character or whether a prompt covered the reward.

## What suggested these checks

- [Hollow Knight Couch Co-op](https://github.com/Powback/HollowKnight-couch-coop#world-interactions) describes a well that could react to P1's button while another player was standing at it. Test the wrong pad as deliberately as the right one.
- [Rain World's Jolly Co-op fixes](https://github.com/SchuhBaum/JollyCoopFixesAndStuff/blob/Rain-World-v1.5/ReadMe.md) document a spear appearing in front of its carrier after a camera change. A still scene can miss a layering bug.
- [SMAPI's multiplayer guide](https://stardewvalleywiki.com/Modding:Modder_Guide/APIs/Multiplayer#Per-screen_data) describes callbacks that repeat for each local player. For this mod, distinguish what belongs to a pad, a character, the view and the shared world. Check the number of world changes separately from the number of draws.
- [NIST's combinatorial testing guide](https://csrc.nist.gov/pubs/sp/800/142/final) suggests varying interacting conditions together. [Hypothesis stateful testing](https://hypothesis.readthedocs.io/en/latest/stateful.html) suggests testing action sequences and checking what must remain true after each step. The experiment below uses the project's C++ harness. It needs no new test framework.

## Worked example — two different boss sigils

Base revision `f8f31470a0be11c65f3213a5ccc1c4dad464acdb`. The existing test used matching sigils. Spending the first one changed the stack the other player was watching. Different sigils leave that second stack untouched, so the timing of the game's boss check matters.

Both players hold A on different sigil cards for 75 updates. The simulation runs the mod's bag input and drawing code, supplies the partner warning acknowledgement and substitutes the native inventory and boss callbacks. It varies all 12 ordered pairs of four supported sigils, both processing orders, one or two of each item, separate or shared bags and two timings for when a new boss can be detected.

| When the second check sees the boss | Base cases with two charges | Candidate cases with two charges |
|---|---:|---:|
| Immediately after the first summon | 0 / 96 | 0 / 96 |
| Only on the following update | 96 / 96 | 0 / 96 |

These are deliberately chosen test conditions. They tell us nothing about how often either timing occurs in Steam. The simulation measures use attempts and item debits. It cannot establish that two bosses spawned in the game.

The candidate cancels the other player's pending summon when the first use succeeds, spends a sigil or leaves inventory unreadable. The other card stays open. Keeping A pressed cannot resubmit the cancelled request. Releasing A and starting a fresh hold can. The candidate built successfully and passed 548 offline groups in the initial experiment across 17 suites plus 46 numbered simulated regression cases.

### Run the current regression

On Windows with the x86 MSVC tools and Windows SDK, run [the meal and sigil tests](../tools/gametest/couch_meals_test/run.cmd). The expected result is 192 cases and zero duplicate summons. These tests use no Steam files. For the whole suite, follow the [build and test instructions](../COUCH.md#rebuild).

### Steam follow-up in 1.3.6-dev

The two diagnostic runs detected Slime King and Skeleton King immediately. Only simulation reproduced delayed detection. We kept the cancellation guard so simultaneous requests have an explicit outcome even if detection takes longer. The live test also caught a misleading idle prompt during a fight and two warning strips covering the Summoner achievement. Both were corrected and checked in the game.

The installed preview ran with virtual Xbox controllers. P1 summoned Dark Beet and P2 summoned Toxic Guardian in separate runs. Each used one item. The remaining stacks survived a party defeat, reload and rejoin in the Dark Beet run. See the [test record](https://github.com/Knaapman/forager-couch/blob/dev/balance-1.3/TESTS.md) for what was simulated and what ran in Steam.
