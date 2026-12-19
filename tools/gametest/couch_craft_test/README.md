# Offline quick crafting tests

Install the Visual Studio C++ x86 tools and Windows SDK. Run the following in PowerShell from the package root.

```powershell
.\tools\gametest\couch_craft_test\run.cmd
```

The test binary compiles the production station code against simulated game objects, scripts, inventory and controller reports. It uses synthetic prices and a few representative item numbers. It neither runs Forager nor reads a real controller, save or Steam session. A passing run prints 19 PASS lines and exits with status 0.

The checks cover the private panels, delayed native menu handoff, observed batches, 36 candidate recipe shapes, six ingredients, price and batch changes, concurrent jobs, read-only status, reminders, interruption recovery and safe refunds. Twelve cases change the station, materials or recipe during the final debit. Synthetic results cannot establish actual item eligibility, native event timing, timer units, menus, rewards or TV readability.

## What the mod recognizes

The four original furnace recipes still use fixed item and cost checks. Another 36 candidates cover ordinary supplies in eight types of station. For these the game must supply the matching English output label, item number and ingredient numbers, plus a valid duration, unlocked row, sufficient stock and free two-cell queue. The mod uses the current table amounts. A mismatched candidate stays out of the list. Native queue metadata must also be present before starting these jobs.

The candidate numbers come from the [Steam Community item reference](https://steamcommunity.com/app/751780/discussions/0/1629663273599229487/). Sources for candidate station and ingredient matches include the [Neoseeker structure overview](https://www.neoseeker.com/forager/faq/Structures), [resource guide](https://www.trueachievements.com/game/Forager/walkthrough/4), [cooking bundle](https://www.trueachievements.com/a303101/curator-achievement), [windmill ingredients](https://www.trueachievements.com/game/forager/walkthrough/6) and [earlier crafting reference](https://www.namu.moe/w/Forager/%EC%B6%9C%EC%8B%9C%20%EC%A0%84%20%EC%A0%95%EB%B3%B4). These community references span versions. Every candidate still needs verification on the installed Steam build.

## What to verify later in the Steam game

Use a disposable co-op world. Try **LT + A** on a newly built forge and a sewing station in English. Compare the candidate jobs with the full menu, including arrow and thread. Check the displayed ingredients and actual debit against a native craft. Test the first job and another after the station has run a native batch. Check an existing furnace and a station with a skill or power speed bonus too.

Use **Up / Down** for rows and **LB / RB** for pages. **Left / Right** adjust quantity. **X** switches between one and the available maximum of ten. **A** confirms, **B** closes, and **Y** opens the full menu, which can pause both players. If a stock refresh reduces your batch, **A** reviews the smaller amount before another **A** can spend. Try both players at different stations and at one station. Verify each accepted job costs exactly the amount shown and produces the expected output once. Open a shared menu while the partner is browsing and check that returning keeps the recipe selected where possible with the quantity reset to one.

Use **LT + A** while a job is running. Check the item, remaining runs and percentage against the native timer. Invalid timer data hides the percentage. **X** toggles a reminder for that player, replacing any previous station reminder. Close with **B**, walk away and check for a single alert when the queue becomes idle. Sleeping stations may delay the alert. Cancellation can also empty a queue. The alert does not grant anything. Press Y alone to try the normal action at a running station. This can interrupt a job. Verify that pressing A and Y together does nothing in this panel.

For another repeatable job, use **Y** at an idle station and craft two items in a single batch using only the backpack. The mod can learn batches of 2 to 1,000 if the exact inventory change, queue, recipe, unlock and duration agree. Reopen **LT + A** when the job finishes. One-off purchases, ambiguous activity, vault-funded examples and discounted charges that differ from the raw table do not qualify. Leaving co-op or changing rooms clears reminders and learned recipes.
