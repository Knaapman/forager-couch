# Forager Couch 1.3.5-dev follow-up

[Previous audit](AUDIT-1.3.4.md) · [Test record and build ID](../TESTS.md) · [Controls](../START.md) · [How to build](../COUCH.md#rebuild)

## What changed when we tried it in Steam

The furnace was a good way to find problems the offline tests missed. A few steps away from the same station, pressing A could open the full-screen menu for P1 and stop P2. Closer in, the two personal panels worked.

The game offered A at a gap of 24 pixels between the player and furnace collision masks. The first attempted fix only allowed 16. Both players now get a 26-pixel allowance for private stations beyond the usual 38-pixel radius, subject to a 64-pixel search limit and a clear path. The mod checks again before spending. Holding Y still deliberately opens the shared menu.

| Browse independently | Try to start the same job |
| :---: | :---: |
| [![P1 checks brick while P2 checks steel](screenshots/dev-recipes.png)](screenshots/dev-recipes.png) | [![P1 sees Craft started while P2 sees Station busy](screenshots/dev-busy.png)](screenshots/dev-busy.png) |

These are real game frames from the final DLL with virtual Xbox controllers. One furnace can only run one job at a time. Two simultaneous coal orders started one job and used two wood. The second player saw *Station busy*.

P1’s native A icon could also appear in P2’s half. We traced separate drawing calls for animals, fairies and structures. The mod filters the host’s world prompts in P2’s camera and while P1 is browsing. P2 draws its own eligible prompt. On a shared camera, both players can see a common target. The filter is specific to the supported Steam build. Checking the drawing calls against the executable does not establish that every object has been playtested.

![P1 has a red preview while P2 aims over the water. Each instruction strip avoids its own target.](screenshots/dev-placement.png)

The first build put the instruction strip across a low bridge preview. The current build checks the tile and builder in each camera, reserves space for the partner’s warning in a horizontal split and hides the optional hint if there is no clear space.

## Repeated checks

The four test programs run 46 numbered cases, including controls and multiple variants for both players. They use simulated world data and controller reports. Some deliberately return invalid values or interrupt an event. A pass means the recorded assertions held for those inputs.

| Cases | What the tests now check |
| --- | --- |
| [P01–P13](../tools/audit134/observations.inc) | A new aim must be visible before the next press can act on it. Unavailable targets yield to usable neighbours. Range, cooldowns, thawing, indoor exits and obstacle checks agree between prompt and use. A hidden or stale warning, changed offer or swapped controller interrupts confirmation. Host interaction events can arrive before or after input polling. |
| [C01–C07](../tools/audit134/continuity.py) | Joining cannot spend an arrow under a protected card. Short reconnects preserve exhaustion and ice. Missing slot samples and the skill avatar no longer reset rescues. Profile checks retry before joining. An interrupted settings panel persists changes. |
| [R1–R11](../tools/audit134/probes.inc) | Meals, fairies and arrows require a verified payment. A vault debit must not reduce an unchanged backpack share. The item, owner, focus and bag mode must still match when confirming a rare food. Both players see transfer feedback. R5 covers forwarding to alternate native handlers. Their final effects remain unverified in Steam. |
| [L00–L14](../tools/audit134/land.py) | Both players must see the current purchase. Moving a stick or changing the quote cancels it. The wallet and seller must still match. A failed spawn refunds the purchase while preserving unrelated income. An unknown ownership result cannot authorize a second spawn or a speculative refund. |

The standard suites also cover skill purchases, large crafting previews, both players moving or pressing extra buttons during placement, missing stock records, private station reach, controller changes and upgrade rollback. The [test record](../TESTS.md) separates earlier Steam trials from the checks on the final DLL.

## Remaining limits

- If you see **Check map and coins**, inspect both before retrying. The mod cannot safely infer ownership if the game stops reporting it. If **P2 save off** persists, check the Steam account and reopen the island before playing on.
- Menus that use the original full-screen interface still interrupt both players. Native targets can change in a crowd. Release A and check the new prompt. Use LT + A for the private station shortcut.
- The [earlier object catalogue](AUDIT-1.3.4.md#remaining-p2-coverage) lists ten objects without a dedicated P2 route and 71 entries needing verification. This pass did not add those routes. The list includes the Void Portal, Blood Altar and minecart.
- Physical controllers, long automation-heavy sessions, paid land purchases, alternate native item handlers and the full boss and dungeon sequence still need live testing on this build.

## Run the regression checks

Use the [Windows build prerequisites](../COUCH.md#rebuild). From the root of a writable checkout or the new ZIP, run these commands with Forager closed.

```powershell
powershell.exe -NoProfile -File tools\gametest\offline.ps1
python -B tools\audit134\run.py
```

The folder name refers to the version that prompted the audit. Neither command starts the game.
