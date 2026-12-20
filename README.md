> **1.3.6-dev is a source preview.** The Windows download is still **1.2.0**. [Stable controls](https://github.com/Knaapman/forager-couch/blob/v1.2.0/START.md) · [Build the preview](COUCH.md#rebuild) · [Steam tests](TESTS.md) · [Previous audit](docs/AUDIT-1.3.5.md)

<h1 align="center"><img src="docs/forager-couch.svg" width="960" alt="Forager Couch"></h1>

<p align="center">
  <strong>Two-player local co-op for Forager on one PC and one TV/monitor.</strong><br>
  Share a screen when you’re close. Explore in split-screen when you’re apart.
</p>

<p align="center">
  <a href="https://github.com/Knaapman/forager-couch/releases/download/v1.2.0/Forager-Couch-1.2.0.zip"><strong>⬇ Download v1.2.0 for Windows</strong></a><br>
  <a href="#quick-start">Quick start</a> &nbsp; · &nbsp;
  <a href="START.md">Controls</a> &nbsp; · &nbsp;
  <a href="#co-op-balance-and-modifiers">Balance</a> &nbsp; · &nbsp;
  <a href="docs/PLAY.md">Screenshots</a>
</p>

[![The camera splits as P1 explores a new island and P2 stays by the furnace. Each player has their own hearts and stamina.](docs/screenshots/split-screen.jpg)](docs/PLAY.md)

> I made this for fun so my wife and I could play Forager together on the couch. I built on [melogo5’s open-source multiplayer mod](https://github.com/melogo5/forager-coop) and **100% vibe coded the couch co-op additions with AI**.

## Quick start

**You’ll need** Windows, [Forager on Steam](https://store.steampowered.com/app/751780/Forager/) **4.1.9** (build **6160665**) and **two XInput controllers**. One copy runs both players. No second account, server or keyboard is needed to play.

1. **Back up your island.** Close Forager. Copy `%LOCALAPPDATA%\Forager` and, if present, `%LOCALAPPDATA%\ForagerCouch\Profiles` somewhere safe.
2. **Install once.** For the public release, extract [Forager-Couch-1.2.0.zip](https://github.com/Knaapman/forager-couch/releases/download/v1.2.0/Forager-Couch-1.2.0.zip). To test the preview, [build and package it first](COUCH.md#rebuild), then extract that ZIP to a separate folder. In a new writable folder, run **Install.cmd** and keep the folder for removal. The [installer](Deploy.ps1) places the unsigned mod file `version.dll` beside `Forager.exe`. [Upgrade instructions](COUCH.md#install-or-remove)
3. **Start in Steam.** Connect both pads and choose **Controller** if asked.
4. **Check the main menu.** In 1.3.6-dev, look for a green **Couch Co-op Ready** at the top right. **0 mods** is normal here. That counter tracks Workshop mods separately.
5. **Join with Start.** Load a Classic island or choose **Play → + → Classic** for a fresh world. Try it without other mods first. Once P1 can walk, press <kbd>Start</kbd> on pad 2. Look for the second set of hearts on the right. Try opening your backpack with <kbd>↑</kbd> while your partner chops a tree.

**Test status** · Earlier physical playtests caught sprite overlap. The current update has Steam tests with simulated controllers. A fresh two-pad test and a full campaign are still pending. [Results and known limits →](TESTS.md)

## What it’s like to play together

| Plan two builds at once | Read while your partner mines |
| :---: | :---: |
| [![P1 selects a bridge and P2 checks the forge](docs/screenshots/building.jpg)](docs/screenshots/building.jpg) | [![P1 mines while P2 watches the stone count rise on an open item card](docs/screenshots/mining.jpg)](docs/screenshots/mining.jpg) |
| **Share a skill tree** | **Fight a boss together** |
| [![Both players browse different skills with one shared point](docs/screenshots/team-skills.jpg)](docs/screenshots/team-skills.jpg) | [![Both players meet the Thunder Elemental in the Ancient Tomb during a diagnostic test](docs/screenshots/thunder.jpg)](docs/PLAY.md#boss-fights-and-rewards) |

- **Each player** has their own hearts, stamina, selected tool and backpack. You split a common stock of items. Eating a berry uses one from your share and restores only your energy.
- **The team** shares XP, skills, gear unlocks, coins and land. A guest joins at the team’s level by default. You can hand someone the second controller halfway through a save.
- **Personal menus** let the other player carry on. Enemies and hunger stay active. Full-screen menus, dialogue and rewards can pause both players.
- **The camera** splits and reunites automatically. Both players travel through doors together. P1 still handles the original toolbar, some special tools and puzzles, the Void portal and approaching boss gates with the key.

[Follow an island from the first bridge to the next land purchase](docs/PLAY.md) · [See the boss fights and rewards](docs/PLAY.md#boss-fights-and-rewards)

## What changed in 1.3.6-dev

Either player can call a boss. If you both hold **A** on different sigils, the first successful summon ends the other hold. Your partner keeps their item and their place in the backpack. **Boss already here** stays on the card during the fight.

| Both players holding A | P2 calls Skeleton King |
| :---: | :---: |
| [![The two summoning warnings sit on either side of the Summoner achievement](docs/screenshots/dev-sigil-warnings.png)](docs/screenshots/dev-sigil-warnings.png) | [![P1 keeps both Slime Sigils while Skeleton King appears beside P2](docs/screenshots/dev-sigil-boss.png)](docs/screenshots/dev-sigil-boss.png) |

The screenshots above are from the Steam diagnostic run. In the packaged preview, we also checked [Dark Beet](docs/screenshots/dev-sigil-beet.png), [Toxic Guardian](docs/screenshots/dev-sigil-toxic.png) and [both backpacks after rejoining](docs/screenshots/dev-sigil-reload.png) with two virtual Xbox controllers.

[Steam checks and limitations](TESTS.md) · [Summoning controls](START.md#summon-a-boss-from-your-backpack) · [Co-op review checklist](docs/COOP-REVIEW.md)

## What changed in 1.3.5-dev

| One furnace, two recipe lists | Each building hint follows its own preview |
| :---: | :---: |
| [![P1 checks missing brick ingredients while P2 checks steel at the same furnace](docs/screenshots/dev-recipes.png)](docs/screenshots/dev-recipes.png) | [![P1 is aiming near a furnace, while P2’s hint has moved above the bridge target](docs/screenshots/dev-placement.png)](docs/screenshots/dev-placement.png) |

Steam 4.1.9 with two virtual Xbox controllers. Both players can browse one furnace. If both start an order at the same moment, [one job starts and the other player sees Station busy](docs/screenshots/dev-busy.png).

- **Private menus.** Press A near the top edge of a furnace to check recipes while your partner keeps moving. The placement hint moves away from your target or hides when space is tight.
- **Aim and interact.** Turn from a chicken toward an NPC and the A prompt follows the new target. If you press A on the same frame as the turn, press again after the icon moves.
- **Spend together.** Dropping a warning cancels a hold. Release A and try again. A new controller or focus change also invalidates a large crafting preview.
- **Keep your own share.** Rare food needs a visible second prompt. If your partner changes bag mode, review your serving again. Building while moving the cursor requires a fresh A on the chosen tile.
- **Return to your island.** The mod retries a temporarily unavailable P2 profile before joining. If *P2 save off* persists, check the Steam profile and reopen the island before playing on.

[Regression results and remaining limits](docs/AUDIT-1.3.5.md) · [Earlier findings](docs/AUDIT-1.3.4.md)

## Controller changes in 1.3.4-dev

These four screenshots come from a 1.3.4-dev Steam playtest with two virtual Xbox controllers. The gallery above shows the stable release.

| P1 checks materials while P2 chooses a recipe | One skill point unlocks Industry for both |
| :---: | :---: |
| [![Two furnace panels on the same island](docs/screenshots/dev-furnace.png)](docs/screenshots/dev-furnace.png) | [![Both skill panels show Industry learned after reloading](docs/screenshots/dev-industry.png)](docs/screenshots/dev-industry.png) |
| **Two ground targets** | **P2 collects an egg with A** |
| [![Both pick markers at the bases of trees](docs/screenshots/dev-targets.png)](docs/screenshots/dev-targets.png) | [![The A button appears next to the chicken on the right](docs/screenshots/dev-chicken.png)](docs/screenshots/dev-chicken.png) |

**Before testing** use a disposable island. If you see *P2 save off*, reopen the world after checking the active Steam profile. In crowded areas, check the target after changing aim. If a purchase warning disappears, release A. [Why these precautions matter](docs/AUDIT-1.3.4.md)

Both players use **A** or **LT** to eat in Supplies and **X** to give one from separate shares. P1 can use quick meals and Team Skills while P2 adjusts settings. D-pad Down uses one egg from your share when other quick foods are unavailable. The mod checks that the other player saw the preceding warning for skills, land and boss summons. Release A and hold it again once both players can see the warning.

Either player can open the private Spirit Forge panel. Hold **A** for one second at shrines and slot machines. P2 can confirm Giant Beet dialogue with a second tap. [Controller instructions](START.md#interactions-to-try-together) · [Interaction audit](tools/catalogue/README.md)

P2’s pick cursor now uses the game’s ground markers. P2 can tap **A** near ready chickens, sheep, magic deer and the shared pet. A Steam playtest with two virtual Xbox controllers verified chicken and sheep interactions. Other animal types still need playtesting. [Test coverage](TESTS.md)

## Planning and automation in 1.3.4-dev

Preview a market bill with **Left / Right** or press **X** on a vault item to find more of it in active vaults. Your recipe and building pins stay with you if you reconnect before leaving the world. The native trade menu still handles actual purchases and transfers.

- At a furnace, open **LT + A**. Choose coal, brick, iron or gold. **X** still selects up to ten. Hold **RT** and tap **X** for up to 100. Release both, check the materials and press **A** to start. Your partner can keep playing.
- Open a station’s **recipe book** with **Start**. Follow an ingredient with **RT**, pin a batch with **R3** and click **L3** for your shopping list. Press **X** there to combine both lists. If you each need four wood and the team has five, you’ll see three missing.
- Check the **vault or market** while your partner keeps moving. Compare stored items with your combined backpack or check each market price against the shared wallet. Hold **Y** for transfers or trading in the full menu.
- A confirmed mining rod harvest earns its full base XP even at the slower co-op pace. The optional [session report](MEASURE.md) now separates these awards from the rest. Unidentified awards still follow the team setting.

## Co-op balance and modifiers

**Team XP defaults to 80% more effort.** With P2 playing, 90 base XP from manual work earns the team 50 XP before bonuses. If you each earn XP at your usual solo pace, you’ll level about **11% faster together**. Playing solo restores the normal rate. Joining or leaving never changes XP you’ve already earned.

To adjust these settings, press **View on pad 2**. Use **LB / RB** to switch pages, **Left / Right** to change a value and **A** or **B** to save. Previous settings carry over.

| Setting | Default | Other options |
| --- | --- | --- |
| Team XP pace | **80% more effort** (5/9 XP) | **50% more effort** (2/3 XP) or **Normal** (full XP) |
| Friendly fire | **Off** | **On** allows teammate hits. The mod ignores them below two hearts |
| P2 damage taken | **Normal** (1× damage, 1 second of protection after a hit) | **Easy** (0.5×, 1.5 seconds) or **Hard** (1.5×, 0.75 seconds) |
| P2 level | **Shared** follows the team’s level and permanent heart and stamina upgrades | **Personal** gives P2 a separate level for maximum hearts and stamina. Skills and unlocks stay shared. |
| Inventory | **P2 share** reserves part of each stack for P2 | **Shared** lets either player use the whole stack. Food still only helps the person who eats it. |

<details>
<summary><strong>How stamina and rescues work</strong></summary>

- **P2 stamina** drains with distance walked. Holding **B** to sprint makes P2 18% faster and costs 2.5× as much energy over the same distance. A dodge costs 4 energy and has a 45-step cooldown (about 0.75 seconds at 60 steps per second).
- **Either player can rescue the other in Classic.** You normally have 12 seconds. Move close with a clear path, release **A**, then hold **A** for 1.5 seconds. The rescued player gets half their hearts rounded up, at least 30 energy up to their maximum and brief protection.
- **If time runs out or you both fall**, Forager handles the team’s defeat. Disconnecting a controller interrupts the hold while the timer keeps running during play.

[Rescue settings and limits](COUCH.md#rooms-and-rescues) · [XP calculations](COUCH.md#team-xp-pace)

</details>

## Keep this handy on the couch

**1.3.6-dev controls.** Use the four D-pad shortcuts while walking. In a backpack, Up and Down browse items while Left and Right transfer them. If you downloaded **1.2.0**, use the [controls for that release](https://github.com/Knaapman/forager-couch/blob/v1.2.0/START.md).

| Action | Controller |
| --- | --- |
| Harvest or attack | Hold **X**. P2 can also use **RT**. |
| Open your pack | Tap **D-pad Up** or **B**. P2 should stand still and release B in under 0.3 seconds, or tap **Y**. Use **Start** for item details and **B** to go back. |
| Eat one quick meal | Tap **D-pad Down** alone when hurt or hungry. Only the player who eats recovers. |
| Learn a skill | **D-pad Left** opens Team Skills. Choose an available skill and hold **A** for one second to spend one shared point. |
| Build or buy land | **D-pad Right** opens Build. Press **X** for land. Tap **A** to review, then hold **A** for one second to buy. |
| Use a station, vault or market | Press **A** nearby. Use **LT + A** to pick out a station in a crowd. |
| Check what you’re missing | At a station tap **Start** for the [recipe book](START.md#plan-a-recipe-before-you-have-the-materials). Browse locked recipes, set a quantity and click **R3** to pin your list. |
| Regroup | P2 holds **LT + B** to return to P1. |
| Travel together | Close both panels. At a supported door, one player holds **A** for one second. The other releases **A**. |
| Revive a partner | Stand close, release **A**, then hold **A** for 1.5 seconds. Watch the ring and countdown. |
| Leave or rejoin | P2 holds **View / Back** and presses **Start** to leave. Release both, then tap **Start** to rejoin. |
| Get controller help | On P2, tap **View**, then tap **Y**. In either backpack, click the right stick. |
| Open a full menu | From your pack, Build list, land map, station, vault or market, release the buttons and **hold Y alone for 0.45 seconds**. This may pause both players. |
| Save and exit | P1 presses **D-pad Up**, releases it and **holds Y**. From Items, press **RB** three times and choose **Save and exit to menu**. |

[All controls](START.md) · [Boss keys and rewards](START.md#boss-keys-and-dungeon-rewards) · [Summon a boss](START.md#summon-a-boss-from-your-backpack) · [What changed in 1.2.0](https://github.com/Knaapman/forager-couch/releases/tag/v1.2.0)

## Questions before you start

<details>
<summary><strong>Can I still play solo or continue an existing island?</strong></summary>

Yes. Leave P2 unjoined for solo play. To continue a co-op world, use the same Steam account and PC. Steam Cloud can sync the island, but **P2’s profile stays on this PC**. Keep both backups together when moving or restoring a save. [Saves and backups](COUCH.md#saves-and-backups) · [Partner recovery](tools/gametest/couch_save_test/README.md)

</details>

<details>
<summary><strong>What if the second controller won’t join?</strong></summary>

Close any menus, let go of both sticks and tap **Start** alone on pad 2. If co-op is disabled, use **View** on pad 2 to enable it. If needed, close Forager and run `tools\GamepadCheck\ControllerCheck.exe` from the extracted ZIP. [Controller troubleshooting](START.md#if-one-controller-is-missing)

</details>

<details>
<summary><strong>How do I uninstall or go back to 1.1.0?</strong></summary>

Close Forager and run **Uninstall.cmd** in the folder you installed from. After a supported direct upgrade, **Rollback.cmd** restores the previous mod. Both scripts leave saves in place. [Installation and removal](COUCH.md#install-or-remove)

</details>

## Feedback and source

[Report a bug](https://github.com/Knaapman/forager-couch/issues/new) with your controller models, Steam build, resolution, which player was affected and the steps to reproduce it. Please keep saves and account details private.

The [Windows ZIP](https://github.com/Knaapman/forager-couch/releases/tag/v1.2.0) includes the installer, controller checker, offline TV guide and source. GitHub’s automatic source archives require [building from source](COUCH.md#rebuild).

Forager Couch is an unofficial fan project, unaffiliated with Forager’s creators. Thanks to [melogo5/forager-coop](https://github.com/melogo5/forager-coop/tree/861a0cf7ad0652aff2e3be46cc04c3cec29ea069) and [MinHook](native/third_party/minhook/LICENSE.txt). [MIT license](LICENSE)
