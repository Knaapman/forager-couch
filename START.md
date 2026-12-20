# Forager Couch · 2.0.0-alpha.5-dev

**Windows · Steam Forager 4.1.9 · Build 6160665 · Two to four XInput controllers**

**Alpha 5 is experimental.** Start on a fresh Classic island. The camera and controls have been checked in simulation. A four-controller playthrough is still pending.

## Start a party

1. Close Forager. Back up `%LOCALAPPDATA%\Forager` and `%LOCALAPPDATA%\ForagerCouch\Profiles` if present. Keep the two copies together.
2. Extract the built ZIP into a new writable folder and run **Install.cmd**. Keep this folder for removal. A GitHub source download needs a [build](COUCH.md#rebuild) first.
3. Start Forager in Steam. If prompted, select **Controller** with Right and A. Press Start on the lead controller at the title screen. Look for **Couch Co-op Ready**. The Workshop counter can say **0 mods**.
4. Choose **Play → + → Classic**. Once P1 can move, press **Start** on the next pad. Let each additional pad rest briefly, then press **Start** to join. Close menus before adding a player. Leave the other pads idle for solo play.

The party keeps the same numbers when someone leaves. Hold **View** and tap **Start** to leave as a guest. Reconnect in the same slot and press **Start** after releasing the buttons. During a rescue, the fallen player's place stays reserved. While P3 or P4 is present the first two controller assignments stay fixed. When the last guest leaves, P1 returns to solo control and keeps pinned goals.

## Keep playing while somebody else browses

| Control | In the world |
| --- | --- |
| Left stick | Move |
| X | Use the selected tool or attack |
| A | Interact or hold beside a fallen teammate to revive |
| D-pad Up | Open your personal view of the shared backpack |
| D-pad Down | Eat one available quick meal if you need it |
| D-pad Left | Team skills |
| D-pad Right | Build in the overworld |
| LT + A | Quick crafting at a supported station |
| LT + B | Regroup with P1 as a guest |
| View on P2 | Co-op settings and controller checks |

**One inventory, separate characters.** Every player sees the same quantities. There is no transfer step. One berry leaves the stack once and affects the eater. Health, energy and tool choice belong to each player. Skills, unlocks, the map and coins belong to the party.

**In the backpack**, navigate with the stick or D-pad. Use LB/RB for pages, Start for details, L3 for tools, R3 for help and B to go back. Some rare foods require the Supplies panel. Timed potions that depend on the native character still require P1.

## Help a teammate

Highlight a **Healing Potion** or regular food in the shared backpack and press **X**. This works from the grid, item details and Supplies. Use **Up / Down** or flick the left stick to choose a teammate. Gold shows what they will gain. Press **A** to use one serving or **B** to go back. The picker works across split views while the others keep playing.

- A Healing Potion requires missing health. Food can restore energy even at full health. Only the chosen player benefits. Items use the game's own restoration values and respect the recipient's limits.
- If someone spends the stack, changes controllers or leaves, check the selection again. Confirmation never switches to a different player.
- Rare foods, edible minerals, automatic fairies and timed potions stay out of the picker. Use the usual rescue action for a fallen teammate.

**During a boss fight**, stand close to one injured teammate with a clear path between you. Hold **LT first**, then hold **D-pad Down** for **0.75 seconds** while keeping LT pressed. Check the player number in the prompt. Release early to cancel. A successful hold uses one Healing Potion. The shortcut cancels if two players are equally close or the target changes. Move closer and release both controls before trying again. Plain **Down** still feeds your own character.

## Craft and build

**At a station or in Build**, flick the right stick sideways between **All**, **Ready** and **Missing**. Center it between changes. All keeps the available catalogue in game order. Missing shows the material counts and any shortfall the game can verify. The game can also withhold a recipe due to a lock or unknown cost. If the selection disappears when a teammate spends materials, check the new row and press A again.

| Panel | Shortcuts |
| --- | --- |
| Station | Up/down to browse, left/right for quantity, A to craft, Start for the book |
| Recipe book | LB/RB to browse, R3 to pin, L3 to inspect a shopping list |
| Build | LB/RB for category, A to place, X for land, R3 to track |
| Market | Flick right stick for All, Can buy or Short. X estimates the affordable quantity |
| Vault | Flick right stick for All, In pack or Absent. X locates stored items in active vaults |

**Placing a building** uses the left stick or D-pad. Stop moving the cursor and press **A** to place, or **B** to cancel. In a separate view, the camera follows a distant cursor. An edge arrow points back to your character.

Personal panels leave the world running. Enemies and hunger stay active. For the native full menu, P1 or P2 can open their pack, release the buttons and hold **Y alone** for about half a second. Native screens can pause everyone. P1 handles shared dialogue initiated by P3 or P4. Market purchases and vault transfers use the native interface.

## Split and reunite

**Automatic view** keeps nearby players together. Head north to split off at the top. Brief detours near the edge usually keep the shared view. A split starts with a crop of your current view and eases into place over about **0.3 seconds**. If three players stay together and one heads off, the trio gets **60%** of the screen when space allows.

If someone follows the explorer, a temporary third view can open while they catch up. The team at home can keep browsing, building or gathering. Crossing paths or browsing your backpack keeps you on your side. Stay close for a moment to merge. With just two players, P2 can click **R3** in the overworld outside boss fights to cycle through dynamic, shared, vertical and horizontal views.

If Forager runs out of spare cameras, a distant guest can be offscreen. Walk back toward P1 or use **LT + B** to regroup. Losing a camera alone won't teleport you. Dungeons and interiors still keep everyone within the original camera's reach.

## Bosses and rescue

With P3 or P4 present, open a sigil's details and **hold A**. Gather around P1. The others **tap A** to approve. **B** cancels. A roster change or a lost confirmation cancels the request. The party must be together when the game spends the sigil. Dungeon key followers and automatic doors still use Forager's own logic.

During a recognized boss fight, personal menus close. You can dismiss existing dialogs and rewards. Use **Down** to eat. In automatic overworld view, the camera shifts toward a nearby boss. An orange **!** can point toward one offscreen.

**Rescue** starts with **12 seconds** per fallen player by default. A distant fallen guest can hold **LT + B for 1.5 seconds** to return to a standing P1. This uses rescue time. A teammate still needs to stand beside them, release **A**, then **hold A for 1.5 seconds**. Two helpers can revive different players at once. If everyone falls or a timer expires, Forager handles defeat. Combat presets can change the time limit.

## Balance and local measurements

- By default eligible manual XP is multiplied by **5/9** while joined. This means 80% extra work per level for the party, regardless of how many players join. Recognized mining rod XP stays at full value. Solo XP is unchanged.
- The Original combat preset keeps full damage. Other presets can reduce eligible direct melee damage. The team-hit option looks for a recent hit by another party member. No extra enemy spawns are introduced.
- **Measure play** starts enabled on this alpha. It writes local counters grouped by roster. Turn it off on page three of P2's View menu. [What's measured](MEASURE.md)

## Save or go back

After combat, P1 can open the pack with Up, release it and hold Y for the native menu. Use the bumpers to reach the flag, then choose **Save and exit to menu**. Wait for the title screen before quitting.

When an extra guest first saves progress, the mod writes a combined party profile. Earlier two-player builds cannot read later changes in that file. Keep the world and corresponding profile backups together. [Profile recovery](tools/gametest/couch_save_test/README.md)

Close Forager and run **Rollback.cmd** from the extracted folder to restore a recognized previous mod after a direct upgrade. **Uninstall.cmd** removes the installed mod. Both leave saves in place.

[Build instructions](COUCH.md) · [Verification and limits](TESTS.md)
