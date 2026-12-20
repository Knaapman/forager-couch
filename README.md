# Forager Couch · Four-player alpha

> **Experimental branch.** The [public Windows release](https://github.com/Knaapman/forager-couch/releases/tag/v1.2.0) is for two players. This branch needs a [source build](COUCH.md#rebuild). Four-player gameplay still needs live testing.

**One PC, one TV/monitor, one island.** The goal is to play together with two to four controllers in a single Steam copy of Forager for Windows. Start solo and press **Start** on the next controller once P1 can walk.

[Controller guide](START.md) · [Build and install](COUCH.md) · [Test results](TESTS.md) · [Balance logs](MEASURE.md)

[![Two-player prototype with one character exploring and another by the furnace](docs/screenshots/split-screen.jpg)](docs/PLAY.md)

*Earlier two-player build. [More two-player screenshots](docs/PLAY.md).*

## What changes in this branch

| When you… | What the mod does |
| --- | --- |
| Walk north from the party | Gives your group the top half. Head northeast from that group and the top can split again. Views keep their sides until the groups reunite. |
| Check a recipe | Shows **All**, **Ready** and **Missing** on a right-stick flick. Counts and shortages sit beside the selected recipe. A shorter list takes up less space. |
| Pick up the last berry | Puts it in one shared backpack. Whoever eats it gets the benefit. The others keep their own health and energy. |
| Help a teammate | Press **X** on food or a Healing Potion, preview the effect and use **A** to confirm. During a boss fight, [hold LT, then Down](START.md#help-a-teammate) beside one injured teammate. |
| Start a boss encounter | Blocks new disruptive menus and keeps quick food and rescues available. With P3 or P4 present, everyone must approve a sigil summon before the item is spent. |
| Get knocked out | Gives teammates a default 12 seconds to reach you and hold A. |
| Reconnect | Keeps the other players in their seats. Guest progress is stored in a local party profile. |

## Before you try it

Use **Steam Forager 4.1.9, build 6160665** with XInput controllers. Back up the world and partner profiles, then test on a new Classic island. The party save format differs from older versions. [Save and rollback guide](tools/gametest/couch_save_test/README.md)

Personal panels keep the world moving. Full native screens can pause the group and remain controlled by P1 or P2. Some effects and automatic dungeon events still depend on P1. This is local play only. [Known limits and verification](TESTS.md)

Shared XP defaults to 5/9 of normal for eligible manual awards, equivalent to **80% more work per level**. Recognized mining rod XP stays at full value. Skills and permanent unlocks are shared. [Controller settings](START.md#balance-and-local-measurements)

## About this project

I made this for fun so my family could play together on the couch. The couch co-op additions are **100% vibe coded with AI**. They build on [melogo5’s open-source multiplayer mod](https://github.com/melogo5/forager-coop). This is an unofficial fan project.

[Report a bug](https://github.com/Knaapman/forager-couch/issues/new) with your controller models, resolution, party size and what happened. Please keep saves and account details private. [License](LICENSE)
