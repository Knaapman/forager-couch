<h1 align="center"><img src="docs/forager-couch.svg" width="640" alt="Forager Couch"></h1>

<p align="center">
  <strong>Play Forager together with 2–4 people on one Windows PC.</strong><br>
  One Steam copy, one controller each. Bring a phone if you want your own menu screen.
</p>

<h2 align="center"><a href="https://github.com/Knaapman/forager-couch/releases/download/v2.0.0-alpha.15/Forager-Couch.zip">Download Alpha 15 for Windows</a></h2>

<p align="center">
  <strong>Playtest preview</strong> · One ZIP includes the mod and Android app<br>
  <a href="#quick-start">Quick start</a> · <a href="START.md">Controller guide</a> · <a href="companion/README.md">Phone guide</a> · <a href="https://github.com/Knaapman/forager-couch/releases/tag/v2.0.0-alpha.15">Release notes and checksum</a>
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
2. Extract [Forager-Couch.zip](https://github.com/Knaapman/forager-couch/releases/download/v2.0.0-alpha.15/Forager-Couch.zip) into a new writable folder and run **Install.cmd**. Keep the folder for rollback or removal.
3. Launch through Steam. Choose **Controller** if prompted and press **Start** at the title screen. Look for **Couch Co-op Ready**.
4. Load or start a Classic world. Once P1 can move, press **Start** on each guest controller. Press **D-pad Up** for your backpack.

**Pair a phone.** Connect the phone and PC to the same trusted home network. On P2's controller, hold **Select (View/Back) + Start for 3 seconds**, then press **A** to start sharing. Press **Y** for the Android download, or select a player and scan their QR code to use a browser. [Pairing and permissions](companion/README.md)

[Install, upgrade or remove](COUCH.md#install-or-remove) · [Save and exit](START.md#save-or-go-back) · [Build from source](COUCH.md#rebuild)

## In the Alpha 18 source

A single press of **Start** could bring in an extra guest if the controller changed slots while joining. The game now checks which slot keeps reporting the press before it assigns a player. You can still press Start together. [Controller tests](TESTS.md#alpha-18-verification)

A queued batch can keep waiting while you walk away. Press **B** to close the queued card. Reopen that station and press **X** to cancel. Your phone shows which order is waiting and which one is running. Materials are charged when the next batch starts, so other players can still use them in the meantime. The first player no longer gets a misleading “station free” alert when a teammate’s queued batch starts. [Queue controls](START.md) · [Verification](TESTS.md#alpha-17-verification)

If you close the station with **B** while reviewing a craft on your phone, the phone cancels the unconfirmed action and returns to your previous tab. Already queued orders keep their place.

The download above is Alpha 15. Its follow-up order requires keeping the panel open.

## What to expect in Alpha 15

A four-player Steam test with virtual controllers kept the crafted Key and all three guests' saved equipment after a full restart. P2 also disconnected and rejoined while P3 and P4 kept their seats. [Test results](TESTS.md#alpha-15-verification)

Some interactions still need P1, including timed potions. Only P1 and P2 can open the original full-screen menu, which can pause the party. [What each player can do](START.md#what-each-player-can-do)

**Next up** are more guest interactions, longer campaign and boss tests, and playtesting with four physical controllers and a mounted Android phone.

## Help playtest

Try the [ten-minute family playtest](START.md#ten-minute-family-playtest). [Tell us what happened](https://github.com/Knaapman/forager-couch/issues/new) with your game and mod versions, party size, affected player and the steps you took. For a phone issue, include the device, app or browser version and access mode. Keep pairing codes, network addresses and saves private.

Balance measurements stay on your PC. You can [review a local summary](MEASURE.md) before sharing it.

## About this project

I made this for fun so my family could play Forager together on the couch. The couch co-op additions are **100% vibe coded with AI**. This unofficial fan project builds on [melogo5’s multiplayer mod](https://github.com/melogo5/forager-coop) and [MinHook](native/third_party/minhook/LICENSE.txt).

[Project license](LICENSE) · [Earlier playtests and releases](docs/PLAY.md)
