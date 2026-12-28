# Offline quick crafting tests

The furnace tests also exercise RT + X previews, stock changes, confirmation after release, immediate and deferred orders, both controller seats and the 100-run ceiling. Rendering checks use simulated panel geometry. Verify real text and controller input separately in Forager.

Install the Visual Studio C++ x86 tools and Windows SDK. Run the following in PowerShell from the package root.

```powershell
.\tools\gametest\couch_craft_test\run.cmd
```

The test binary compiles the production station code against simulated game objects, scripts, inventory and controller reports. It uses synthetic prices and representative item numbers. It runs offline without Forager, Steam, physical controllers or saves. The two builds together print 173 PASS lines and exit with status 0. For every seat we check early and advanced synthetic recipe lists on all 13 crafting station types, including order, locked entries and independent selection memory.

The Forge handoff fixture gives the party four Gold Ingots and four Iron Ingots. Each controller starts two Coins and queues one Key in separate cases, with the panel open or closed. The fixture advances the simulated timer and checks each debit and the second job. A live test must verify actual outputs.

The checks cover the private panels, delayed native menu handoff, observed batches and singles, 65 candidate recipe shapes, six ingredients, price and batch changes, concurrent jobs, status, reminders, follow-up orders, interruption recovery and refunds. The suite simulates changes to station identity, materials and recipe data on the final debit. Recovery is capped at the requested amount and the observed outstanding loss. Extra consumption stays spent and the player gets a warning. A host replacement or deactivation during debit or refund stops all further inventory access. Guest or panel loss cancels the order. The tests also check these cases on the second controller. The tests also exercise both players trying to queue at one station, different stations competing for the last materials, bulk inputs, repeat previews and cancellation before payment. Synthetic results cannot establish actual item eligibility, native event timing, timer units, menus, rewards or TV readability.

## What the mod recognizes

The recipe book tests exercise both owners, locked and malformed rows, stock and unlock changes, held directions on entry, six ingredients, navigation during a job, and cancellation on lost range or connection. The fixture checks that A, X and Y in the book cannot spend, queue, open the native menu or activate a reminder. It checks every tracked shortage by page, independent quantities above stock, unpinning and reset. Additional checks cover locked ingredient links, personal and combined shopping lists, concurrent stock changes and alerts for tracked jobs.

Crafting previews read the same station recipe list Forager uses to add gear upgrades. The list stays in native order. Coins and ordinary station items do not require a practice batch. Locked slots in the native list appear as question marks in All and in the book. Ingredients and the item icon appear after the recipe unlocks. Ready and Missing compare ingredients for recipes already unlocked. Any gear from outside the repeatable list is limited to one run. Fresh station membership, a valid cost, the game's unlock flag, available ingredients and an idle queue are all checked before a purchase. The mod checks station membership again after payment and refunds verified debits if a callback removes the offer.

The four original furnace recipes and 65 checked supplies remain available as a fallback when a new panel cannot read the native list. They require a matching English label, item ID and ingredients. Once a panel reads the native list, a brief read failure preserves its selection. To order, wait for the station query to recover. A demonstrated fallback recipe still needs a verified payment and matching queue history.

The new candidates include nine potions and bombs at a cauldron, six scrolls at an inscription table, seeds and an animal lure at a mill, landfill at a flower press and three sigils at a sigil maker. Only the matching bulk ingredient of a slime, skull or beet sigil can exceed the usual 100-unit limit per run, up to 500. Both players can craft matching supplies. Using the resulting item can still require P1.

The candidate numbers come from the [Steam Community item reference](https://steamcommunity.com/app/751780/discussions/0/1629663273599229487/). Sources for candidate station and ingredient matches include the [Neoseeker structure overview](https://www.neoseeker.com/forager/faq/Structures), [resource guide](https://www.trueachievements.com/game/Forager/walkthrough/4), [cooking bundle](https://www.trueachievements.com/a303101/curator-achievement), [windmill ingredients](https://www.trueachievements.com/game/forager/walkthrough/6) and [earlier crafting reference](https://www.namu.moe/w/Forager/%EC%B6%9C%EC%8B%9C%20%EC%A0%84%20%EC%A0%95%EB%B3%B4). These community references span versions. We tested a first job and a repeat for Berry Seeds in Steam. Other candidates need individual verification on the installed build.

Additional cross-checks for the cauldron and inscription table include [Neoseeker’s items guide](https://www.neoseeker.com/forager/faq/Items) and [the Curator guide’s alchemy and scroll sections](https://www.trueachievements.com/a303101/curator-achievement). The [Forager resource guide](https://www.trueachievements.com/game/Forager/walkthrough/4) lists the sigils, landfill and farming ingredients. Published prices differ across versions. Only the installed game supplies prices.

## What to verify later in the Steam game

Use a disposable co-op world. Try **LT + A** on a newly built forge and a sewing station in English. Compare the candidate jobs with the full menu, including arrow and thread. Check the displayed ingredients and actual debit against a native craft. Test the first job and another after the station has run a native batch. Check an existing furnace and a station with a skill or power speed bonus too.

Use **Up / Down** for rows and **LB / RB** for pages. **Left / Right** adjust quantity. **X** switches between one and the available maximum of ten. **A** confirms and **B** closes. P1 or P2 can **hold Y alone for five seconds** to open the full menu. This may pause the whole party. If a stock refresh reduces your batch, **A** reviews the smaller amount before another **A** can spend. Try both players at different stations and at one station. Verify each accepted job costs exactly the amount shown and produces the expected output once. Open a shared menu while the partner is browsing and check that returning keeps the recipe selected where possible with the quantity reset to one.

Use **LT + A** while a job is running. Check the item, remaining runs and percentage against the native timer. Invalid timer data hides the percentage. **X** toggles one job reminder per player. Close with **B**, walk away and check progress alongside a recipe and building pin. Look for a single alert when the queue becomes idle. Sleeping stations may delay the alert. Cancellation can also empty a queue. The alert grants no rewards. As P1 or P2, hold **Y alone for five seconds** for the original station action, which can interrupt a job. Verify that pressing A and Y together does nothing in this panel.

### Check ingredient links and the combined list

Open the book with **Start**. Press **X** to choose a linked ingredient, then **RT** to follow its recipe. Compare the station and costs with the full menu. **B** returns a page. Check that selecting a locked slot keeps the name, icon and ingredients hidden, then unlock the recipe and check that those details appear. A locked, missing or ambiguous ingredient link should leave you in the book without a purchase.

Pin the same recipe on both controllers using **R3**. Click **L3** on one pad and press **X** there to switch to Team list. Compare both planned quantities against a single stock count. Try two orders requiring four wood each with five wood available. The combined shortage should be three. The second player’s list should keep its own display choice. Confirm that collecting and spending update the shortage, then use **Start** to return to the station and check that the order quantity stayed unchanged.

### Prepare a follow-up batch

For the same recipe, press **RT** on the running job screen. If the job matches an unlocked quick recipe, the panel jumps to that row and previews one run. Adjust the amount if desired. **A** queues the next batch. If the recipe is unavailable, the panel stays on the running job. A running job alone cannot teach the mod a recipe.

On the running job screen, press **A** to see available quick recipes. Pick a recipe and quantity, then press **A** again to queue it. Press **B** to close the panel and keep playing. The order pays from shared materials and starts automatically when the station becomes free. Reopen the station and press **X** on the queued card to cancel only the follow-up. No materials are reserved. Each station accepts one follow-up at a time.

Try cancelling before the first job finishes. Repeat with both players at the same furnace. Check that the first order wins, and only that order pays. Try spending the materials at another station before the first one finishes. The order must cancel if the requested amount is no longer available. A shared menu, disconnect, change of room or loss of the station cancels it. Closing with **B** and walking away on the same loaded island keeps the order pending. Orders are not saved.

The mod must see the previous job reach one remaining run before it goes idle. A jump straight to idle from several runs cancels the follow-up. If the last run is cancelled outside the panel, the resulting idle state can still start a follow-up. Cancel your follow-up with **X** before interrupting the current job.

### Learn more recipes

For another repeatable job, hold **Y** at an idle station and craft two items in a single batch using only the backpack. The mod can learn batches of 2 to 1,000 if the exact inventory change, queue, recipe, unlock and duration agree. Reopen **LT + A** when the job finishes. One-off purchases, ambiguous activity, vault-funded examples and discounted charges that differ from the raw table do not qualify. Leaving co-op or changing rooms clears reminders and learned recipes.

You can also hold **Y** on two separate visits to the same idle station to craft one item each time. Collect the first output into your backpack and leave it there before starting the second job. A matching increase in the output stack and two matching charges can unlock a private recipe limited to one run at a time. A later demonstration of a multi-run batch can raise that limit. Check that cancelling the first job or failing to collect its output leaves an unknown recipe unavailable.
