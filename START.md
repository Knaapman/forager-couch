# Forager Couch 1.3.6-dev • Quick start

**Development build.** Steam playtests used two virtual Xbox controllers. Earlier builds received physical controller feedback. This update still needs a two-pad retest. For the public 1.2.0 release, use [that version’s controls](https://github.com/Knaapman/forager-couch/blob/v1.2.0/START.md). For this build, see [combat presets and mining XP](BALANCE.md) and [test results](TESTS.md). Tap **View** on P2, then use **LB / RB** to reach settings page 3. Use the D-pad to adjust combat settings. Save with **A** or **B**.

**Install or upgrade from 1.2.0 or the packaged 1.3.1-dev, 1.3.2-dev, 1.3.3-dev, 1.3.4-dev or 1.3.5-dev.** Close Forager and back up `%LOCALAPPDATA%\Forager` and `%LOCALAPPDATA%\ForagerCouch\Profiles` if they exist. Extract the ZIP to a new writable folder and run **Install.cmd** once. Keep the folder for **Uninstall.cmd** or, after an eligible upgrade, **Rollback.cmd** to restore your previous mod. These scripts leave your saves in place.

**Already playing on 1.2.0, 1.1.0, 1.0.0, 0.8.0 or 0.7.0?** Load the same world on the same Steam account and PC. A matching P2 profile carries over automatically. If your version is older than 1.2.0, use its uninstaller before installing 1.3.6-dev. See [partner recovery](tools/gametest/couch_save_test/README.md) if you want to bring an older unstamped P2 into the same world.

## Play with two controllers

1. Turn on two XInput controllers and open **Forager** in Steam. On **Input Method**, press **Right** on the first D-pad to highlight **Controller**, then **A**. On the title screen, leave the other pad idle and tap **Start** alone on the controller you want for P1.
2. Look for green **Couch Co-op Ready** at the top right of the main menu. **0 mods** is normal because that counter tracks Workshop mods separately. Select **Play → + → Classic** for a fresh world, or load your existing Classic co-op world.
3. When you can walk, press **Start** on controller 2. Look for the coloured P2 character and the second set of hearts on the right. If P2 does not appear, close any menu and release both sticks before pressing Start again. If co-op was disabled, tap View on the second controller, switch co-op back on, close with B and press Start.
4. Press **D-pad Up** on either pad. You can also tap **B**. On P2, stand still and release B in under 0.3 seconds, since holding B while moving makes you sprint. While the backpack is open, the other player can walk and harvest or open their own backpack. Press **B** to close yours. Auto view leaves space for each panel. When you are close together with both packs open, look between the two panels for both characters.

**On one TV/monitor**, use Forager’s Fullscreen option on the flag tab. In a world, aim at a tree and hold **X** to harvest. P2 can also hold **RT**.

**Want a quick check before exploring?** Stand by a furnace. P1 opens it with **A** while P2 keeps gathering. Swap roles, then have both players open their own panels. Look for an **A** symbol near available interactions. The game keeps ordinary prompts small and clears them during dialogue, rewards and transitions.

## Interactions to try together

- **Spirit Forge** — Press **A** to browse Great Skull, Void Steel and Cosmic Steel when unlocked. Your partner can keep playing. The first valid order uses the materials and occupies that station.
- **Shrine or slot machine** — Stand still and hold **A** alone for one second. Check the warning and coin price. Release to cancel. Let go of A before choosing anything in the game’s shared screen. The initiating player controls it.
- **Giant Beet** — As P2, press **A**, read the prompt and press **A** again within 2.4 seconds. P1 uses the usual dialogue button.
- **Transfers** — Release the stick or page buttons before changing a stack. If you both change the same stack, check the new amounts and press again.
- **Travel** — Close both panels, approach the entrance and hold **A** for one second. Keep your partner’s A button released.

Extra HUD can be off while you use the basic ground cursor, interaction buttons and confirmation warnings. For unsupported objects such as the Blood Altar, use P1. [See the remaining interaction list](TESTS.md#interaction-coverage).

## Four shortcuts for both players

With your panel closed, tap one D-pad direction at a time. Your partner can keep playing.

| D-pad | While playing | Inside your backpack grid |
|---|---|---|
| Up | Open your backpack | Previous item |
| Down | Eat one quick meal if hurt or hungry | Next item |
| Left | Open Team Skills | Give one from the selected stack |
| Right | Open Build in the overworld | Take one from the selected stack |

**Need help?** On controller 2, tap **View**, release it and tap **Y** for Controls. Tap **Y** again for settings. In either backpack, click the right stick for help.

**Need the full menu?** First open your personal backpack, Build list, land map, crafting panel, vault or market. Release the opening controls, then hold **Y alone for 0.45 seconds**. This can pause both players. If P2 opened the pack with Y, release it and start a fresh hold.

## Health, stamina and XP

P1's hearts and green stamina bar are on the left. P2's are on the right, in the lower half when you choose Top and bottom. By default both players share permanent upgrades to maximum hearts and stamina. Your current hearts and energy are separate. P2’s maximum can change on the first join after upgrading. Walking, pickaxe swings, sword strikes and rod casts cost P2 energy. Sprinting costs more per step. At zero energy, P2 can take hunger damage even with a personal panel open. A quick meal can help before another fight.

**One meal feeds one player.** Eating a berry removes one from the stack and gives energy only to the eater. Food that restores hearts heals only the eater. With your panel closed, tap **D-pad Down alone** for one quick meal. Release it before eating again. If your usual quick foods run out, Down can eat one egg from your own share. Choose rare items and potions manually. The same shortcut is available as **X** in Tools. To choose a food, open your pack with **D-pad Up**, click the **left stick** for Tools, press **D-pad Left**, browse Supplies with **Up / Down**, then tap **LT**. The preview shows what that food restores.

**Using Forager’s Items menu?** Press **D-pad Up**, release it and **hold Y** in your pack. Check the P1 or P2 control indicator before using food. The player in control eats it. The original toolbar always acts for P1. For a meal while your partner keeps playing, use your own item card or Supplies.

**TEAM XP** is the shared level bar. Both players help unlock skills. By default P2 follows that level, including when joining a world in progress. The Team XP label makes room for Forager’s skill point notice whenever a point is waiting.

**Choose how quickly the team levels.** Tap **View** on P2. On the first settings page, highlight **Team XP pace** just below **Co-op**. Press Left or Right to change it, then **A** or **B** to save. The setting affects shared XP while P2 is playing. Solo play stays at the ordinary rate.

| Team XP pace | XP for the same work | If both players each match a solo player’s output |
|---|---|---|
| **80% more effort** (default) | 5/9 of normal | About 11% faster together |
| **50% more effort** | 2/3 of normal | About 33% faster together |
| **Normal** | Full XP | Twice as fast together |

A mining rod that breaks a resource keeps full base XP when the mod can identify the source. Other awards follow the selected pace. For example, two manual awards worth 90 XP each give the team 100 XP at the default pace, before any bonuses. The mod carries fractions between awards at the same pace, so you might see a small award on the next gain.

For an extra **cyan P2 bar**, tap **View** on P2. From the first setting press **RB**, then **D-pad Down** once to reach **P2 level**. Switch **Shared** to **Personal** with D-pad Right and press **B** to save. P2 earns 1 personal XP per damaging hit or 3 for the finishing blow. Each level takes 10 times the current level in XP, up to level 100. Personal levels affect P2's maximum hearts and stamina. Skill points and world unlocks still belong to both of you.

## Your own menu

| Action | Player 1 | Player 2 |
|---|---|---|
| Open your backpack | D-pad Up or B | D-pad Up, a brief B tap while still, or Y |
| Move around the 4 × 2 item grid | Left stick | Left stick |
| Select previous / next item | D-pad Up / Down | D-pad Up / Down |
| Change backpack page | LB or RB | LB or RB |
| Open the highlighted item’s details | Start | Start |
| Browse item cards | LB or RB | LB or RB |
| Eat or drink one from a card | Tap LT alone | Tap LT alone |
| Summon from a supported sigil card | Hold A alone | Hold A alone |
| Return from a card to the grid | B or Start | B or Start |
| See your controls or return to items | Click right stick | Click right stick |
| Give one / take one | D-pad Left / Right | D-pad Left / Right |
| Filter all, mine or partner | Tap LT | Tap LT |
| Split a stack evenly | Tap RT | Tap RT |
| Take a stack / give a stack | A / X | A / X |
| Personal crafting, vault or market | A or LT + A | A or LT + A |
| Inspect costs and locked recipes | Start at a crafting station | Start at a crafting station |
| Pin or unpin a recipe in the book | Click the right stick | Click the right stick |
| Select recipe / quantity | Up or Down / Left or Right | Up or Down / Left or Right |
| One or up to ten | X | X |
| Preview a large furnace order | Hold RT and tap X | Hold RT and tap X |
| Start the selected job | A | A |
| Close your panel | B | B |
| Open Forager’s shared menu from your panel | Hold Y alone | Hold Y alone |

Use the stick to browse without changing shares. In the grid, LT filters the list. On an item card, LT uses one serving. Hold D-pad Left or Right to repeat a transfer. For odd totals the larger share keeps the extra item. Filters are independent and reset on close.

Your personal panels keep the world running. Choose a safe spot. The other player can keep playing or open their own panel at the same time. If both confirm a job at the same furnace, the first accepted job gets it. Quick recipes cover coal, bricks, iron ingots and gold ingots when unlocked. Materials, tool unlocks and progression are shared. The P1 and P2 counts divide one real backpack. The game can draw from both shares when crafting.

## Plan a recipe before you have the materials

1. At a supported station, press **A** or **LT + A**. Tap **Start** in your personal panel. You can also do this while viewing a running job or choosing its next batch. A confirmed follow-up must finish or be cancelled first.
2. Use **LB / RB** or **Up / Down** to browse the station’s verified recipes, including locked ones. **Left / Right** changes the planned quantity even when you have nothing. Hold the direction to count faster.
3. Read **Have / Need** and **Short**. For example, two batches of coal cost four wood. If your partner collects two wood, the shortage drops to two. A dash means you have enough of that material. A question mark means the stock could not be read. **Locked** still applies when the materials are ready.
4. If the recipe shows an ingredient link, press **X** to choose a linked ingredient and **RT** to see how to make it. **B** goes back one step. The book shows unlock hints when it can match the skill to game data.
5. On the recipe you want to track, click the **right stick (R3)** to pin the current quantity. Click R3 on the same recipe and quantity to clear it. A new pin replaces your previous one. Recipe and building pins survive a reconnect in the same session. They clear when you leave the world.
6. Click the **left stick (L3)** to see **My list**. Press **X** there to switch between your list and **Team list**. The team list adds both pins before counting shared stock once. If each recipe needs four wood and the backpack and vaults hold five in total, the team is short three. Browse pages with **LB / RB** or **Up / Down**. **B** returns to the book.

Each player can track one recipe, one building and one running job. The HUD cycles through active goals as stock and jobs change. Open **D-pad Right** to see building costs and use **R3** there to track a building.

The book is for planning only. It never reserves materials, spends, queues a job or changes the quantity on your order. **Start** returns to the station. **B** backs out one page at a time. Choose the actual quantity there and press **A** to craft. Pins last for the current co-op session in the overworld. The book can only show recipes the mod recognizes or has verified this session. For anything else, go back and hold **Y** for Forager’s full menu.

## Check an item or heal

1. Open your own backpack with **D-pad Up**. Highlight a stack and tap **Start** alone. The card shows the total, each player’s share when enabled and a short description when available.
2. Browse with **LB / RB**. For food or a **Healing Potion**, check the hearts or energy shown, then tap **LT alone** to use one from your share. Only you recover. A Healing Potion gives no food XP. If your share is empty, return to the grid with **B** and use **D-pad Right** to take one.
3. **B** or **Start** returns to the grid. For the full Items menu, **hold Y**. This may pause both players.

**Rare food and minerals.** If the card directs you to Supplies, return to the grid, click the **left stick** and press **D-pad Left**. Highlight the item and tap **LT twice** before the prompt fades (about 1.7 seconds at 60 steps per second). If the stack or selection changes, check again. Edible minerals require Calciverous. Quick meals skip rare foods, minerals and Healing Potions.

## Summon a boss from your backpack

**The boss appears near P1**, even when P2 uses the sigil. Pick an open spot in the overworld, get both players on their feet and make sure you are both ready. Finish any current boss fight first.

1. On either controller, press **D-pad Up** and highlight a **Slime Sigil**, **Skull Sigil**, **Beet Sigil** or **Toxic Sigil**. With item shares on, the caller needs one in their share. In the grid, **D-pad Right** takes one from your partner.
2. Tap **Start** to inspect the sigil. Check for **Summons a boss near P1**. Release the other controls, then hold **A alone** until the percentage fills (1¼ seconds). Release early to cancel.
3. A successful summon spends one sigil. If both players hold A, the first successful summon cancels the other hold. Your card stays open if your partner summons first. Wait until the fight ends, then release A and start a fresh hold. If stock changes during the hold, release A and check your share before trying again. If you see **Check sigil stock**, look for the boss and check the count before using another.

**Fight as P2.** Cycle tools with **LB / RB**. Aim with the right stick and use **X** or **RT**. Swords can hit several enemies in one swing, including a large boss near its edge. Dodge hostile arrows, boomerangs, ice bolts and other shots with **LT + X**. Release X before attacking. Your personal menu keeps the battle running.

**After a Game Over**, load the same island and press Start on pad 2. P2 can still be down. If enemies are close, move P1 to a safer spot before P2 joins. Stay beside P2 until the bar fills. A boss can disappear while ordinary enemies remain nearby.

## Tools and requests

Click the **left stick** in your pack. Use Up or Down to select a tool and **A** to equip it. P1 uses the existing toolbar. P2 chooses a pickaxe, sword, bow, shovel or elemental rod. The best unlocked tier in that class is selected. With Extra HUD on, look for P2’s tool icon beside their stamina bar after closing the panel. The arrow count shows your share. P2 needs arrows unless the team has the Quiver.

**Dig as P2.** In the overworld use **LB / RB** to cycle to a shovel. Stand on a patch of dirt and press **X** or **RT**. Digging centres on the tile beneath P2. The outline shows the target, but some tiles cannot be dug. Choose Controller input for digging.

**Cast as P2.** In the overworld or a dungeon, cycle to an unlocked rod with **LB / RB**. Aim with the **right stick** and press **X** or **RT**. Thunder, Ice and Fire cast in a straight line. Their upgrades, Storm, Blizzard and Meteor, spread three rays. Casts use P2’s energy. Effects and puzzle reactions can differ from the original rods. Use P1 for other tools or if a target does not respond.

Press **Right** on the tools page to check item requests from NPCs you have spoken to on loaded islands. The list shows the combined backpack quantity. Browse with the left stick, Up / Down or LB / RB. Press **A** to mark the island for 30 seconds. Press A again to clear the marker. Marking spends nothing. **B** or **D-pad Left** returns to Tools.

To talk as P2, press B until all panels are closed. Stand still close to the NPC and aim with the right stick. Tap **A alone**, read the request and tap **A alone** again within 2.4 seconds to confirm. To decline, walk away or let the prompt expire. The game handles dialogue, any item payment and rewards. If the requirement changes, read the new prompt first. Let P1 handle unusual requests.

Press **Left** in Tools for **Supplies**. Use the left stick, Up / Down or LB / RB to browse and tap **LT** to eat or drink. With separate shares, X gives one and RT splits the stack. Either player can press **A** to eat ordinary food. Rare meals and edible minerals require two **LT** presses in Supplies, even if you start in the full-screen menu. **B** or **D-pad Right** returns to Tools. Gluttony adds energy and team XP to eligible meals. Potions with timed effects still require P1.

P2 benefits from shared boots, gloves, Evasion, shield, Wings and Fairy Aura. A bottled fairy in P2’s share can automatically save P2 on defeat. It is not a selectable meal.

Click the **right stick** in the pack to open controller help. Use LB and RB to switch between the four pages covering your controls, backpack, building and crafting.

## Craft and queue a batch

Press **A** when targeting a supported station in the overworld. If a nearby animal or other object takes priority, use **LT + A** to pick out a station. Aim with the right stick if several stations are nearby. Use **LB / RB** for pages. Choose a recipe with Up or Down and change the quantity with Left or Right. Tap **X** for one or the maximum, up to ten. Check the materials and tap **A** to start. If you see **Review**, check the updated quantity and tap A again.

**Large furnace orders.** For coal, brick, iron ingots and gold ingots, hold **RT** and tap **X** on the recipe list. This previews as many as you can afford, up to 100. Release both buttons, check the cost and press **A** to pay. Left reduces the order. X returns it to one. If your partner spends the same materials, the larger order waits for you to adjust it or replenish the stock. A queued order cancels if you cannot afford it when the furnace becomes free.

**Which recipes appear?** Besides the four basic furnace recipes, the panel checks 64 possible recipes across 11 station types, including seeds, potions and scrolls. A recipe needs matching game data, an English name and the right unlock. If a recipe is missing, **hold Y** in the recipe panel at an idle station to open the full menu. Some crafted items still require P1 to use them.

**While a job is running**, press **LT + A** to check progress. Tap **X** to track that job. Its progress appears alongside your other goals. Tap X again to stop tracking it. A **Station free** notice means the queue emptied, which can also happen after cancellation. To line up the next batch, use one of these shortcuts on the progress screen.

- **A** opens the recipe list. Choose a recipe and quantity.
- **RT** previews one more run of the current recipe. If you see **No quick repeat**, use **A** to browse available recipes.

**Confirm with A** after checking the recipe and quantity. Stay close and keep the panel open. Each station holds one follow-up between both players. The station charges for it when the current job ends. If materials run short, the order cancels. Press **B** to cancel it yourself. Leaving, disconnecting or opening a shared menu also clears it.

**Busy station?** Holding **Y** on the progress screen calls the game’s normal station action. It may pause both players or interrupt the current job. If your partner already has the next batch queued, this shortcut is unavailable. Use **B** to close the panel safely.

**Add a recipe.** Open an idle station with **LT + A**, release both and **hold Y** for its full menu. Make two ordinary stackable items in one batch, paying entirely from the backpack. Alternatively, make one item, collect it into the backpack and keep it there. Use **LT + A → hold Y** again at that same station and make one more of the same item. Two matching singles teach a one-at-a-time recipe. Try **LT + A** again when the station is free. Only eligible recipes with matching costs and timing are remembered. Leaving co-op or changing rooms clears them.

## Check a vault or market

Either player can press **A** beside a vault or market in the overworld. In a crowd, aim with the right stick and use **LT + A**. Your partner can keep walking, open another panel or inspect the same building.

- **Vault** shows each stack beside the amount in the team backpack. The backpack total includes both shares and excludes stored items. Select a stack and tap **X** to find that item in other active vaults. Use **LB / RB** to turn pages, **A** to refresh and **B** or **X** to go back.
- **Market** shows stock, the price per item and the team’s coins. Use **Left / Right** to plan a quantity and see its total price. **X** switches between one and the affordable maximum. The native market opens with its own selection.
- Use **Up / Down** or move the **left stick** to inspect a row. The panel refreshes every 15 game steps. Tap **A** to refresh immediately. Press **B** to close your panel.
- To **deposit, withdraw, buy or sell**, release all buttons, then **hold Y alone for 0.45 seconds**. This opens Forager’s shared menu and can pause both players. Check the highlighted item and current amount there before confirming. The preview spends nothing and reserves no stock.

## Build and buy land

**Build separately.** Press **D-pad Right** while walking. Use **LB / RB** to change category, then **Up / Down** to choose a structure. Press **A** to preview it. Move your cursor with the left stick or D-pad. Stop on the chosen tile, then tap **A** alone to place each piece. Press **B** to stop. Click the right stick on a building in the list to track what you still need. Select the same row and click again to clear it. Both of you can build at once. The game checks the tile and shared materials when you confirm. Enemies can still hit you.

**Buy without pausing your partner.** In the overworld, press **D-pad Right → X**. Move to a gold tile directly above, below, left or right of owned land. Click the right stick to mark it for both players for 30 seconds. Click again to clear it.

1. Release the stick and tap **A** to review. Check the island code, price and coins left. The earlier **Last price** can change.
2. To buy the island for both players, **hold A alone for one second** on that offer. Watch the bar and shared wallet. Holding A from the first press also completes the purchase, so release promptly if you only want a quote. **B** cancels the offer. Press B again to return to Build.
3. If the price changes, your partner buys land or the offer expires, review the new numbers. To use the full map, release the buttons and **hold Y** in your private map. Check which sign is highlighted and verify its price before buying there.

## Spend a shared skill point

**Either player** can tap **D-pad Left** during play to open **Team Skills**. Release Left, then browse with the stick or D-pad. Both players can look at the same tree with separate cursors. **B** returns straight to play. If you opened skills with **D-pad Up → click left stick (L3) → RT**, **B** returns to Tools.

**Learn for both.** In the overworld, choose an **Available** skill, release other controls and **hold A alone for one second**. Check for **Learned** and one fewer team point. If your partner changes the tree during your hold, release A and check the updated choices.

**Farm animals.** Stand within reach of a ready chicken, sheep or magic deer. Tap **A alone** to collect its product. Use the right stick to pick a target in a crowd. The animal needs time before either of you can collect again. **LT + A** still targets stations. Using animal feed or milking a cow is a separate item action.

**Want a pet?** Either player can learn **Pet** from Team skills when available. It costs one shared point. Look for one companion near P1 after purchase, even if P2 chose the skill. P2 can tap **A** when the pet is available to toggle sitting or following.

**Prefer Forager’s original skill tree?** Either player can open it from the backpack with **D-pad Up → hold Y → LB → Gear → Skills**. Use this shared screen if the private panel cannot complete a purchase. Press **A** on **Skills**. The small P1 or P2 in the corner shows who has control. Choose a skill, press A to inspect it, then hold A until the tree expands and the point count changes. This can take several seconds. B returns to the tree or the island. Release both sticks while returning. If P2 does not reappear, press Start on pad 2 once you can walk.

## When a full menu opens

**Shared screens.** The full menus can pause the world. The owner indicator shows who has control. The other player can press **Up** for a compact backpack when the prompt is visible. Up or Down changes stack. D-pad Left gives one, Right takes one, X gives the whole stack and RT splits. B closes only this small panel. Keep Extra HUD on for this feature. Transfers and splitting require **Inventory → P2 share** in the View settings.

After the full menu closes, leave the other pad neutral for a moment to return to its private panel. Movement or a button can cancel the return. The returning panel refreshes costs and stock. Crafting quantities reset and follow-up orders clear. A vault or market can reopen on the same item if the building is still in reach. Placement previews are cancelled. A shared map can pan away from you both. Look for your colour and island beside the status chips.

## Save and return

**To save**, P1 presses **D-pad Up**, releases it and **holds Y**. Press **RB** three times from Items to reach the flag. Choose **Save and exit to menu** and confirm with A. To quit from Play on the title screen, press **Up**, wait for the highlight to move, press **Left** and check **Exit** is selected before pressing **A**. If the menu shortcut fails, have P2 leave with View + Start, release all buttons, then use P1’s ordinary B menu. Rejoin with Start after loading.

**Keep using the same Steam profile and PC for your island.** The mod stores P2 locally by account, world slot, save folder and a check of the saved world contents. Steam Cloud can sync Forager worlds, but the partner record stays on this PC. On a new world, **P2 profile waiting for world save** can appear until Forager saves for the first time. Wait for **P2 profile saved**. If the warning persists, save normally and see the [recovery guide](tools/gametest/couch_save_test/README.md). **New P2 profile - old copy kept** means the previous record did not match. This can happen after a cloud rollback, a replaced world or an older save without a world stamp.

## Player 2 in the world

| Control | Action |
|---|---|
| Left stick / right stick | Move / aim. Gold shows a potential target. Red warns of a blocked bow shot or a teammate in the line of fire with friendly fire on. |
| Tap B while still / hold B while moving | Open your personal backpack / sprint |
| X or RT | Harvest, attack, dig or cast |
| LB or RB | Cycle unlocked tools, including rods. |
| A | Use a station or puzzle. For a supported vault, market or idle crafting station, release A and hold Y in your private panel for the full menu. |
| A, then A again | Read the NPC, boss key or treasure prompt before agreeing. The game can use a key or quest items. |
| Hold A | Confirm a supported door for both players. During a rescue, help your partner instead. |
| LT + X | Release B, hold LT and tap X. Dodge in the direction you move, or where you aim when stationary. Release X before attacking. Each roll costs four energy. Wait 45 steps between rolls (about ¾ second). |
| D-pad Down | Eat a quick meal from your share when hurt or hungry. |
| D-pad Left | Open Team Skills. B returns to play. |
| Click right stick | Cycle Auto, Shared, Side by side and Top and bottom |
| LT + B | Regroup near P1 |
| Tap left stick | With the pack closed, borrow or return P1’s controls. |
| Tap View / Back | Co-op settings. Tap Y for Controls. Use LB or RB to change page, arrows to adjust and A or B to save. |
| Hold View / Back and press Start | Leave co-op outside a rescue. Release both buttons and tap Start to join again. |

## Boss keys and dungeon rewards

1. **If a key is frozen**, P2 can equip the **Fire** or **Meteor** Rod with **LB / RB**. In Crystal Cave, aim at the key with a clear line and use **X** or **RT**. A fully frozen key can take two direct hits. The same trick works on a frozen small chest. Wait until the thaw prompt changes.
2. **To take a boss key**, close both players’ panels. P1 releases A. P2 stands still close to the key, aims with the right stick and taps **A alone**. Look for **Key follows P1**, then tap **A again** within 2.4 seconds.
3. **Walk P1 to the boss gate.** The key follows P1 even when P2 picked it up. Forager checks the key and opens eligible gates. The boss key stays separate from your inventory keys.
4. **Read the chest prompt.** P2 can tap **A** to inspect a supported chest. **Claim reward** identifies a blue dungeon reward. **Use 1 key** spends an ordinary key if you confirm. Tap **A again** to agree or walk away to decline.
5. Either controller can advance the rewards. Release both sticks, triggers and buttons, then tap A once for each item.

## Doors and Galaxy towers

**Either player can lead the trip.** For P2, try the Druid Tree, Museum, Wizard Tower, Ancient Tomb, Skull Maze, Crystal Cave, Fire Temple or an available Galaxy tower.

1. Close both players’ panels. Only the player leading the trip should press **A**. Stand **below an entrance or Galaxy return portal** or **above a regular return door**. Keep a clear path to the threshold. P2 can aim with the right stick.
2. Stop moving and **hold A alone for one second**. Check the destination prompt and progress bar. Your partner should keep A released. Let go before the bar fills to cancel.
3. Release controls during the transition. A Galaxy portal can stay inactive until you open the reward chest. Leave the Void portal and unsupported transitions to P1.

In dungeons (rooms 14–17), Galaxies (18–21), the Wizard Tower, Druid Tree and Museum (22–24), stay in the same room and share the game camera. Release sticks and buttons as the room changes. P2 regroups near P1. Either player can reopen a private backpack with **Up**. Return to the overworld for building, land, quick crafting and private skill purchases.

P2 can aim at supported objects such as the tower bookcase, the Druid Tree wardrobe or a museum bundle. Tap **A alone**, read the prompt and tap A again to confirm. The wardrobe changes P1’s appearance. The game handles donations and can open a shared screen.

## Rescue your partner

**If either player falls in Classic**, the other has **12 seconds by default** to help. You can choose 9, 12 or 18 seconds on the combat page of P2’s **View** menu before a fall.

1. Move close with a clear path between you. **Release A**, then **hold A for 1.5 seconds** until the ring fills. The surviving player performs the rescue on their own pad. A button already held when your partner fell cannot start the rescue.
2. If separated, P2 can **hold LT + B for 1.5 seconds** to regroup. Release the buttons and start the rescue separately. The countdown keeps running. The helper can tap **D-pad Down** for a quick meal before holding A.
3. After a successful rescue, the fallen player returns with half their maximum hearts rounded up, at least 30 energy up to their limit and brief protection.

Moving away, dodging or disconnecting interrupts the hold. Reconnect promptly and release A before trying again. The timer continues during active play, even with a controller disconnected. A shared screen can pause the countdown. View + Start is disabled during rescue. If time runs out or you both fall, Forager handles the defeat. Reload the Classic world and press Start on the second controller. A downed P2 returns beside P1 with one heart.

## Trade roles without passing the controllers

- **Swap controls.** Close all menus and return any borrowed controls. With both characters standing, release all buttons, triggers and sticks. Both players click and hold their left stick buttons (L3) for **1.2 seconds** without tilting. Wait for **Controls swapped**. Release and repeat to switch back. Health, item shares and tool selections stay with the characters.
- **Borrow P1 briefly.** P2 taps and releases L3 alone to take over P1’s controls. Tap again to hand them back. This lets you handle a shared screen or a P1-only action. In a backpack, L3 opens Tools instead.
- **Keep a preferred layout.** A temporary swap ends on disconnect, leaving co-op, returning to the title or changing your preference. For a saved swap use P2’s **View → second page → Controllers**. This applies only while joined.

## If one controller is missing

- In a world, tap **View** on P2 and press **X**. Move one stick at a time. Each pad should affect only its own panel. A requests a short vibration. P2 presses B twice to return. The world stays live.
- Before launching the game you can also open **tools\GamepadCheck\ControllerCheck.exe**. This optional checker runs without Steam. Hold View + Start for 1.5 seconds to close it. It reports Windows XInput slots, which Steam Input may map differently.
- If P2 disconnects, reconnect, release the sticks and tap **Start** to rejoin. At the title screen, tap **Start** alone on your preferred P1 pad while the other pad is idle. If Windows shows an extra idle controller, try pressing Start again on the desired P2 pad after half a second. After switching windows, release both sticks, buttons and triggers once.
- For solo play, leave P2 unjoined. To remove the mod, close Forager and run **Uninstall.cmd** in the folder used to install it. See the [build guide](COUCH.md) for installation details.

See [test results](TESTS.md) for the Steam tests with virtual Xbox controllers, the offline simulations and the remaining checks. Physical controllers and the full campaign still need playtesting.
