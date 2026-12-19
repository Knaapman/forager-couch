<div align="center">

# Forager Couch

**One world · Two controllers · Shared progression**

I made this for fun so my wife and I could play Forager together on the couch. I built on [melogo5’s open-source multiplayer mod](https://github.com/melogo5/forager-coop) and **100% vibe coded the couch co-op additions with AI**.

[**Download 1.2.0 for Windows**](https://github.com/Knaapman/forager-couch/releases/download/v1.2.0/Forager-Couch-1.2.0.zip)　·　[Photo guide](docs/PLAY.md)　·　[Controls](START.md)　·　[Release notes](https://github.com/Knaapman/forager-couch/releases/tag/v1.2.0)

[![P1 explores the new island while P2 stays by the furnace. Each has their own hearts and stamina.](docs/screenshots/split-screen.jpg)](docs/PLAY.md)

</div>

Play **Steam Forager 4.1.9** together on one Windows PC and one TV. When the first player can walk, press **Start on the second controller**. Your partner joins at the team's level by default, with the skills you already earned. The camera splits when you explore apart and brings you back together when you meet. Leave pad 2 unjoined for solo play.

| Open your own backpack | Plan two builds at once |
| :--- | :--- |
| [![Both backpacks after reloading, stone on the left and iron ore on the right](docs/screenshots/reload.jpg)](docs/screenshots/reload.jpg) | [![P1 choosing a bridge and P2 browsing the forge](docs/screenshots/building.jpg)](docs/screenshots/building.jpg) |
| **D-pad Up** opens your backpack. Split a stack with **RT** or close your pack with **B**. | **D-pad Right** opens your build list. Press **A** to aim and **A** again to place. |
| **Spend a point together** | **Buy land while your partner builds** |
| [![Carpentry and Economy highlighted, with one shared skill point](docs/screenshots/team-skills.jpg)](docs/screenshots/team-skills.jpg) | [![P1 reviewing an island purchase while P2 looks at the forge](docs/screenshots/land-and-build.jpg)](docs/screenshots/land-and-build.jpg) |
| **D-pad Up → click left stick → RT** opens Team Skills. Hold **A** on an available skill to learn it for both. | **D-pad Right → X** opens your map. Select an adjacent island, press **A** to check the price and **A** again to buy. |

[**Follow our test world from the first two bridges to a new island →**](docs/PLAY.md)　·　[See what has been tested](TESTS.md)

## Play tonight

Requires **Steam build 6160665 on Windows** and two XInput controllers. The game must be installed separately through Steam.

1. Close Forager. Back up `%LOCALAPPDATA%\Forager` and `%LOCALAPPDATA%\ForagerCouch\Profiles` if present.
2. Extract **Forager-Couch-1.2.0.zip** into a new writable folder and run **Install.cmd** once. For 1.0.0 or earlier, run the old uninstaller first. The automatic GitHub source archives require compilation.
3. Launch through Steam, choose **Controller** and start a fresh **Classic** world without other mods. Press **Start** on pad 2 to join. Use **View + Start** on pad 2 to leave.
4. Save through the ordinary Forager menu. Keep the extracted folder for **Uninstall.cmd** and, after an eligible 1.1.0 upgrade, **Rollback.cmd**. Rollback restores the previous mod only.

## Take on a boss together

[![Thunder Elemental appears in the Ancient Tomb with both players in the arena](docs/screenshots/thunder.jpg)](docs/PLAY.md#boss-fights-and-rewards)

**In a dungeon**, P2 can tap **A** near a loose boss key and tap **A** again to take it. Walk P1 to the gate with the key. After the fight, P2 can inspect the blue chest and confirm **Claim reward**. Either controller can advance the rewards. Release both sticks, triggers and buttons, then tap A once for each item.

**On the island**, either player can open a backpack with **D-pad Up**, highlight a Slime, Skull, Beet or Toxic Sigil and press **Start**. Hold **A** by itself to summon a boss near P1. Release early to cancel.

**If someone falls**, follow the rescue prompt. P2 holds **A** close to P1 to help. To revive P2, P1 stays close. If separated, P2 can hold **LT + B** to regroup.

## Read an item while your partner plays

Press **D-pad Up → Start** to inspect your selection. Use **LB / RB** to browse, **LT** to eat one ordinary serving or drink a Healing Potion and **B** to return to the grid. Rare food needs two deliberate taps of **LT** in Supplies. The world keeps moving, so pick a safe spot.

[![P1 checks Citrus while P2 reads about Stone. Each card shows the total and both shares.](docs/screenshots/details.jpg)](docs/PLAY.md#read-while-your-partner-mines)

## One skill tree, two ways to play

Either player can open the original skill tree with **D-pad Up → Y → LB → Gear → Skills** or the full map with **D-pad Right → X → Y**. These screens take over the TV. The smaller panels let your partner keep moving while you choose a skill or buy land. Either player can learn **Pet** from Team Skills in the overworld. One shared point brings one companion to the team.

Both players earn XP for the same level. While P2 is joined, **80% more effort** gives 5/9 of base XP. If both players each gather as fast as they would alone, that's roughly **11% faster together** before bonuses and rounding. For a more relaxed pace, use **View on pad 2 → Team XP pace** and choose **50% more effort** or **Normal**. Solo keeps the original rate.

## Two sets of hearts, one team

[![Two Supplies panels with different shares of the same berries and separate energy meters](docs/screenshots/supplies.jpg)](docs/PLAY.md#one-berry-one-player)

**D-pad Up → click left stick → D-pad Left** opens Supplies. Choose a food and tap **LT** to eat one. It comes from your share and restores only your hearts or energy. A berry adds five energy at the start of the game. Your partner can keep playing. The original Items menu follows the player in control. The original toolbar belongs to P1.

P2 can use the pickaxe, sword, bow, shovel and six elemental rods. Cycle with **LB / RB**, aim the rod with the right stick and tap **X** or **RT**. Puzzle interactions and effects can differ from P1’s. Both of you benefit from permanent upgrades by default. To trade characters without trading controllers, both players hold their left sticks down as buttons for 1.2 seconds. Repeat to swap back.

## What stays shared

- Each player has hearts, stamina, their own tool selection and a backpack grid. Item shares come from one stock. You share gear unlocks, coins, land and skill points.
- Use **LT + A** at a supported station to browse recipes. A busy station can take one follow-up batch. Stay nearby with the panel open until it starts.
- Travel as a team. At the Druid Tree, Museum, Wizard Tower, Ancient Tomb, Skull Maze, Crystal Cave and Fire Temple, P2 can lead both players through a door. Close both menus and stand still by the threshold. Tap **A**, read the prompt and tap **A** again within 2.4 seconds.
- P1 approaches the gate with the boss key and handles the original toolbar, some puzzle mechanics, special tools and the Void portal. Full menus and dialogue can pause both players. Steam Cloud can sync the world while P2’s profile stays on this PC.

This is an unsigned community mod, unaffiliated with the game's creators. Live testing used virtual Xbox controllers. Physical controllers and the full campaign still need playtesting.

[TV guide in the ZIP](Quick%20start.html) · [Controller guide](START.md) · [Install, remove and build](COUCH.md) · [Partner recovery](tools/gametest/couch_save_test/README.md) · [Test results and limits](TESTS.md)

## Source

The local build adapts [melogo5/forager-coop](https://github.com/melogo5/forager-coop/tree/861a0cf7ad0652aff2e3be46cc04c3cec29ea069). See the [upstream MIT license](LICENSE), [MinHook license](native/third_party/minhook/LICENSE.txt) and [build instructions](COUCH.md#rebuild).
