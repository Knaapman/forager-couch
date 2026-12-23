# Forager Couch · Four-player Alpha 7

> **Experimental branch.** The [public Windows release](https://github.com/Knaapman/forager-couch/releases/tag/v1.2.0) is for two players. This branch needs a [source build](COUCH.md#rebuild). Alpha 6 ran at 4K with four virtual Xbox controllers and received family playtest feedback. Alpha 7 addresses that feedback with offline checks. [Test results](TESTS.md)

**One PC, one TV/monitor, one island.** The goal is to play together with two to four controllers in a single Steam copy of Forager for Windows. Start solo and press **Start** on the next controller once P1 can walk.

[Controller guide](START.md) · [Build and install](COUCH.md) · [Test results](TESTS.md) · [Balance logs](MEASURE.md)

[![Four players exploring in separate views. Small colored arrows point to teammates.](docs/screenshots/party-arrows.png)](docs/screenshots/party-arrows.png)

*Four views in one running game. Follow the small arrows in your friends’ colors to find them again. Click any screenshot for the 4K original.*

## What changes in this branch

| When you… | What the mod does |
| --- | --- |
| Walk north from the party | Gives your group the top half. Head northeast from that group and the top can split again. Views keep their sides until the groups reunite. |
| Pass another group | Keeps your side through a crossing. Travel together for a moment and the divider fades. The next split follows your new direction. |
| Open your backpack | Press **Up**. Your panel grows when you have a view to yourself. Friends in the same view can keep moving. |
| Change tools | Use **LB / RB** to cycle your own belt. All four cards show the selected item, hearts and stamina. |
| Buy an island | Open **Build** with **Right**, press **X**, choose a tile and review the price. Hold **A** to spend shared coins. |
| Check a recipe | Shows **All**, **Ready** and **Missing** on a right-stick flick. Counts and shortages sit beside the selected recipe. A shorter list takes up less space. |
| Pick up the last berry | Puts it in one shared backpack. Whoever eats it gets the benefit. The others keep their own health and energy. |
| Help a teammate | Press **X** on food or a Healing Potion, preview the effect and use **A** to confirm. During a boss fight, [hold LT, then Down](START.md#help-a-teammate) beside one injured teammate. |
| Start a boss encounter | Blocks new disruptive menus and keeps quick food and rescues available. With P3 or P4 present, everyone must approve a sigil summon before the item is spent. |
| Get knocked out | Gives teammates a default 12 seconds to reach you and hold **A**. A distant downed guest can hold **LT + B** for 1.5 seconds to regroup for a rescue. |
| Reconnect | Keeps the other players in their seats. Guest progress is stored in a local party profile. |

### Four players, four menus

[![P1 browses the backpack while P2 checks missing building materials, P3 looks at skills and P4 reviews the island map.](docs/screenshots/party-menus.png)](docs/screenshots/party-menus.png)

P2 can check what a Furnace needs while P1 looks in the shared backpack. P3 can browse the skill tree and P4 can price the next island at the same time. The world keeps moving. For the original full-screen menu, P1 or P2 can hold **Y** for five seconds in a personal panel. A countdown warns everyone before play pauses.

[Compare two backpacks](docs/screenshots/party-pair.png) · [See a rescue in progress](docs/screenshots/party-rescue.png) · [Earlier two-player screenshots](docs/PLAY.md)

### How the camera follows the group

Start together and try a short detour. The camera ignores small movements while you mine and waits before splitting near the edge. If one person goes exploring, the other three can keep 60% of the screen when there is room. If a teammate sets off after the explorer, the camera can give them a temporary view on the way. When they catch up you have two pairs. Spread out further and everyone can have their own view.

![Camera diagram showing a northern pair splitting and then a southern pair splitting](docs/split-camera.svg)

*Illustration of the [simulated four-controller route](tools/gametest/couch_hidden_test/README.md). P3 and P4 keep their corners when P2 walks east.*

Two neighboring views can rejoin while the other side keeps playing. The interaction prompt follows the character across the fading divider. If the last guest leaves with your backpack open, you get solo controls back and keep your pinned goals. [See how this was tested](TESTS.md#alpha-5-controller-and-camera-replay).

A nearby boss can draw the camera toward the fight. An orange **!** points toward a boss outside your view. In dungeons and interiors everyone still moves within the original camera's reach. [Camera and rescue controls](START.md#split-and-reunite)

## Before you try it

Use **Steam Forager 4.1.9, build 6160665** with XInput controllers. Back up the world and partner profiles, then test on a new Classic island. The party save format differs from older versions. [Save and rollback guide](tools/gametest/couch_save_test/README.md)

Personal panels keep the world moving. Full native screens can pause the group and remain controlled by P1 or P2. Some effects and automatic dungeon events still depend on P1. This is local play only. [Known limits and verification](TESTS.md)

Shared XP defaults to 5/9 of normal for eligible manual awards, equivalent to **80% more work per level**. Recognized mining rod XP stays at full value. Skills and permanent unlocks are shared. [Controller settings](START.md#balance-and-local-measurements)

## About this project

I made this for fun so my family could play together on the couch. The couch co-op additions are **100% vibe coded with AI**. They build on [melogo5’s open-source multiplayer mod](https://github.com/melogo5/forager-coop). This is an unofficial fan project.

[Report a bug](https://github.com/Knaapman/forager-couch/issues/new) with your controller models, resolution, party size and what happened. Please keep saves and account details private. [License](LICENSE)
