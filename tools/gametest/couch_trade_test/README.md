# Private Vault and Market transactions

Run `run.cmd` from this folder on Windows with the MSVC x86 Build Tools and Windows SDK installed. A successful run prints 26 PASS lines and exits with code zero. The program compiles the production trade panel with four seats and uses in-memory game objects, grids, arrays and script doubles. It never opens Forager or a save.

## Controls

| Input | Action |
| --- | --- |
| LB or RB | Switch between the station and the team pack. |
| Up or down | Select an item. Use LT and RT to page through a long pack list. |
| Left or right | Change quantity. When taking from a Vault, left at one selects the full stack. |
| X | Find an item in active Vaults when browsing a Vault. In other lists, toggle between one and the maximum. |
| Right stick | Flick sideways to filter. |
| Hold A for one second | Take, store, buy or sell the selected quantity. |
| B | Return from Vault search or close this panel. |
| Hold Y for five seconds | P1 or P2 can open the original menu, which can pause the party. From search, this always opens the nearby Vault. |

## What the simulation checks

The fixture tries all four seats, four buyers competing for the last unit, changing stock and prices, reserved Vault slots, a full pack and interrupted transfers. It injects a failed write into each changed grid, stock, tool and wallet cell and checks restoration before rewards. It also checks menu bounds, navigation, remote lookups, stale targets and one-use bookmarks. Most cases count 60 simulated input steps for a hold. Separate cases enable the game's draw checks, omit an owner or partner draw, or cover the panel with a native card. A Y edge represents a completed hold from the input layer.

## Native behavior

Static inspection of the Steam 6160665 game logic identified the following fields.

| Field | Evidence |
| --- | --- |
| Capacity 0x639 and table 0x7C4 | Vault and Market Create initialize three columns per row. Vault allocates nine rows even with only six unlocked. |
| Item and amount | ItemCount reads vault columns zero and one. Market Step checks the quantity in column one and clears the item in column zero to -4 when depleted. |
| Unit price | Market Other_13 generates column two. MarketInventory Step compares it with the player wallet at 0x10C before the single-item purchase. |
| Vault assignment | Column two contains the reserved item ID or -4. The panel leaves it intact when emptying the slot. |
| Backpack | The inventory grid at 0x5A4 stores item ID and count. The current capacity at 0x5A6 limits the usable columns. |

The panel checks each dimension before indexing and refreshes the snapshot every 15 game steps, on navigation and at confirmation. It checks the original station, distance, line of sight, item, amount and price again. It writes and reads back the affected cells synchronously on the game thread. A failed numeric write triggers restoration and a second read-back. The native menu stays available for unusual or unsupported inventory layouts.

Purchases use the game's `HasEmptySlot`, `GainItem` and `OnItemBuy` path. Sales call `SellItem` once. Forager awards the coins as a drop at the host and applies bonuses and XP. The panel accounts for buffs, gem and crafting skills, rounds the batch up to whole coin drops, then multiplies by the live host's `coinGain` at 0x10B. Selling individually can produce a different total. If the multiplier is unavailable the panel shows the drop count alone. Buffs may change before pickup and third-party callbacks can change the outcome. Native script side effects cannot be undone, so a callback is never retried automatically.

## Live checks still needed

In a disposable world, compare a six-slot Vault and an upgraded nine-slot Vault with the original storage menu. Confirm that assignments, remaining stacks, the toolbar and the team wallet survive save and reload. Check auto-storage, coin pickup, XP, buff expiry and Market restock. Verify that another player can move during a transfer and that an interrupted partner resumes browsing without a pending charge. Check the warnings, hold timing and text on physical controllers and split panes. The offline suite cannot verify real runner behavior or controller timing.
