<h1 align="center"><img src="docs/forager-couch.svg" width="640" alt="Forager Couch"></h1>

<p align="center">
  <strong>Play Forager together with 2–4 people on one Windows PC.</strong><br>
  One Steam copy, one controller each. Bring a phone if you want your own menu screen.
</p>

<h2 align="center"><a href="https://github.com/Knaapman/forager-couch/releases/download/v2.0.0-alpha.20/Forager-Couch.zip">Download Alpha 20 for Windows</a></h2>

<p align="center">
  <strong>Playtest preview</strong> · One ZIP includes the mod and Android app<br>
  <a href="#quick-start">Quick start</a> · <a href="START.md">Controller guide</a> · <a href="companion/README.md">Phone guide</a> · <a href="https://github.com/Knaapman/forager-couch/releases/tag/v2.0.0-alpha.20">Release notes and checksum</a>
</p>

[![Four players explore different corners of an island. Each view has its own hearts, stamina, tool belt and arrows pointing to teammates.](docs/screenshots/party-arrows.png)](docs/screenshots/party-arrows.png)

Stay together and share a view. Walk in different directions and the screen splits into as many as four views. Come back together and the cameras reunite.

## Your phone, your menus

Look up an item or plan your next craft while everyone else keeps playing. Use the landscape Android app or a phone browser on your home Wi-Fi. **Everyone can play with just a controller**, even when someone else uses a phone.

[![Player 2's landscape Android screen shows the Forge, recipes, available gold and a button to craft one Coin.](docs/screenshots/phone-forge.png)](docs/screenshots/phone-forge.png)

*Player 2 at the Forge during a live Steam playtest with an Android emulator.*

- **View only** lets you browse the shared backpack, read item descriptions and pin recipes to a shopping list.
- **Use & craft** also lets you eat, use a Healing Potion or confirm one craft. Open the station with **LT + A** on your controller first.
- **On the TV**, everyone can still see health, stamina and status. Story scenes and dialogue stay there. Use your controller for building placement, trading, Vault transfers, land purchases and skill unlocks.

## On the couch

[![Four players in one view. P1 checks the backpack while P2 checks the iron and gold needed to craft a Key.](docs/screenshots/party-forge.png)](docs/screenshots/party-forge.png)

*P1 checks the backpack while P2 gets ready to craft a Key. P3 and P4 can keep moving.*

- **Share the island.** The party shares inventory, coins, XP and unlocks. Each player has their own health, stamina, tool selection and menu cursor.
- **Divide the work.** Gather materials, build bridges, check a Vault or queue a craft while a teammate trades at the Market.
- **Fight together.** Follow the colored arrows to a teammate, regroup with P1 or hold **A** beside a fallen player to revive them.

[Four simultaneous menus](docs/screenshots/party-menus.png) · [Market and Vault](docs/screenshots/party-trading.png) · [Rescue](docs/screenshots/party-rescue.png) · [Balance and XP](BALANCE.md)

## Quick start

You'll need **Steam Forager 4.1.9** on Windows (build **6160665**) and **one XInput controller per player**.

1. Close Forager. [Back up the world and co-op profiles together](tools/gametest/couch_save_test/README.md).
2. Extract [Forager-Couch.zip](https://github.com/Knaapman/forager-couch/releases/download/v2.0.0-alpha.20/Forager-Couch.zip) into a new writable folder and run **Install.cmd**. Keep the folder for rollback or removal.
3. Connect a controller, launch through Steam and leave the controls at rest. Look for **Couch Co-op Ready** on the main menu. If prompted, select **Controller** with Right and A.
4. Load or start a Classic world. Once P1 can move, press **Start** on each guest controller. Press **D-pad Up** for your backpack.

**Pair a phone.** Connect the phone and PC to the same trusted home network. On P2's controller, hold **Select (View/Back) + Start for 3 seconds**, then press **A** to start sharing. Press **Y** for the Android download, or select a player and scan their QR code to use a browser. [Pairing and permissions](companion/README.md)

Download SHA-256 for Alpha 20 is `3bc95e0ce18ab3ca66be078bc44c75fd5bd8f662877681306b5e8f2348f27baf`.

[Install, upgrade or remove](COUCH.md#install-or-remove) · [Save and exit](START.md#save-or-go-back) · [Build from source](COUCH.md#rebuild)

## What changed in Alpha 20

**Go straight to the main menu.** The mod skips both logo screens and chooses Controller when a pad is ready. You still choose Play and your save. Steam loading and first-run setup can take time.

- Hold Shift while starting the game to choose an input method yourself.
- If the wrong controller has the lead, press **Start** on yours at the main menu.

## What we tested

**Alpha 20** passed 1,000 offline checks across 23 suites, plus the Windows phone-host checks and 22 companion tests. The startup checks used simulated game events. A cold Steam launch with physical controllers still needs playtesting. [Test results and limits](TESTS.md#alpha-20-verification)

**Earlier Steam playtests.** On a level 65 island, P2 started two Coin runs, queued one Key and closed the Forge with **B**. The Key started automatically and the shared stack went from 13 to 14. [Queue controls](START.md#craft-and-build)

Four virtual controllers held about 60 fps at 1080p in both a shared view and four fixed views near the same buildings. The Android emulator upgraded from Alpha 18 and returned to the backpack after sleep. [Alpha 19 results](TESTS.md#alpha-19-verification)

Some interactions still need P1, including timed potions. Only P1 and P2 can open the original full-screen menu, which can pause the party. [What each player can do](START.md#what-each-player-can-do)

**Next up** are more guest interactions, longer campaign and boss tests, and playtesting with four physical controllers and a mounted Android phone.

## Help playtest

Try the [ten-minute family playtest](START.md#ten-minute-family-playtest). [Tell us what happened](https://github.com/Knaapman/forager-couch/issues/new) with your game and mod versions, party size, affected player and the steps you took. For a phone issue, include the device, app or browser version and access mode. Keep pairing codes, network addresses and saves private.

Balance measurements stay on your PC. You can [review a local summary](MEASURE.md) before sharing it.

## About this project

I made this for fun so my family could play Forager together on the couch. The couch co-op additions are **100% vibe coded with AI**. This unofficial fan project builds on [melogo5’s multiplayer mod](https://github.com/melogo5/forager-coop) and [MinHook](native/third_party/minhook/LICENSE.txt).

[Project license](LICENSE) · [Earlier playtests and releases](docs/PLAY.md)
