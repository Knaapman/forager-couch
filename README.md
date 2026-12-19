# Forager Couch 0.7.0

**[Download the Windows playtest ZIP](https://github.com/Knaapman/forager-couch/releases/download/v0.7.0/Forager-Couch-0.7.0.zip)** · [Release notes](https://github.com/Knaapman/forager-couch/releases/tag/v0.7.0)

The playtest ZIP contains Install.cmd, the compiled mod, source and checks. GitHub’s automatic source archives require a local build.

A local two-player mod for **Steam Forager 4.1.9 on Windows, build 6160665**. One game instance, one screen and two XInput controllers. Launch Forager through Steam as usual. **Press Start on controller 2 once P1 can walk.** Leave the second pad unjoined for solo play.

- [TV guide to open from the extracted ZIP](Quick%20start.html) · [Full controls](START.md)
- [Install, remove, build and package](COUCH.md) · [Test results and limits](TESTS.md)
- [Recover a partner or migrate from 0.6.0](tools/gametest/couch_save_test/README.md)

## Playing together

| Action | Controller |
|---|---|
| Join | Start on the second pad in a Classic world |
| Backpack | D-pad Up on either pad, left stick to select |
| Build | D-pad Right, choose a structure, A to aim, A to confirm |
| Craft | LT + A at a supported station |
| Full game menu | Open your backpack and press Y. Both players share this screen. |
| Leave | View + Start on controller 2 |

A late joiner uses the island’s current level and shared unlocks by default. You can mine while your partner browses a recipe, or both aim different buildings. Both players spend real resources from one world. Only one job can start at a time at the same furnace.

## Before the first game

Close Forager. Back up `%LOCALAPPDATA%\Forager` and `%LOCALAPPDATA%\ForagerCouch\Profiles` if they exist. Extract the ZIP into a new writable folder and run **Install.cmd** once. Keep this folder for **Uninstall.cmd** and, after an eligible 0.6.0 upgrade, **Rollback.cmd**. A rollback restores the old mod only. Older partner records are kept for manual migration.

Start a new Classic world without other mods. Each player gets hearts, stamina and a backpack grid. Press D-pad Up for your pack or Right to build. These panels let the other player carry on. Forager's full menus, dialogue, final land purchases and some room transitions still affect both players. XP for skills and world unlocks is shared. Steam Cloud does not sync P2’s local profile.

This is an experimental community mod, unaffiliated with the game’s creators. The installer and binaries are unsigned. If local policy prevents installation, keep your security settings in place and review the source and build instructions. Live testing used virtual Xbox controllers. Physical controllers and the entire campaign still need playtesting.

## Source

The local build adapts [melogo5/forager-coop](https://github.com/melogo5/forager-coop/tree/861a0cf7ad0652aff2e3be46cc04c3cec29ea069). See the [upstream MIT license](LICENSE), [MinHook license](native/third_party/minhook/LICENSE.txt) and [build instructions](COUCH.md#rebuild). The game must be installed separately through Steam.
