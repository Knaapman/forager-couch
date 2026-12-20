# Vault and market previews

Run `run.cmd` from this folder on Windows with the MSVC x86 Build Tools and Windows SDK installed. The standalone program includes the production panel code and uses synthetic game objects, input reports and bounded array doubles. A successful run prints twelve PASS lines and exits with code zero.

The suite covers two simultaneous panels, navigation, stock and price refresh, malformed tables, invalid counts, disconnects, stale targets, one-shot native menu dispatch, recovery of the partner's selection, and approximate bounds in both view layouts. It provides no item, currency or storage mutation functions to the panel. The simulated Y edge represents a completed hold. The input layer owns the hold interval. The tests also check market quantity and price changes, vault pages and refresh, and safe failure on incomplete or duplicate vault scans.

## Basis for the preview

Static inspection of the Steam 6160665 game logic identified the following fields.

| Field | Evidence |
| --- | --- |
| Capacity 0x639 and table 0x7C4 | Vault and Market Create initialize three columns per row. Vault allocates nine rows even with only six unlocked. |
| Item and amount | ItemCount reads vault columns zero and one. Market Step checks the quantity in column one and clears the item in column zero to -4 when depleted. |
| Unit price | Market Other_13 generates column two. MarketInventory Step compares it with the player wallet at 0x10C before the single-item purchase. |

The panel checks each dimension before indexing. A missing or malformed table clears old stock. Amounts or prices that cannot be represented safely are omitted. The backpack comparison uses the combined backpack, excluding stored items. The snapshot refreshes every 15 game steps and on navigation or A. B closes only this panel.

P1 or P2 can hold **Y alone for five seconds** to open Forager’s full menu, which can pause everyone. P3 and P4 can browse privately. Buying, selling, depositing and withdrawing remain in that menu. The native handlers update multiple fields and invoke item scripts, so this preview never tries to duplicate a transfer with partial writes.

## Live checks still needed

Compare a populated six-slot vault and an upgraded nine-slot vault with the original storage menu. Verify market prices and counts before and after a sale, purchase and restock. Check that the other player can move while browsing and that they can resume their own preview after the full menu closes. Verify controller holds and small-screen legibility in game. The offline suite cannot verify these behaviors.
