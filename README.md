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

## In development

[1.3.5-dev source and screenshots](https://github.com/Knaapman/forager-couch/tree/dev/balance-1.3#what-changed-in-135-dev) · [Steam test results](https://github.com/Knaapman/forager-couch/blob/dev/balance-1.3/TESTS.md) · [Follow-up audit](https://github.com/Knaapman/forager-couch/blob/dev/balance-1.3/docs/AUDIT-1.3.5.md)

The preview lets both players check different recipes at the same furnace. It also adds ground markers and animal prompts for P2, moves building hints clear of each player’s target and checks shared purchases more carefully. The Windows download above stays at **1.2.0** while the preview gets more playtesting.

## Quick start

**You’ll need** Windows, [Forager on Steam](https://store.steampowered.com/app/751780/Forager/) **4.1.9** (build **6160665**) and **two XInput controllers**. One copy runs both players. No second account, server or keyboard is needed to play.

1. **Back up your island.** Close Forager. Copy `%LOCALAPPDATA%\Forager` and, if present, `%LOCALAPPDATA%\ForagerCouch\Profiles` somewhere safe.
2. **Install once.** Extract [Forager-Couch-1.2.0.zip](https://github.com/Knaapman/forager-couch/releases/download/v1.2.0/Forager-Couch-1.2.0.zip) into a new writable folder and run **Install.cmd**. The [installer](Deploy.ps1) places the unsigned mod file `version.dll` beside `Forager.exe`. Keep the folder for removal. Upgrading from 1.0.0 or earlier? Run your old uninstaller first.
3. **Start in Steam.** Connect both pads, choose **Controller**, then load a Classic island or choose **Play → + → Classic**. Try a fresh world without other mods first.
4. **Join with Start.** Once P1 can walk, press <kbd>Start</kbd> on pad 2. Look for the second set of hearts on the right. Try opening your backpack with <kbd>↑</kbd> while your partner chops a tree.

**Test status** · Steam testing used two virtual Xbox controllers. Physical pads and a full campaign still need playtesting. [Results and known limits →](TESTS.md)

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

## Co-op balance and modifiers

**Team XP defaults to 80% more effort.** With P2 playing, 90 base XP earns the team 50 XP before bonuses. If you each earn XP at your usual solo pace, you’ll level about **11% faster together**. Playing solo restores the normal rate. Joining or leaving never changes XP you’ve already earned.

To adjust these settings, press **View on pad 2**. Use **LB / RB** to switch pages, **Left / Right** to change a value and **A** or **B** to save. Previous settings carry over.

| Setting | Default | Other options |
| --- | --- | --- |
| Team XP pace | **80% more effort** (5/9 XP) | **50% more effort** (2/3 XP) or **Normal** (full XP) |
| Friendly fire | **Off** | **On** lets you hurt each other |
| P2 damage taken | **Normal** (1× damage, 1 second of protection after a hit) | **Easy** (0.5×, 1.5 seconds) or **Hard** (1.5×, 0.75 seconds) |
| P2 level | **Shared** follows the team’s level and permanent heart and stamina upgrades | **Personal** gives P2 a separate level for maximum hearts and stamina. Skills and unlocks stay shared. |
| Inventory | **P2 share** reserves part of each stack for P2 | **Shared** lets either player use the whole stack. Food still only helps the person who eats it. |

<details>
<summary><strong>How stamina and rescues work</strong></summary>

- **P2 stamina** drains with distance walked. Holding **B** to sprint makes P2 18% faster and costs 2.5× as much energy over the same distance. A dodge costs 4 energy and has a 0.75-second cooldown.
- **If P1 falls**, P2 normally has 12 seconds to get close and hold **A** for 1.5 seconds. P1 returns with one heart. Another fall within 10 seconds skips the rescue window.
- **If P2 falls**, P1 stays close for 1.5 seconds. P2 returns with half their maximum hearts rounded up and at least 30 energy.

Times assume 60 game steps per second. [More on rescue limits](COUCH.md#rooms-and-rescues) · [XP calculations](COUCH.md#team-xp-pace)

</details>

## Keep this handy on the couch

| Action | Controller |
| --- | --- |
| Harvest or attack | Hold **X**. P2 can also use **RT**. |
| Open your pack or inspect an item | **D-pad Up**, then **Start** for details. **B** goes back. |
| Build or buy land | **D-pad Right** to build. Press **X** there for the map. |
| Use a station | **LT + A** near a supported station. |
| Regroup | P2 holds **LT + B** to return to P1. |
| Revive a partner | P2 holds **A** beside a fallen P1. To revive P2, P1 stays close. |
| Leave or rejoin | P2 holds **View / Back** and presses **Start** to leave. Release both, then tap **Start** to rejoin. |
| Save and exit | P1 presses **D-pad Up → Y**, then **RB** three times from Items. Choose **Save and exit to menu**. |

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

Close Forager and run **Uninstall.cmd** in the folder you installed from. If you upgraded directly from the 1.1.0 Windows release, **Rollback.cmd** restores the previous mod. Both scripts leave saves in place. [Installation and removal](COUCH.md#install-or-remove)

</details>

## Feedback and source

[Report a bug](https://github.com/Knaapman/forager-couch/issues/new) with your controller models, Steam build, resolution, which player was affected and the steps to reproduce it. Please keep saves and account details private.

The [Windows ZIP](https://github.com/Knaapman/forager-couch/releases/tag/v1.2.0) includes the installer, controller checker, offline TV guide and source. GitHub’s automatic source archives require [building from source](COUCH.md#rebuild).

Forager Couch is an unofficial fan project, unaffiliated with Forager’s creators. Thanks to [melogo5/forager-coop](https://github.com/melogo5/forager-coop/tree/861a0cf7ad0652aff2e3be46cc04c3cec29ea069) and [MinHook](native/third_party/minhook/LICENSE.txt). [MIT license](LICENSE)
