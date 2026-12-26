<h1 align="center"><img src="docs/forager-couch.svg" width="960" alt="Forager Couch"></h1>

<p align="center">
  <strong>Local couch co-op for 2 to 4 players in Forager.</strong><br>
  One Windows PC, one TV/monitor and one Steam copy of the game.
</p>

<p align="center">
  <strong>Alpha 13 · Windows playtest source</strong><br>
  <a href="COUCH.md#rebuild">Build Alpha 13</a> · <a href="#quick-start">Quick start</a> · <a href="START.md">Controller guide</a> · <a href="#help-playtest">Help playtest</a> · <a href="TESTS.md">Test results</a>
</p>

[![Four players explore in separate views. Small colored arrows point to teammates.](docs/screenshots/party-arrows.png)](docs/screenshots/party-arrows.png)

Play together on one camera and split into as many as four views when you spread out. Each player gets their own controller, hearts, stamina, tool selection and personal menus. The party shares the island, inventory, coins, XP and unlocks.

**Phone menus are built into Forager Couch.** Browse the shared backpack, search item descriptions, pin recipes and follow a crafting station on your phone. The rest of the party can keep using the TV menus. Everyone's health, stamina and status stay visible on the TV. Dialogue and story stay there too. [Phone controls](companion/README.md)

**Playtest status.** Alpha 13 on `main` passed offline checks. The new phone menus and controller shortcuts still need a live session with physical controllers and Android. Earlier builds were tested with three physical controllers and four virtual Xbox controllers at 4K. The [earlier Alpha 10 Windows download](https://github.com/Knaapman/forager-couch/releases/tag/v2.0.0-alpha.10) predates phone support. [What we tested and what remains](TESTS.md)

## Quick start

**Starting from GitHub source?** [Build the full mod on Windows](COUCH.md#rebuild) to create **Forager-Couch.zip**. The source download excludes the compiled DLL, Android app and phone runtime. If you have the built ZIP, follow the steps below.

You'll need **Steam Forager 4.1.9** (build **6160665**) on Windows and **2 to 4 XInput controllers**.

1. With Forager closed, back up your world and co-op profiles. [Save and recovery guide](tools/gametest/couch_save_test/README.md)
2. Extract **Forager-Couch.zip** into a new folder and run **Install.cmd**. Keep the folder for **Uninstall.cmd** and **Rollback.cmd**. [Install guide](COUCH.md)
3. Launch through Steam, choose **Controller** if asked and load or create a Classic island. Look for **Couch Co-op Ready** at the title screen.
4. Once P1 can walk, press **Start** on each guest controller. Leave guest pads idle for solo play.

If co-op is off, press **Start** on a guest pad in the world. Press **Right** on **Co-op** to enable it, then **B** and **Start** to join. In open play, any guest can press **Select (View/Back) + B** to leave. [Full controls](START.md)

**Pair a phone.** Connect the phone and PC to the same trusted home network. During play, have **P2 hold Select (View/Back) + Start for 3 seconds**. Press **A** to start sharing. Press **Y** for the Android download and **Y** again to return, or go straight to the player list for browser play.

Select a player and press **A**. Keep **View only** or allow **Use and craft** to spend shared supplies. Press **A** again. Enter the PC address and six-digit code in the app, or scan the player QR code for the browser. After pairing, press **B** on the player list to resume. If you came through **Settings → Phones**, press **B** twice.

## On the couch

| To do this | Use this |
| --- | --- |
| Open your backpack | **D-pad Up**. Everyone can browse the same stock while others keep playing. |
| Check a station recipe | **LT + A** near a supported station. Flick the right stick for **All**, **Ready** or **Missing**. Missing shows which ingredients you need for known recipes. Press **Start** for the recipe book. Unknown recipes show the game's question marks until unlocked. |
| Buy, sell or move stock | At a Market or Vault, open the panel with **LT + A**. Switch sides with **LB / RB**, choose an amount with **Left / Right** and hold **A** for one second. |
| Check the workshop | Click **L3** at a crafting station to see loaded jobs. Press **X** to mark a running machine for the team. |
| Check equipment and feats | Open your backpack and press **LT** for team Gear. Use **LB / RB** to switch between equipment groups. Press **X** in Gear for Feats. |
| Buy an island | Open **Build** with **D-pad Right**. Press **X** for the map, tap **A** to review and hold **A** to spend shared coins. |
| Change tools or eat | **LB / RB** cycles your own belt. **D-pad Down** eats one quick meal from the shared bag. |
| Favorite food | Highlight a quick food or Healing Potion in your pack and press **RT**. **Down** tries your favorites first. |
| Send a ping | Hold **LT** and click **R3** to mark where you are for five seconds. |
| Regroup or revive | A guest can hold **LT + B** to return to P1. Hold **A** near a downed teammate to revive them before the rescue timer ends. |
| Open the original menu | P1 or P2 opens their backpack and holds **Y** for five seconds. The countdown gives the party time to prepare for the pause. |

[![P1 browses the backpack while P2 checks missing building materials, P3 looks at skills and P4 checks the island map.](docs/screenshots/party-menus.png)](docs/screenshots/party-menus.png)

Prefer a permanent split? With P3 or P4 present, P2 can press **View** and switch **Camera** to **Fixed seats**. In the backpack, **L3 → LT** opens your own panel size, vibration, goal tracker and job alert settings.

Personal menus grow when you have a view to yourself. A camera reunion waits when it would move an open menu. Other players can keep exploring, gathering and using their own menus. The original full-screen menu, dialogue and some transitions are shared. [Gear and Feats side by side](docs/screenshots/party-gear-feats.png) · [Two backpacks side by side](docs/screenshots/party-pair.png) · [A rescue in progress](docs/screenshots/party-rescue.png) · [Earlier playtests in screenshots](docs/PLAY.md)

The default shared XP pace is **5/9** of normal for eligible manual awards, equivalent to **80% more effort per level**. Recognized mining rod XP stays at full value. See the balance guide for presets and rescue settings. [Balance and modifiers](BALANCE.md)

[![P2 checks the Market while P3 browses a Vault on another island.](docs/screenshots/party-trading.png)](docs/screenshots/party-trading.png)

## Help playtest

Two-, three- and four-player reports are welcome. Tell us how it felt to play and what you expected when something got in your way. For a bug, include the mod and Steam builds, party size, controller models, resolution, affected player and steps to reproduce it. For phone issues, include the Android or browser version, which player was paired and whether you enabled item use and crafting. Keep pairing codes and network addresses private. For trading issues, include what you moved, the quantity before and after, and whether someone else was at that station. For missing recipes, include the station, item name and tab. [Report an issue or share playtest feedback](https://github.com/Knaapman/forager-couch/issues/new)

If you'd like to help tune balance, open **View** on P2's controller and use **LB / RB** to find **Measure play** on page three. Leave it enabled during your session. Measurement stays on your PC. Save and return to the title to finish the sample. If you choose to share it, review the summary and paste it into your issue. Keep raw logs, saves and account details private. [Generate a local play report](MEASURE.md)

## About this project

I made this for fun so my family could play Forager together on the couch. The couch co-op additions are **100% vibe coded with AI**. This is an unofficial fan project built on melogo5's open-source multiplayer mod and MinHook. [Upstream multiplayer mod](https://github.com/melogo5/forager-coop) · [MinHook license](native/third_party/minhook/LICENSE.txt) · [Project license](LICENSE)

[Earlier two-player release](https://github.com/Knaapman/forager-couch/releases/tag/v1.2.0) · [Earlier 1.3.5 development notes](docs/AUDIT-1.3.5.md)
