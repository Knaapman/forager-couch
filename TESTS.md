# Forager Couch verification

Steam Forager 4.1.9, Windows build 6160665. The current **Forager-Couch.zip** is an experimental build. [Reproduce the checks](COUCH.md#rebuild) or [read the controller guide](START.md). Earlier results apply to the builds named in each section.

## Alpha 21 verification

The Windows host fixture launched directly into a P2 invitation, verified view-only access and cancelled the code. It also checked player selection, permissions, revocation, the signed APK and shutdown. All 22 companion tests and 54 installer groups passed. The Android parser rejected malformed links, public addresses and installer codes. A synthetic 1280 × 720 camera frame with the PC-generated QR matrix decoded correctly in both landscape directions using the APK’s ZXing library and invitation parser.

A live game on a real phone is still needed to check camera focus on a TV, permission denial and retry, interrupted scans, WebView pairing, a second phone joining another seat and controller-only play after dismissing the code. No camera hardware or emulator was used in this round.

### Forge queue regression check

The added fixture starts two Coins with exactly four Gold Ingots and four Iron Ingots in stock, then queues one Key at that Forge. It checks P1 and P2 separately with the panel open and closed. The Key must start once after the last Coin, using the remaining two Gold Ingots and four Iron Ingots. The fixture simulates the timer. Verify the actual payouts in a live world by checking the coin balance and Key count before and after production.

All 23 offline suites passed with 1,004 group results, including 173 crafting groups. The 22 companion tests, native phone action, bridge and host fixtures, and Android address and pairing parser checks passed. A fresh live test of the queue on this build and a physical phone pairing test are still outstanding.

## Alpha 20 verification

All 23 offline suites passed, reporting 1,000 groups across builds including 60 input and 52 installer groups.

**Startup.** The offline input suite builds the player startup code against a simulated game. It checks both logo callbacks, the first controller choice in each of four logical slots, one-shot disarming, manual keyboard and mouse input, missing devices, an invalid or transitioning picker, rejected option writes and restoration when native completion is unavailable. Separate tests use the real input router with fake XInput reports to check focus, trigger and stick movement, other controllers, and the absence of scripted button presses.

**Package.** The offline installer includes an upgrade from Alpha 19 and rollback of its DLL and phone files. The Windows host and Android app remain bundled. The native host checks covered pairing, permissions, the APK download and shutdown. The 22 companion tests passed.

**Still to playtest.** Confirm a cold Steam launch with a connected pad reaches the main menu without a logo delay, an input prompt or an accidental Play action. Check keyboard fallback without a pad, a late connection, a held key, Steam Input, a controller outside slot zero, first-run setup and P1 control after loading. The startup tests above use simulated game events. The earlier live runs below used earlier builds.

## Alpha 19 verification

**Save continuity.** Disposable Windows fixtures simulate interrupted staging, locked guest files, a competing save in the same slot, directory replacement, a Steam account change and rollback to a known revision. A busy profile defers joining. After the lock clears, the test reloads three guests and checks inventory, equipment, health, energy and both XP tracks. The profile format is unchanged. Forager can still write an unfamiliar revision that looks like a normal autosave. Close the game before restoring or syncing files. A hard exit can lose unsaved progress.

**Combat and rooms.** The offline party fixtures enter and leave an interior with separate cameras, release private panels and rejoin after an exit. They interrupt sigil votes, simulate a wipe and stop an attack when the native reward opens. The second target and other guests cannot continue that attack through the reward card. Live dungeon transitions, boss rewards, revivals under pressure and a full-party defeat still need a campaign playtest.

**Phones and the Forge.** The mounted browser test interrupts a confirmation and checks that late responses cannot replace a newer session. The native bridge loses the HTTP response after P4's meal reaches the game fixture while P1 crafts. Checking the receipt recovers the outcome without a second order. Other tests cover the last berry, the last supply for a craft and a controller's reserved next batch. A physical phone on intermittent Wi-Fi and four physical controllers are still outstanding.

**Camera.** Across 72 simulated island routes, players stop at a corner, turn around an obstacle and meet again. While all six pairs are too far apart to reunite, only the four displayed panes need HUD measurements. The fixtures cover all seat orders at 30, 60 and 120 Hz.

**Build checks.** All 23 offline suites passed 990 groups including 50 deployment checks. The installer fixture verifies upgrade and rollback from Alpha 18. All 22 companion tests, native phone tests and package checks passed. Android version code 13 has the same signing certificate as Alpha 18.

**Steam Forge queue.** On a disposable level 65 island, four virtual Xbox controllers joined. P2 started two Coin runs, queued one Key and closed the panel with B. After the Coins, the same Forge started the Key exactly once and charged four iron and two gold ingots. The shared backpack showed 13 Keys during production and 14 after completion. This was an in-session controller test. The test world files were unchanged after closing the game.

**Steam save and restart.** On a separate disposable level 2 island, all four packs showed five stacks. P2 disconnected and rejoined, the players split and reunited, and P4 left and returned. P1 saved and exited through the game menu. A new Steam process restored all three guest positions and all four packs still showed five stacks. The guest profile, including health, stamina, tool, level and XP, matched the saved bytes on disk. The test did not compare every shared item quantity. Files outside each test island matched the pre-test backups.

**Android.** An API 36 emulator installed Alpha 18 and then updated to Alpha 19 in place. The 2400 × 1080 landscape demo resumed on the same backpack screen after sleep. The drop during a real HTTP confirmation was tested separately against the native fixture.

**Steam performance.** Three 60-second samples per view and build on the same level 65 island at 1920 × 1080. The table shows the median of each run's p95 time between game presents, measured using PresentMon. Each build recorded 32,339 intervals. None exceeded 50 ms.

| View | Alpha 18 | Alpha 19 | Alpha 19 median FPS |
| --- | ---: | ---: | ---: |
| Solo | 17.32 ms | 17.31 ms | 59.97 |
| Four players together | 17.50 ms | 17.35 ms | 59.91 |
| Four fixed views | 17.46 ms | 17.44 ms | 59.90 |

This is a capped, stationary comparison with the players near the same buildings. It measures application frame timing. Hardware display latency, four distant active islands, heavy factory loads and 4K still need separate tests. The Steam installation also passed an upgrade from Alpha 18, rollback and reinstall. Each step verified both the native DLL and the phone files.

## Alpha 18 verification

**Controller assignment.** In Alpha 17 one press of Start admitted P2 from slot 3, then P3 from slot 2. The same controller subsequently opened P3's backpack. The input fixture now replays this sequence with both a direct move and a one-sample overlap. The mod checks Start on each unassigned controller for 50 ms, or until a short tap ends. A press that moves to another slot settles there. Players already in the game keep immediate control.

**Separate inputs.** Tests cover short taps, simultaneous Start, staggered presses, a change of focus, an interrupted sample, reconnects and Select + Start. Holding a button through an interruption cannot create a new player. Physical controllers and Steam Input configurations can differ. Check the first join, open each player's pack, then reconnect one controller while the others play.

**Steam verification.** Using four virtual Xbox controllers on a disposable Classic island, the first press of Start without any preparatory guest input admitted only P2. In a separate replay, the controller rig moved Start between two virtual pads mid-press. The game recorded the slot change, admitted one player and let the continuing controller open P2's backpack. Two other controllers then joined on the same tick, opened distinct backpacks and left P2 in control. For simultaneous joins the game uses the controller order it receives from Steam.

**Full replay.** One attempt ended with the players too close to trigger a split. The repeat used a longer path and verified a two-by-two split, regrouping, a P2 unplug and reconnect, and P4 leaving and rejoining. Each connected player saw five stacks. Original saves and profiles outside the test world matched the backups.

**Automated checks.** All 23 offline suites passed 976 group checks, including 52 input groups and 48 installer groups. All 21 phone tests passed. The package checks passed and Android version code 12 uses the preceding signing certificate.

## Alpha 17 verification

**Forge handoff.** The offline tests make the station appear idle on the exact update between P1 finishing and P2 starting. They check that the phone and controller show no false free alert, that repeating a recipe ends the old reminder, and that the second batch charges once. If a teammate spends the last ingredient first, the unpaid batch cancels and the first player gets a single free alert.

**Offline coverage.** Across the initial run and targeted reruns, all 23 suites passed 970 group checks across builds, including 46 installer checks. The first four-seat sigil test failed once and passed unchanged on retry. Its warning timer now uses simulated time in the fixture. The tests cover 192 pairs of competing summons and verify that a 251 ms stall requires a fresh hold. The game still uses its real clock.

**Phone menus.** All 21 companion tests passed. A browser replay with simulated station responses covered seven viewport sizes. Closing the station during a phone review restored the previous backpack page without submitting the craft. An open recipe search stayed usable until dismissed. The replay submitted only the intended meal and craft. The Android package uses the previous preview signing certificate.

**Steam with four virtual Xbox controllers.** On a disposable Classic island the four players opened separate backpack panels with five stacks each. P1 and P4 browsed backpacks while P2 opened Build and P3 opened Team Skills. Removing P2's controller left the other three players able to browse. P2 rejoined, the camera split during movement and merged after regrouping, and P4 left and rejoined. A save through the native menu and a full Steam restart restored all three guest positions and the five stacks on each panel. The party profile file matched byte for byte after reload. Original saves and profiles outside the test world were unchanged.

**Controller issue addressed in [Alpha 18](#alpha-18-verification).** One Start press from a virtual controller produced both P2 and P3 join events on the first attempt. Leaving and rejoining restored separate controls. A second full run after exercising each guest stick before joining passed without intervention. The Alpha 18 tests above reproduce the change of slots during a press.

**Additional regression tests.** Two or three guests can strike one resource on the same step. Nonlethal hits all count. A final hit produces one harvest callback, even when the buttons stay held. This is a simulated target. The native phone tests also checked that a phone and a controller competing for the last berry or the last crafting material can spend it only once in either order. The companion tests passed with both the system and bundled Node runtimes.

**Still to check.** Repeat the Forge handoff with physical controllers and Android, including a same-recipe order and a race for the last ingredient. Check closing an unconfirmed phone order, losing Wi-Fi, actual drops and XP when harvesting together, and rejoining during split-screen play. A full overnight session remains outstanding.

## Alpha 16 verification

**Steam Forge.** On a disposable Classic world using virtual controllers, P2 ordered two Coins, queued one Key, closed the card with B and walked away. The next batch started at the same Forge when the Coins finished. The log showed one debit of four Iron Ingots and two Gold Ingots for the Key. In another run P1 queued a Key behind three Coins, closed the panel, reopened it and pressed X. The game showed cancellation and no second debit occurred. Alpha 15 had cancelled the waiting Key on B.

**Phone and controller checks.** The 23 offline runs passed 960 group checks across builds. The 21 companion tests passed. The mounted browser replay covered a waiting order, its quantity, player isolation, and the transition between running and free. It used simulated station responses. The APK was rebuilt and verified with the previous preview signing certificate.

**Still to check.** Play with physical controllers and Android hardware. Try losing focus, entering combat, sharing the last ingredient and reopening the job during a split. Unpaid orders are session-only. An external cancellation of the last run can look like normal completion to the station. Cancel the waiting order first.

## Alpha 15 verification

**Steam save and restart.** Four virtual Xbox controllers joined a disposable copy of a level 65 Classic world. P2 ordered one Key at a Forge. The station deducted four iron ingots and two gold ingots. The shared stack rose from 12 to 13. P1 used **Save and exit to menu**. After quitting Forager and launching it again through Steam, the party rejoined with 13 Keys. The three guest records matched the saved values, including the Void Sword, Demon Bow, Fire Rod and P3's 215.25 of 216 stamina. This run used controllers for crafting. The world was already at level 65, so the test did not cover gaining a level.

**Guest controls.** Disconnecting P2 left P3's backpack open. P3 changed selection and P4 browsed a different page. After they closed both menus, P2 rejoined, opened their own pack and held Select + Start for three seconds to open Phones. The test world and its profiles were archived separately. All 14 original world files and 26 original profile files matched their starting checksums.

**Automated checks.** All 23 offline runs passed with 952 group results across builds, including 42 installer checks. All 46 numbered regression cases and 21 host and demo tests passed. The camera suite covered 2,976 routes and 1,139,145 simulated frames, including a disconnect near a split at 30, 60 and 120 Hz. The tests also cover party profile recovery when a solo save updates the world while the profile is locked, correct island marker authorship and blocking shared travel while another guest has a panel open.

Native tests gave the last berry or last gold to exactly one action in either phone and controller order. They included bag and Vault stock and two competing stations. Browser tests covered seven phone sizes and a delayed response after reconnect. Only the two intended actions were sent. Copies of the installed Alpha 14 files passed upgrade, repeated rollback, reinstall and uninstall. The actual Steam upgrade and APK signing continuity were verified.

**Still open.** Use the [family checklist](START.md#ten-minute-family-playtest) with four physical controllers, a mounted phone over Wi-Fi and a controller-only player. Check comfort, real network interruptions and simultaneous actions. Guest tools and shared dialogue have [role differences](START.md#what-each-player-can-do). The automated checks do not cover every quest or late-game item.

## Alpha 14 verification

Steam Forager ran with four virtual Xbox controllers and one Android 16 emulator in landscape. P2 opened Phones with Select + Start, paired with **Use and craft**, then opened the Forge with LT + A. The phone showed stored Gold Ingots even with none in the backpack. Confirming one Coin queued one job for P2. The game logged one ingot spent (8,253 to 8,252) and the party balance went from 2,699.25 to 2,732.25 after collection.

Disconnecting P2 kept P1, P3 and P4 in their seats. The phone waited, then required a new code when P2 rejoined. After pairing again, P2 used one Meat Skewer from the phone. The stack fell from 186 to 185 and P2 stamina went from 212 to 216. The other three players stayed at 216. Select + B let the guests leave, and stopping sharing closed the phone host. The 14 existing world files matched their pre-test checksums after exit. This run checked live effects. It did not test persistence across a save and reload.

All 23 offline runs passed (946 group results), including 40 installer checks and 25 recognised upgrades. Copies of the installed Alpha 13 files passed upgrade, repeated rollback, reinstall and uninstall. The Steam installation also passed upgrade and rollback. The 21 host and demo tests passed. The native fixtures exercised all 14 menu layouts and verified a Vault-only Coin and a mixed bag and Vault Key. The browser replay checked updated storage counts, a stable confirmation button during automated production and dismissal when a count fell. Tests with physical controllers and a mounted phone over home Wi-Fi are still pending.

## Alpha 13 integrated menu verification

The packaged Alpha 13 build passed all 23 offline runs on Windows, covering 944 group results across builds. The input replay checked both button orders, early release, the three-second threshold and a direct return to play. The timing tests also interrupted the gesture with a focus change, controller change, disconnect, overlay or pause. Two-, three- and four-player simulations kept guests joined during the pairing shortcut and exercised Select + B separately. A legacy settings file retained the other player preferences.

All 19 host and demo tests passed. The browser replay kept the menus in English with a device set to nl-NL across seven viewport sizes and exercised item use and crafting. The phone fixtures checked 14 menu layouts, permissions, live connections to a local test host, the TV download and host shutdown. The Android package has the same application ID and signing certificate as its predecessor and a higher version code.

The installer fixture passed 38 checks, including 24 upgrade paths, preserving a changed legacy folder and refusing a modified backup on rollback. Physical controller and Android playtesting for this update is still pending.

## Phone menu checks

Run the [offline and phone suites](COUCH.md#rebuild) for this version. The native fixtures use simulated actors and a synthetic panel. Coverage includes 14 personal menus, seat-specific production, stock changes, two concurrent actions, read-only invitations, permission changes, code expiry and shutdown. The APK build tests address parsing and verifies the preview signature. Packaging checks that the launcher and public assets match the signed APK.

For an isolated browser replay, start `companion\runtime\node.exe companion\server\start.mjs --port 4378` from the package root. In another terminal, with Playwright CLI available, open `playwright-cli open http://127.0.0.1:4378/ --browser=msedge`, then run `playwright-cli run-code --filename=companion/tests/mounted-flow.js`. The replay rejects live or LAN hosts. It uses synthetic panels and simulated responses to check English menus across display sizes, search, pins, revoked access, returning to the correct page and recovery from missing frames. Close the test browser and stop the demo afterwards.

### Physical playtest checklist

1. In open play with P2 joined, hold **Select (View/Back) + Start** for **3 seconds**. Check that Phones opens and P2 stays in the party. Press **A** to start sharing and **Y** for the Android APK. Scan the TV code with a real phone and return to the player list with **Y**.
2. Pair one phone with **View only** and one with **Use and craft**, leaving two players on controllers alone. From the player list, press **B** to resume. Repeat through **Settings → Phones** and verify that **B** twice returns to play.
3. Check mounted phones, a full backpack, a station on the second page, actual production status and a disconnect during confirmation. A station becoming free does not confirm item collection. Check the TV for vitals, status, dialogue and story.
4. With menus closed, have each guest leave with **Select + B** and rejoin with **Start**. Check that an earlier phone cannot spend supplies for the new player. Return to the title screen and verify the sharing session ends.

## Alpha 11 built-in Phones

The offline suite simulates controller play and installation. Additional tests use the bundled Windows process over loopback, synthetic actors and generated test frames. They cover player codes, QR rendering, delivery of the signed Android package, session changes, revocation, startup conflicts and shutdown. The menu checks exercise 14 layouts, station ownership, simultaneous actions for two players, changes to stock, stale prices, wrong seats, replay and blocked scenes.

Still pending for this build are a live Steam co-op session and a physical Android controller mount. Check four controllers with zero, one and several phones. Pair from the TV, open a station on just one pad, verify a single spend and disconnect during confirmation. Check that the TV menus remain usable. Rejoin a player, return to title and load another island. Old phone approvals must not carry over to a new player or world. The Steam results below apply to earlier versions.

## Alpha 10 trading, production and personal menus

We used **three virtual Xbox controllers at 3840 × 2160** in Steam Forager with a separate copy of a level 65 Classic save. These checks cover three runs during development. The last run used the published DLL. The family tested three physical controllers on an earlier preview.

| In-game check | Result |
| --- | --- |
| Vault | P1 withdrew a Stone and returned it. P3 did the same while P1 browsed Build. The backpack and Vault totals changed in opposite directions by one each time. |
| Forge | P3 found Coin, selected Key, reopened the menu on Key, compared backpack and stored quantities, then queued ten Keys. The production board showed the job and its owner. Four runs were still queued after saving and reloading. |
| Market | P2 placed a Market and bought one Stone Floor and three Berries. The wallet dropped by five and six coins respectively. The Market, an Iron Wall purchase and the Vault stock persisted through reloads. |
| Same item | P2 tried to sell a Stone while P3 tried to store it. The backpack went from 546 to 545. Only the sale committed and P3 saw a stock change warning. |
| Personal controls | P3 favorited a Berry and used Down. The stack fell from three to two. The favorite survived leaving and rejoining. We tried a guest decoration, compact panels, separate menus, fixed seats and a marker in all three views. |

**Retested on the release DLL.** An early sale estimate missed the 25% price bonus. After the fix, selling two Stones paid the displayed 8.25 coins and ten paid 35.75. An early release of A bought nothing. On the next full hold, P2 bought an Iron Wall for 28 coins while P3 withdrew one Stone on the same frame. Stock fell from ten to nine, the pack gained one wall and the wallet fell from 2,727.25 to 2,699.25. P3 put the Stone back and located it in the active Vault. P1 browsed Build while P3 read Feats. We saved, exited and verified that all original save and profile files matched their backups.

**Simulated checks.** All 23 offline runs passed with 935 group results across builds. All 46 numbered regression cases passed. All four seats saw synthetic early and late catalogs in native order on all 13 crafting station types, with hidden rows masked and each seat retaining its own selection. The menu fixtures also checked 64 skills, 41 gear slots, 103 feats, 319 synthetic inventory entries and 49 request tiles. Camera scenarios covered 2,976 routes and 1,139,145 simulated frames. These are automated inputs and fixtures, not a complete playthrough.

**Still to test.** Four physical controllers, long campaigns, uncommon items, interior edge cues and the full set of production stations at several progression levels need more hands-on testing. Indoor camera movement and some conversations remain shared. Timed potions that depend on the native player still require P1.

## Alpha 9 and the level 65 playtest

We loaded a separate copy of a level 65 world in Steam Forager with four virtual Xbox controllers at 3840 × 2160. The private menus showed 64 learned skills, a completed Feat and the existing shared inventory. We placed a Forge with P4, saw Coin immediately, spent one Gold Ingot and saw the resulting coins appear while teammates kept browsing.

We also placed a Vault, transferred one Stone through the original interface and opened the private view. Both menus valued the Stone at 1 C. The private view showed one Stone in the Vault, the remaining backpack count and the storage location. After saving the test copy we compared the original save files and overworld data with their backups. The files matched byte for byte.

In this world the original Magical build category showed five entries. The Alpha 8 private view showed 55, including upgrade variants such as Nuclear Furnace. The Nuclear Forge is an upgrade of an existing Forge using Nuclear Machinery. The live production test above used the regular Forge.

After installing Alpha 9, four virtual controllers opened the four Build categories simultaneously. The same advanced world showed the original five Magical entries in order. A separate starting world showed five masked entries under Magical and still listed material shortages for known early blueprints. All 23 offline runs passed with 893 group results, and all 46 numbered regression cases passed.

## Alpha 8 menu parity

We opened the original Gear, Skills and Feats screens in Forager, then compared the corresponding private screens in a fresh Classic test world at 3840 × 2160. Three virtual Xbox controllers independently browsed Gear, Feats, Skills, Build and the island map. P1 moved and gathered while P2 and P3 stayed in their menus. The test world saved and reloaded through Steam.

The early skill tree showed the same four revealed skills on each controller. Gear showed its four groups, the Basic Backpack's effect, and the same treasure and land totals as the original tab. Locked Feats used question marks and showed the original requirement. Build showed question marks for unknown blueprints. The land map quoted the current adjacent offer and rejected a purchase with an empty wallet.

The saved berry showed the same base value, 1 C, in the two private detail panels after restarting. All 23 offline runs passed with 890 group results. They cover recipe locks, revealed recipes with missing ingredients, Coins before the first order, inputs during catalogue changes, Feat rewards on unlock, Vault values and another controller's quote refreshing after a land purchase. All 46 numbered regression cases passed. Late-game station and Vault cases were simulated. Four physical controllers still need a session on this build.

## Alpha 7 after the family playtest

The Alpha 6 log recorded a Forge with two recipes. Coins appeared after the first native Coin order and could vanish when that session's recipe observations expired. Alpha 7 reads the station's game recipe list, including eligible gear. The offline checks cover Coins before any native order, ingredient and unlock changes, list refresh, batch payment and refunds.

The tests also cover starting co-op settings from a spare controller while co-op is off, a five-second Y hold across slow frames and its countdown in manual camera layouts. In the camera routes, a reader's pane holds through repeated reunions while other panes can join. A new split still gives roaming players their own camera. Closing the menu restores normal reunion behavior.

Guest fairy checks cover the native field heal restoring the activating guest's hearts and stamina, with P1's stats left alone. Capture checks cover all five critters, the shared bottle count, a second press and an adjacent station when no bottle is available.

All 23 offline runs passed with 880 group results. The camera suite ran 2,976 routes and 1,139,145 simulated frames. All 46 numbered regression cases also passed. The family playtest used up to three physical controllers on Alpha 6 and provided feedback on menu movement, recipe availability and guest interactions. The Hori recovery path, recipe and critter changes still need a live session on the new build.

## Alpha 6 in the game

We ran Steam Forager on Windows at **3840 × 2160** in two separate Classic test worlds. First we used a diagnostic build that supplied controller reports for four seats. Then we started an ordinary build from Steam with four virtual Xbox 360 controllers on Windows XInput slots 0 through 3. The game handled movement, camera changes, combat, item use and saving. We compared game screenshots with the mod log. These checks span several iterations of the branch. Four physical controllers and a long campaign still need playtesting.

| Scenario | What happened |
| --- | --- |
| Join and split | Three guests joined P1. The game moved between one, two, three and four views. Four separate views showed colored direction arrows near the players. Regrouping restored one camera. |
| Read and play | Four backpacks opened together. We also displayed a backpack, missing building materials, team skills and the island map at the same time. P1 kept moving and attacking while guests browsed. |
| Full menu | A short hold left the world running. P1 and P2 each opened the original menu after the countdown. All four players appeared in the roster. |
| Spend and save | Each seat purchased an island from its own map. The wallet went from 300 to 270, 190, 140 and 80. The islands and 80 coins survived a restart. P4 placed a Furnace and queued an Iron Ingot. |
| Use supplies | P1 and P4 ate separate berries. P1 used a potion on P3. Later P3 used one directly from the belt. Each potion cost one item and healed only P3. |
| Rescue and defeat | P1 revived P3 with A. A separate 12-second timeout handed defeat to Forager. The game returned to the title and all seats could join again after loading. The last rescue rerun kept all cards visible during the countdown. |
| Boss vote | P4 proposed a Slime Sigil. P3 cancelled and the item remained. A later unanimous vote spent one sigil and summoned the Slime King. Backpacks stayed closed during the fight. Quick eat used three berries while P4 was down. All four fell and Forager handled defeat. We did not beat the boss. |
| Disconnect | P2 dropped out while P3 and P4 stayed. With the last guest gone, solo controls and the original HUD returned. |

The test harness provided supplies, coins and controlled knockdowns. One screenshot pass replenished health for menu inspection. We disabled that aid for the rescue rerun and Slime King fight. Test controls and fixture changes are absent from the ordinary build.

**Ordinary build.** We picked Controller on the input screen and joined three guests using Start. The Slime King was still present after reloading the first test island. On a fresh island we reached four views, opened four backpacks, used different menu types, and switched back to two players. Removing the second virtual device left seats 1, 3 and 4 active. Reconnecting and pressing Start brought P2 back in the same seat. We saved through the original menu. After a full restart the new island loaded again. In the final build we opened settings, a backpack, team skills and the island map simultaneously. On returning to two players, pressing Down together reduced the shared stack from seven berries to five. These tests exercise Windows device routing. They cannot establish physical wireless reliability, vibration or TV input latency.

**Offline coverage.** All 23 runs passed with 866 group results. They cover both the older two-player behavior and the new four-seat paths, including simulated game objects, input reports, filesystem recovery and a mock Steam library. Other checks cover 46 numbered regression cases, balance reports, object catalogue validation and package integrity.

- Join two guests on one frame. Disconnect P2 or P4 and keep the remaining seats stable. Rejoin, use different tools and take damage independently.
- Split north and then east, cross for an extended period, merge and split again. Check panels, cursors and hints against different viewport sizes.
- Spend the last ingredients on one controller while another is building. Check meal effects and limited supplies. Repeat with old inventory allocations present.
- Block new panels during a recognized boss encounter. Keep movement, rescue and quick meals. Reject stale, cancelled or distant sigil votes. Exercise simultaneous knockdowns, expiry and the handoff to native defeat.
- Simulate the input picker. Only a neutral first test pad gets Right. The runner must poll Right and a release before receiving one A. Check late connection, loss of focus, no release, manual input and capability queries.
- Save and restore synthetic party records. Exercise direct upgrade, rollback and removal against temporary files.

The Alpha 6 camera suite covers 2,976 routes and 1,096,905 simulated frames. An extra check covers all 24 assignments of four players to screen quadrants. A transition into a lower quarter initially moved one character by nearly 99 GUI pixels in one step. The fix eases in the margin above their head. The original 85-pixel limit for that route now passes. A separate silent replay passed 2,640 input frames and checked 9,720 projected positions. Its largest single step was 82.79 GUI pixels.

## Alpha 5 controller and camera replay

The optional [silent replay](tools/gametest/couch_hidden_test/README.md) passed 2,640 ticks with simulated XInput reports, including 2,500 co-op ticks and 9,720 projected player positions. It checked the controller router, the mod’s guest movement code and the real camera calculations in sequence. P1 stayed still. The test recorded 14 diagrams by reading its own hidden Direct3D render target. It ran with a muted, silent audio session and sampled no foreground process change.

| At 1280 × 720, 60 simulated ticks per second | Earlier code | Alpha 5 |
| --- | ---: | ---: |
| P2 enters a third view while following P4 east | 131.04 px | 81.51 px |
| Largest final step as P2 and P4 share the right view | 64.57 px | 1.12 px |

The figures measure one-frame displacement in this particular route. An 82-pixel step can still be noticeable. The route also exercises a northbound pair splitting left and right, four separate views, focus loss with a held stick, reconnecting with Start already held, P2 leaving first, P3 continuing to move, and all three guests rejoining after solo play.

The wider camera suite now covers **2,976 routes and 1,096,905 frames**. It adds 480 rotated and mirrored partial reunions, including 240 interruptions. It checks the three-to-two, four-to-three and four-to-two transitions. For each merging view, guests pointing at one simulated object must produce exactly one A prompt per receiving camera. The test caught a duplicate prompt when an actor crossed the divider before the view assignment changed.

Separate party tests reproduced the last guest leaving by unplug or the Alpha 5 leave shortcut, with and without P1’s backpack open. They checked that P1 got controls back, pinned goals survived, and native menus or rewards kept their camera if P2 stayed.

These are simulations. The diagnostic renderer draws player markers on a grid. Steam, Forager, physical pads, game audio and final sprite layering remain outside this check.

## Alpha 4 movement and split-screen tests

The production camera and HUD code ran against simulated GameMaker calls without launching the game. The [route runner](tools/gametest/couch_view_test/README.md) checked **2,496 scenarios across 1,008,825 frames** at five display sizes from 1024 × 768 to 2560 × 1080. The main checks were pane ownership, visible actors and cursors, culling coverage, menu placement, stable sides and recovery.

| Cases | What we exercised |
| ---: | --- |
| 760 | Every seat takes a trip in eight directions across all seven local party combinations with P1. Each route splits once and reunites once. |
| 480 | One player crosses a trio, then a teammate leaves the trio to join them. Half of the runs temporarily return the display to the native camera. |
| 80 | Each of four explorers leaves in each cardinal direction. The remaining players and explorer open and close backpacks in all 16 combinations. |
| 496 | Every assignment of the active players to four corners. This includes 1,152 guest disconnects and rejoins. |
| 80 | One to four borrowed cameras become unavailable, then return. No writes to reserved surface cameras during the outage. |
| 280 | Repeatable mixed movement, personal menus, simultaneous placement, changing display size, late updates, missing actors and 560 overlay interruptions. |
| 320 | One or three teammates already have a backpack open when someone leaves in any of eight directions. |

A separate 16-second replay at 1280 × 720 follows P4 east. P3 checks a backpack and P2 catches up with P4. Giving P2 a temporary view on the destination side reduced the measured final handoff from roughly 400 to 33 GUI pixels. P1 and P3 stayed in place at that handoff. The largest single step for P2 was 81 pixels when the third view opened. Some repositioning remains visible.

The extended HUD checks cover clipped menus and simultaneous spending warnings. A card still outside the player's pane cannot authorize a purchase or summon. A separate rescue test covers an unplugged P2 at timer expiry, held input during defeat and a fresh join after simulated respawn.

## Alpha 2 teammate healing

- The item tests cover all 12 sender and recipient combinations with four seats. They execute the production picker and payment code using simulated controllers, GameMaker calls and inventory. They cover capped healing and energy, shared Gluttony XP, the final serving, failed removal, cancellation, stale selection and an unspawned character.
- The combat tests run the gesture against simulated characters and a substitute payment handler. They check interrupted holds, ties, full health, disconnects, one target receiving overlapping requests and two separate pairs healing at once. The item tests exercise the real mod payment handler separately with simulated inventory.
- Alpha 6 verified a potion from P1 to P3 and guest belt use. The full combat assistance matrix still needs a live check. On a disposable world, test both directions with two pads, then a group of four. Record the stock and all four sets of vitals before and after each use. Verify that split panels show the intended seat, an early release cancels, and Down alone still eats.

## Alpha 3 camera checks

Both the regular and diagnostic x86 DLLs compiled. The 808 results include 40 camera and interface groups, eight motion groups, eight HUD and action groups, and 32 placement groups. Different builds can run the same checks. These are simulated results.

- At 30, 60 and 120 Hz, a seven-second walk apart and back produced one split and one reunion each time. At 1280 × 720, the largest horizontal camera-induced movement in one step was 28.22, 14.42 and 7.37 GUI pixels respectively. The two crossed-player cases kept the final step below six pixels on both axes at 60 Hz.
- A [960-frame route](tools/gametest/couch_view_test/README.md) took four players from one view to two, three, four and back. The test checks each player's projected position every frame. During P3's backpack interaction P3 moved less than 20 GUI pixels per frame. The other three cameras stayed within 0.1 pixels per frame during the settled interval.
- The tests include every active seat combination, lost or duplicated cameras, interrupted reunions, opening menus on opposite sides, delivery of prompts to one view, and a distant building cursor. A separate path checks 1,320 moving layouts at four resolutions.
- The solver aims for at least 85% of normal character size when together and 75% when split. These are preferences. Camera shortages, small viewports and keeping several actors visible can override them.

These measurements describe camera geometry at a simulated update rate. They do not measure actual frame rate, controller latency, sprite depth or the readability of game text.

## Pending in-game checks

1. Play with four physical controllers, including changing controller order, battery loss, reconnecting and returning to solo play.
2. Approach the same chicken from opposite sides during a reunion. Check the interaction glyph, sprite depth, reward screens and frame pacing around heavy automation.
3. Defeat a boss, test automatic dungeon entry and repeat simultaneous rescues and teammate healing under pressure.
4. Check a long campaign, several cold starts, controller remapping and other mods. Back up the world and the local party profile together.

The sections below describe earlier two-player builds. Alpha 6 uses a shared inventory by default.

---

# Forager Couch 1.3.6-dev

[Controls](START.md) · [Build and test](COUCH.md#rebuild) · [Rollback](COUCH.md#install-or-remove)

Steam Forager 4.1.9, build 6160665. The local preview DLL has SHA-256 `9F86650D0E8C15099E9BD1F7183686F9249451E7DD1E20DB5DEB8497C2255852`. Rebuilding can change the hash.

## Two players calling different bosses

We used disposable Classic worlds. The diagnostic builds used simulated input and supplied two Slime Sigils and two Skull Sigils. The game handled the summons, inventory changes and boss spawns.

| Steam check | Result |
| --- | --- |
| Release both buttons early | Both stacks stayed at two. Both cards stayed open. |
| Both start together, P1 finishes first | One Slime King appeared. Slime went from two to one. Skull stayed at two and P2 kept the card open. |
| P2 starts about 31 ms earlier | One Skeleton King appeared. Skull went from two to one. Slime stayed at two. P1 saw **Boss already here** after the interruption message. |
| Both hold while the Summoner achievement appears | The first run showed overlapping warnings. After the layout change, both warnings cleared the title at 1280 × 720. |

Both bosses were visible to the game's check immediately. The delayed detection problem was reproduced only in simulation. The first run used the cancellation change. The second also included the updated prompts and layout. The [screenshots](https://github.com/Knaapman/forager-couch/blob/dev/balance-1.3/README.md#what-changed-in-136-dev) come from that second run.

### Installed preview with two virtual Xbox 360 controllers

The packaged 1.3.6-dev DLL ran in Steam using two virtual XInput devices. The diagnostic build had prepared the test island and saved it through the game's menu. The installed preview contains no input simulator or item grant.

- P2 took one Toxic Sigil from the shared stock. Both players held A briefly on different sigils and released. Neither stack changed.
- Both players then held A through confirmation. [P1 summoned Dark Beet](https://github.com/Knaapman/forager-couch/blob/dev/balance-1.3/docs/screenshots/dev-sigil-beet.png). Beet went from two to one. Toxic stayed at two.
- The party fell and the game showed four attempts left. On reload P2 rejoined with one heart. [Both cards still showed the correct counts and active boss](https://github.com/Knaapman/forager-couch/blob/dev/balance-1.3/docs/screenshots/dev-sigil-reload.png). P1 revived P2 during the next fight.
- In a fresh copy [P2 summoned Toxic Guardian](https://github.com/Knaapman/forager-couch/blob/dev/balance-1.3/docs/screenshots/dev-sigil-toxic.png). Toxic went from two to one. P1 held A on the Beet Sigil during the fight. Both Beet Sigils remained.
- The installed DLL matched the package. Its rollback file matched the previously installed 1.3.5-dev DLL. Existing worlds and partner records matched their pre-test backups.

These checks cover summoning, interruption and rejoining. They do not measure boss difficulty or establish a full campaign clear.

## Offline checks for 1.3.6-dev

All **550 groups in 17 suites** passed, including 23 meal and sigil groups and 21 installer groups. All 46 additional simulated regressions passed. The sigil test covers 192 combinations of different sigils, processing order, stack size, bag mode and detection timing. Under delayed detection the old logic charged twice in 96 of 96 cases. The new logic charged once in all 192 cases. A rejected first use with no debit preserves the other hold.

The controller checker, save recovery check, 16 balance-report tests, seven catalogue tests and three packaging tests passed. Earlier physical playtests exposed sprite overlap. This version still needs a physical retest.

---

# Previous 1.3.5-dev results

[Changes, screenshots and known gaps](https://github.com/Knaapman/forager-couch/blob/dev/balance-1.3/docs/AUDIT-1.3.5.md) · [Controller guide](START.md) · [Build and test](COUCH.md#rebuild) · [Rollback](COUCH.md#install-or-remove)

The tested DLL has SHA-256 `86B5797A004C4BEC27B1A7C21E9AF6C32EA7254FEFFF42FD24D203634050F97F`. A new compilation may produce a different hash. This preview targets Steam Forager 4.1.9, build 6160665.

## Steam checks

These runs used a disposable Classic island in the real Windows game with two virtual Xbox 360 controllers. No physical controllers were used.

| Check | Observation |
| --- | --- |
| Final DLL, reload | Steam loaded the saved partner, six item stacks and the previous stamina value. Start on pad 2 rejoined. Both players could open their own backpack. |
| Final DLL, top and bottom | P2 browsed the furnace while P1 collected a fairy. P1 then opened a separate panel on the same station. P1 checked brick and P2 checked steel. Missing ingredients remained visible to both players. |
| Final DLL, simultaneous orders | Both pressed A on coal. The game logged one job. Wood went from 11 to 9, with 7 for P1 and 2 for P2. P2 saw *Station busy*. |
| Final DLL, building | Both bridge previews moved independently. P2’s label moved up to keep the lower tile clear. B canceled both. The old A prompt stayed hidden behind the open backpacks. |
| Final DLL, exit | Save and Exit returned to the title. The partner log reported a clean close with no pending writes. The installed DLL matched the package. |
| Earlier 1.3.5-dev builds | P2 collected an egg. Both players ate at once and gave food in both directions. Two attempts at the last berry consumed one. P2 rejoined after a simulated disconnect with skill panels open. |
| Earlier 1.3.5-dev builds | P2 made coal while P1 checked land. P2 placed one bridge after a mixed button press had been rejected. The wood split went from 8/8 to 8/6 to 8/2 and the last split survived restart. |
| Installer | Repeated rollback restored the prior packaged 1.3.4-dev DLL byte for byte. The final install retained its rollback file. |

## Offline checks

All **547 groups in 17 suites** passed. Input 19, bags 161, actors 88, views 25, crafting 65, trade 14, placement 13, saving 31, backup 6, skills 10, XP 16, digging 10, meals 21, combat 25, buffs 15, spawning 8 and deployment 20.

All **46 numbered regression cases** passed. These include controls and deliberately injected engine failures. They are separate from live gameplay. Recovery, controller checker self-test, 16 balance-report tests, seven catalogue tests and package integrity checks passed.

## What still needs playtesting

Two physical controllers, long sessions, dense automated bases, full boss and dungeon routes, paid land purchases, alternate native item handlers and save interruptions still need testing in the running game. Original full-screen menus and some world decisions still pause both players. The earlier catalogue lists ten interactions without a dedicated P2 route.

---

# Previous 1.3.4-dev results

**Development build.** Read the [follow-up audit](https://github.com/Knaapman/forager-couch/blob/dev/balance-1.3/docs/AUDIT-1.3.4.md) for additional failure cases. The checks below distinguish controller simulations from Steam gameplay.

The packaged DLL has SHA-256 `010B5DD76B89240B2FC9C4DAAE4FA5132002E63BEBF8CF0EA3981A66DD7A2EAA`. It targets Steam Forager 4.1.9, build 6160665. See [controller guide](START.md), [rebuild instructions](COUCH.md#rebuild) and [rollback](tools/gametest/deploy_test/README.md).

## Steam playtest with virtual controllers

Windows Steam 4.1.9, disposable Classic slot 5, two ViGEm Xbox 360 devices, normal release build. These checks used real game events. Physical controllers have not been tested for this version.

| Test | Result on the first 1.3.4-dev build |
| --- | --- |
| Join and reconnect | Start joined P2. Dropping the virtual device with Build and Skills open returned to solo play. Reconnecting and pressing Start brought P2 back. |
| Animal prompts and mining | P2 saw A near a chicken and collected an egg. The log recorded two chicken actions and one sheep action over the session. Both pick cursors appeared at target bases. P2 felled trees and collected three wood per tested drop. |
| Personal controls | P1 opened Team Skills and consumed one berry during P2 settings. P1 sent the last berry using X. P2 ate it with A in Supplies. A later simultaneous Down consumed one serving per player. |
| Furnace | Both panels opened on the same station. Six wood split 3/3 became 3/1 after P2 crafted one coal through the full-screen Y handoff. A private P2 order then charged two wood. P1 started five bricks with ten stone and five coal. |
| Shared skills | Both menus showed one point at level 2. Early release spent nothing. P2 completed a hold, both menus showed Industry learned and the log recorded a single 1 to 0 point change. The P1 warning during P2 settings overlapped the XP bar, prompting a layout fix. |
| Save | P1 used Save and Exit to Menu. The slot 5 partner profile closed with no pending writes. |

The initial gameplay build had SHA-256 4E1526A9D4AE7DCA4777B246E1A5F15586844665CD58B3989715E88A354C54A8. The follow-up changes add a dark backing inside personal panels and reserve space below XP for the settings warning.

### Reload and follow-up checks

The second build (61C93D2D) reloaded level 2, three hearts, 28.9 energy and seven P2 item shares. Industry appeared learned on both panels. Both wood counts matched the previous session, P1 with eight and P2 with twelve. Both players pressed A on berries at the same time. The log recorded two single debits, from six berries to five to four, and each player gained five energy. P2 placed a furnace for thirteen stone while P1 kept browsing, then crafted coal. P1’s open backpack updated from twenty wood to eighteen with the full cost charged to P2.

The new settings and backpack backgrounds were checked in game. The corrected warning location was tested synthetically at four resolutions and three layouts. The second test also showed that P1 had eggs but none of the foods on the quick list. The final change adds eggs as a fallback to that list for both seats.

### Installed package

The final DLL reloaded the same island, built furnace and P2 profile in Steam. With simultaneous Down, P1 consumed one egg (12 to 11), P2 consumed one berry (3 to 2). After sending the remaining berries and citrus to P1, P2 used two eggs. Another Down left P1’s nine eggs untouched. P1 opened the private furnace and recipe book during P2 settings. Once P2 joined the same furnace, simultaneous A started one coal job, charged two wood (18 to 16) and showed Station busy on P2. The P2 chicken action fired once and the prompt cleared. The session ended via Save and Exit with zero pending partner writes.

During the initial save picker check the older world opened first. It was closed before joining P2. Final byte comparisons found all pre-test save and partner files unchanged. Subsequent sessions used the separate test world. The previous mod was restored and its digest checked before the final upgrade. Steam Cloud settings were unchanged.

**Limits.** The installed build has not been through a full campaign. The current controller, rescue, boss, fast travel, discovery card and friendly-fire edge cases still need physical testing. Some native menus still take both players out of play. A moving actor can leave station range during opening. Move close and use LT + A to target a station near animals. For the bed, Void Portal, signpost, obelisk, locomotive, Sleeping Statue, Blood Altar, Slime Portal, Gem Socket Pillar and minecart, use P1. The catalogue also flags 71 cases for further review, including passive objects.

## 1.3.4-dev regression checks

The synthetic fixtures exercise a blocked furnace, an unlock during browsing, an empty bank near a furnace, two chickens on the same axis, P1 door travel after P2 collection, delayed guest dialogue, simultaneous pet and backpack actions, and boss key and NPC readiness at draw time. They also cover per-player settings input, missing warning frames, nonlethal friendly hits, flank and piercing previews, and timers during held actions.

## Earlier interaction test plan

| Feature | Offline evidence | Live check still needed |
| --- | --- | --- |
| Pick cursor | The marker uses the installed cursor sprite and selection size. Tests verify the resource and herb drawing order, vertical offsets and absence of a duplicate at the end of the frame. Other pick targets use P2’s own draw pass. | Aim at the same rock, moving chicken and tree from both sides. Compare P1 and P2 when drawing behind each character and while switching camera layouts. Check an empty target, both players targeting the same object and native rewards. |
| Animal interaction | A ready chicken, sheep or magic deer can receive a single native action as P2. Simulations reject expired targets, blocked or invisible animals, cooldowns, droid targeting and failed gap checks. Tests cover a 16-pixel collision gap and a moving target. | Check whether the installed A glyph follows the animal, disappears promptly after collection and returns after the cooldown. Press A simultaneously and check for a single set of drops and the expected pickup ownership. |
| Shared pet | The simulated event runs as P2. The first actual pet event wins. A in the other backpack does not block the pet. Cows have no free collection action. | Toggle sit and follow. Test a flock beside a furnace and check LT + A for station selection. Feed and milking require separate item actions. |
| Spirit Forge | Both controllers queue Great Skull, Void Steel and Cosmic Steel using simulated material costs at object 134. Checks reject mismatched IDs and names. | Check recipe unlocks, exact materials and queue results on a real Spirit Forge. Try both pads on the same station. |
| Shrine, slots and Giant Beet | Both owners recheck the shrine timer, price, funds, focus, visibility and obstruction before one simulated event. P2 can confirm Beet dialogue without a quest row. | Confirm each screen opens under the correct controller, release A and check the first choice, coin change, cooldown and interrupted partner panel. Check insufficient funds. |
| Controls and inventory | Mixed navigation and transfer gestures, changed shares, disconnects, expired prompts, deadzones and held actions have regression tests. | Test two physical controllers. Try simultaneous stack transfers, light movement during a B tap, Down after a prompt expires and a door with a partner menu open. |
| HUD | Simulated drawing checks cover the A glyph, empty collections, duplicate prompts, settings warnings, placement vitals, land pins and personal confirmation positions. | Compare shared and both split directions at 16∶9 and 4∶3. Capture a reward, adjacent players, moving animal, station, placement, pins, dialogue and a partner decision. |
| Upgrade | The installer accepts the exact packaged 1.3.1-dev, 1.3.2-dev and 1.3.3-dev DLLs. A fixture verifies upgrade, rollback and repeated use. | The local upgrade from 1.3.3-dev succeeded. Keep the matching rollback file with the installer. |

**Offline results** — 528 groups across 17 suites. Input 19, bags 159, actors 85, view 25, craft 62, trade 13, placement 11, save 29, backup 6, skills 10, XP 16, dig 10, meals 16, combat 25, buffs 15, spawning 8 and installer 19. Separate checks passed for recovery, the controller checker, seven catalogue cases, 16 log reader cases and three package integrity cases. The offline checks do not execute Forager’s animation, reward or save scripts.

## Interaction coverage

The [catalogue audit](tools/catalogue/README.md) read 327 local objects and checked 90 curated rules on build 6160665. Among 156 classified objects, 30 are marked independent, 45 shared, 10 missing and 71 for further verification. Some review entries are passive objects or tool targets.

**Use P1 for now** for the bed, Void Portal, signpost, obelisk, locomotive, Sleeping Statue, Blood Altar, Slime Portal, Gem Socket Pillar and minecart. These have native handlers without a dedicated P2 route. Tool-based actions such as milking require separate checks. The audit never enables handlers automatically.

**Next Steam session** — Back up both profile and save folders. Use an unused Classic test world. Check install, rollback and reinstall. Repeat the scenarios above on simulated controllers in the running game, then try physical pads. Save, reload, reconnect both seats, switch to solo and confirm normal controls. Keep the results separate from the offline checks.

# Earlier 1.3.1-dev test results

Steam Forager 4.1.9 on Windows, build 6160665. The installable DLL has SHA-256 `2AEDFDC8C39237FB51D98650E49F4B09CB4ACD8B1C55C224FCF166A22A8FD0F2`.

## What passed

All **482 simulated groups in 17 offline suites** passed. The Windows installer upgraded the existing 1.3.0-dev polish build. Rollback restored the original DLL byte for byte, and the installer put 1.3.1-dev back. The previous binary stays in the installation kit.

| Area | Evidence from automated tests |
| --- | --- |
| Controller input and spending | Input 18, bags and menus 134, skills 10. Simulated 30, 38, 60 and 120 Hz clocks for one-second confirmations and 1.25-second sigil holds. B tap boundaries, controller reassignment, lost focus and long gaps cancel stale input. |
| Rescue and hazards | Actor 78, combat 25, buffs 15. The guest leave shortcut could not end a rescue. Tests covered disconnects, ice and spike hits, protection, bow changes and Quiver use. |
| HUD and personal menus | View 21, craft and build 58, trade 12, placement 11. Includes paired warnings, overlapping badges, plans across reconnects, price refresh, subtotal estimates and active vault pages. Layout checks use synthetic positions. |
| World state and progression | Saves 29, backups 6, XP 16, digging 10, meals 15, spawns 8 and installer 16. These tests use isolated fixtures. |

## In-game checks on 1.3.1-dev

Windows initially reported no active display path. After the TV connected, the installed build reached the Steam title screen and showed **Couch Co-op Ready**. Two virtual Xbox controllers operated a disposable Classic island. This was a real game process, with simulated controller input. No physical controllers were tested.

| Scenario | What happened |
| --- | --- |
| Join and tap | P2 joined on Start. A 0.51-second stationary B press left the backpack closed. Both 0.15-second taps opened separate backpacks. |
| Two plans | At one furnace P1 pinned two bricks and P2 pinned two cooked meat. The HUD showed four missing stone and two missing meat. Both pins returned after leaving and rejoining. |
| Reconnect while building | Both pinned a furnace needing 13 stone. Disconnecting both virtual devices closed both panels. After reconnect and Start both recipe pins returned. Each Build panel offered Untrack on the furnace. |
| Repeated input | In 136.9 seconds the pads completed 24 cycles of two backpacks, both pairings of Skills and Build, then both furnace books. The full log recorded 50 backpack opens, 52 Build pickers, 50 furnace previews and no logged exceptions. Process checks every five seconds stayed responsive. Private memory during the loop stayed around 317–319 MiB. This short run cannot establish long-term memory stability. |
| Exit | Save and exit returned to the world list with the test island updated. The log showed a clean partner close. We archived the test island without reopening it. All 15 original game files and 72 profile files matched their backup hashes after cleanup. |

The separate extracted package also rebuilt and passed all 482 groups, 16 report tests, three package checks and the partner recovery and controller self-tests. Local rebuilds can have different DLL hashes.

The old P2 pick marker still draws over the character in **1.3.1-dev**, and that build does not provide animal prompts. Both are tracked for the next build. Door transitions, successful purchases, hazards, vault and market screens, physical pads and a full campaign still need in-game checks.

### Next playtest on a separate Classic island

1. Confirm **Couch Co-op Ready** at the title, choose Controller and have P2 join with Start. Tap B on both pads, then sprint with P2 and release B. Only the tap should open P2’s pack.
2. Open the same station on both pads, pin different recipes, leave and rejoin. Check both pins and the combined list. Repeat after changing rooms. Return to the title and reload to check that the goals clear.
3. Try buying the same island simultaneously. Check for one payment, correct prices, warning placement and an unchanged wallet after cancelling. Repeat with a shared skill point. Try an entrance and exit with each controller.
4. Trigger a rescue in both directions. During each rescue try the guest leave shortcut, interrupt a hold and disconnect briefly. Check the original countdown and continue with a fresh A press. Let the timer expire on a separate run and check native defeat and reload.
5. Check vault locations, market costs and actual transfers in the native screen. Compare frozen hits, electric spikes, bow upgrades, sigil use and boss encounters. Check both layouts during dialogue and item rewards.
6. Keep both players gathering and switching panels during a longer session, then save and reload. Check health, inventory shares, unlocks and controller assignment.

# Earlier 1.3.0-dev test results

Steam Forager 4.1.9 on Windows, build 6160665. Two sets of tests ran in one game process at a time. We used Windows virtual controllers on the installed build and simulated input on a separate instrumented build. Physical controllers and the full campaign remain untested. See the [settings](BALANCE.md) and [build instructions](COUCH.md#rebuild).

## Shared-screen polish

We launched Steam with the packaged 1.3.0-dev DLL, SHA-256 `4AFC6E7C8B45AB57631845ED0350CB4B0AFEA6BF1100433B654FBEC9EAD34108`. The inputs came from two virtual Xbox controllers. The game used its regular Steam and save paths, with a separate Classic test island.

| Check | In-game observation |
| --- | --- |
| Startup | The main menu displayed Couch Co-op Ready alongside the game's Workshop count of zero. P2 joined on Start. The combat page let us change an existing 18-second rescue setting to 12 seconds without changing damage, XP or camera settings. |
| Two private menus | Both pads tapped B together and opened independent packs. Both opened the same furnace with LT+A. Each showed seven quick recipes and nine in the book. Both had the Industry unlock hint for locked recipes. |
| Planning together | P1 pinned two steel and followed the gold ingot ingredient. P2 pinned two glass and saw the combined list with four iron ingots, four gold ingots, eight coal and four sand. |
| Crafting during play | P1 gathered three wood while P2's furnace remained open. P2 started one coal as P1 opened Build. The log showed a single debit of two wood, from three to one. |
| Reviewing land | With zero coins P1 reviewed a 30-coin lot while P2 cut a tree, gained two wood and grew shared XP from 21 to 24. P2 then reviewed a 60-coin lot while P1 viewed Industry. Both purchases stayed blocked. |
| Shared progression | P2 finished a tree, taking level 1 at 78/80 to level 2 at 2/92. P1 held A for 0.69 seconds. P2 saw a warning and the point remained. P2 then held A for 1.26 seconds. Both saw Industry learned. The game logged one point spent and one successful unlock. |
| Save and reload | After Save and Exit, we loaded the test island and rejoined. Both skill panels still showed Industry, no available points and one of 64 learned. The wood count stayed at 17 with three for P1 and 14 for P2. |
| Native menu handoff | First P1, then P2, held Y to take the native inventory. After each exit the log and display showed the other player's private backpack reopening. |
| Reconnect and build | When the virtual pad test process expired, P2 left. After reconnecting both virtual devices, Start on P2 rejoined. P2 then placed a furnace for 13 stone while P1 kept Team Skills open. Stock went from 16 to three. Both furnaces now offered nine recipes. |
| Concurrent jobs | Both pressed A on the same frame at distinct furnaces. P1 started gold and P2 started iron. Each spent two of the correct ore and one coal. Coal went from 24 to 23 to 22. We collected both ingots and saw one of each in inventory. |
| Tool direction | Frame captures on the same tile showed P2 striking left and right when the right stick changed direction. |

We archived the disposable island outside the save directory. All 15 original game data files matched their backup hashes. In the regular co-op profile, 71 files were unchanged. Only the combat preferences changed, from 18 seconds to 12 for either rescue.

An earlier cue build also showed both target markers together and the installed A glyph at a P2-only furnace target. We checked P2's cue placement in side-by-side and top-and-bottom views.

### Rescue and meals in an instrumented Steam session

We used a private test build to deliver a lethal hit or set P1 to the native zero-health boundary on a disposable Classic island. Two virtual Xbox controllers drove the actual menus and revives. These diagnostics are excluded from the packaged DLL.

| Scenario | In-game observation |
| --- | --- |
| Release and retry | Releasing A partway cleared the progress. The original 60-step timer took about 19.6 seconds to expire on this machine. We changed both holds and rescue windows to use elapsed active time. |
| Rescue in either direction | With the revised clock, a 1.76-second A press by the nearby survivor completed the 1.5-second hold in both directions. Each returned with two of three hearts. Neither opened the nearby furnace. |
| Timeout or both down | The game log measured 12.031 seconds for P1 and 12.016 seconds for P2 from the down event to the native death check. Both led to Game Over. Simultaneous zero health went directly to Game Over in the first test build. |
| Classic reload | We reproduced a zero-heart P2 join after Game Over. After the fix, we let P2 time out again, reloaded the island, and pressed Start. Both had one heart, with no rescue pending. |
| Independent meals | At full energy a berry could not help a player missing hearts. We split two berries and swung both tools. With 71.3 energy on each player, P1 pressed Down and reached 72 while P2 stayed at 71.3. P2 then pressed Down and reached 72. Both berries were gone and both heart counts stayed at one. |

### What still needs a couch test

Use physical pads to check reconnection, vibration, aim, menu readability and the short B tap. Real controller disconnects during rescue, door and return routes, a successful land purchase, vault and market previews, laser collisions and an entire campaign are outside this run. The native inventory and some shared actions can still pause the party. Timed potions remain limited to P1. A native autosave during P1's rescue can capture the temporary one heart.

### Offline checks for this build

All **467 groups in 17 suites** passed. Input 18, backpack and menus 131, actor 73, camera 19, crafting 57, trade previews 9, placement 11, saving 29, backup 6, skills 10, XP 16, digging 10, meals 15, combat 25, timed potions 15, spawn scheduler 8 and installer 15. The recovery and controller self-tests and 16 report reader tests passed separately. The offline checks include both travel initiators, stale prices and blocked paths. Use `tools\gametest\offline.ps1` from the extracted package to repeat them.

## Previous recipe book and building cost build

The installed DLL has SHA-256 `6827B5EAA1252F02516C61A4FD73FD097296727CB0807141AD21CFF526C0FA57`. We ran it through Steam using two virtual Xbox controllers on a disposable Classic island. This is the packaged mod without test input files or game commands.

| Check | Observed in the game |
| --- | --- |
| Two players at one furnace | Both regular panels showed seven recipes and a material warning. Start opened nine verified recipes for each player. P1 viewed two locked glass batches and P2 viewed two locked steel batches. They could pin both. A and a held Y in the book left both panels open with 24 coal still in stock. |
| Different panels | P1 planned two coal while P2 inspected a furnace costing 13 stone and a forge costing four iron ingots and four bricks. P2 tracked the forge alongside steel. After closing, both goals rotated on P2’s side. |
| Gathering and spending | P2 chopped two trees. P1’s list went from missing four wood to missing two, then showed four of four wood and materials ready while P2 was still playing. A in the book made no order. Back at the original quantity of one, A spent exactly two wood and started one coal. The pinned quantity of two showed a shortage of two wood again. |
| Running job and exit | P1 viewed the book during crafting, unpinned and returned after completion. Stock reached 25 coal. P2 left and the test slot closed with no pending partner writes. The test island was archived. All 15 existing game files and 72 profile files in the active profile backup matched their pre-test hashes. |

The live check covered this furnace and early building list. Other stations, storage, recipe unlock changes and unusual screen sizes have simulated coverage only for this feature. We have not tried this version with physical controllers.

## Earlier personal menus and controller update

The previous DLL had SHA-256 `4FB4A333904BE0C4CD72D18536ED690A3F1C3B67C13589B6AADC8D3C55146CD1`. The checks below used one disposable Classic island. This release has no simulated input files or test commands.

| Where | What happened |
| --- | --- |
| Installed DLL, two Windows virtual Xbox controllers | Launched through Steam and reached the menu with controllers alone. Reopened the island, restored P2's inventory and joined with Start. P1 walked and used a tool with P2's land picker open. Both players viewed the same furnace independently. P1 could view Team Skills while P2 browsed recipes. Pressing Down on both controllers produced two separate meal notices. Saved and exited cleanly. |
| Controller order | An earlier build with four XInput devices needed a mouse click at the opening picker. In the revised build each virtual controller could start a separate launch without a mouse. The log confirmed a manual P1 switch at the title screen. The exact initial slot reassignment was observed only in simulation. |
| Earlier candidate, virtual controllers | P2 landed a hit with P1's pack open. Split six berries evenly. Both pressed Down, leaving four. Removed the virtual P2 device and joined again after reconnecting it. |
| Instrumented version, simulated reports | Held Down separately for each player. Each eligible press consumed one berry and restored five energy only to its owner. Pressing together used two berries. The party reloaded in its previous positions with the expected energy and food. |
| Independent panels | Both players browsed different skills. P2 moved with P1's pack open. P1 used A on a furnace without paying for the highlighted recipe. P2 moved and collected an item while P1 previewed 24 coal from 48 wood. Confirming once spent the 48 wood. A short Y press stayed local. A fresh hold opened the full menu, and P2's land panel resumed after closing it. No land or skill purchase was tested on this island. |
| Rewards and tools | Captured P2 targeting and swinging in opposite directions. A test chest by a running furnace showed the Shield card with its text clear. Down and Left did nothing underneath it. P2 dismissed it with A. A new buff card also hid the overlay. Other dialogue, seed messages and every possible travel screen have not all been checked live. |

### Earlier installed build with two virtual Xbox 360 controllers

The packaged DLL had SHA-256 `561D3EC25E393A5E030EA02D9AC0AC4A00D6E9259BB7B4E37762E6167A49BD24`. We launched through Steam, chose Controller and created a disposable Classic island with cheats off.

- Start on controller 2 joined the second player. Disconnecting the second Windows device left P1 in control. Reconnecting and pressing Start brought P2 back. Walking apart switched to two cameras.
- P2 felled a tree while P1 browsed a personal backpack. P1 finished mining ore while P2 viewed a berry card. We split four berries evenly. P2 ate one and P1 ate one, leaving one each. Both players independently browsed the shared skill tree. P2 could review land while P1 played. There were no coins or skill points for a purchase.
- Two Normal harvest intervals passed 9/9 and 10/10 XP. Two +80% intervals passed 4/8 and 5/9. A solo rock passed 5/5. These intervals were short and involved different starting resources.
- The world reloaded with P1 holding three wood and P2 holding seven. With 12 stone, the two players confirmed furnaces on different tiles in the same step. One was built and two stone remained. P2 spent ten wood on five coal. We saved with all five in progress. After reload, P2 monitored the furnace while P1 chopped a tree. P2 collected four coal and then the fifth. The final save contained one idle furnace and five coal.

## Earlier instrumented build with simulated input

| Check | Result and limits |
| --- | --- |
| Mining rods | Before the fix, six identified kills on the +80% setting passed 8 of 15 base XP. After the fix, two groups of five trees per mode passed 23/23 solo, 23/23 together on Normal and 24/24 together at +80%. Each destruction matched a lethal hit one step earlier. We excluded one extra tree. We increased rod power and shortened the cooldown to check attribution. These are per-resource checks, not production rates. |
| Manual XP | Five groups of nine single-point test awards plus five nine-point awards moved the team total by 50 at +80%. A pickaxe tree passed 2 of 4 and carried the fraction. Interleaving nine test points with rod kills passed another 5 and left that carry intact. |
| Furnaces | Two simultaneous queues, competing for one station, cancelling, disconnecting and racing on the last affordable stack accounted for 18 wood and 9 coal. A remaining open preview required closing before the next test. The island reloaded with two furnaces and nine coal. The final stack came from the backpack. Vault contention is unverified. |
| Slime King | Starter pickaxes took 1 HP per hit from either seat on Original. Balanced applied 2/3 HP on qualifying team hits from both seats. Challenging applied 4/7 before P1 fell. These were short samples, with periodic healing. We saw P1 rescue P2, then a later wipe showed four attempts left. |
| Boss finish | In a second attempt we raised attack speed and damage and used periodic healing. P2 landed the last hit. One Slime King XP award, Slime Regicide, one Legendary Gem and four chests followed. After restoring attack settings, saving and reloading, both players were present with team level 8, seven skill points, one gem and all four chests. This checks reward handling. The boosted fight says little about difficulty. |
| Timed potions | P1 consumed one Ana's Delight per use. The effect appeared after the card and the second drink refreshed the timer. The revised delayed observer has offline coverage only. P2 timed potions remain unsupported. |

A separate disposable copy of a level-65 island from 4.1.6 produced a missing-content warning. All five factories advanced during the mixed solo, nearby and split-screen session. The three electronics, two plastic and one fiberglass added to vaults agreed with the decrease in queued jobs. This does not establish exact throughput per mode. Older saves can trigger Steam achievement unlocks on the active account. Use a fresh world when testing with another profile.

## Offline checks for this build

The 16 offline suites passed **423 simulated groups**. Input 16, backpack and menus 128, actor 63, camera 18, crafting 50, placement 11, saving 23, backup 4, skills 10, XP 16, digging 10, meals 14, combat 25, timed potions 15, spawn scheduler 8 and installer 12. The partner recovery self-test and 16 report reader tests passed separately.

The combat tests exercise the production event handler with a mock game, including a simulated exception, a replaced target and an immune phase. One group varies attack speeds, attack powers and the modifier across 1,296 combinations. This checks the arithmetic with direct damage and no game bonuses. The potion and spawn fixtures use invented data. The installer uses temporary files and fixture hashes.

# Forager Couch 1.2.0 test results

Steam Forager 4.1.9 on Windows, build 6160665. One game process, English, 1280 Ã— 720, a disposable Classic island and **two virtual Xbox 360 controllers** through Windows XInput. No physical controllers or full campaign were tested. These runs test specific mechanics. They do not measure boss difficulty.

## Installed Windows builds

We launched through Steam and chose Controller. For the combat checks we used an island prepared with sigils, levels and gear. Damage, death and rescue ran normally without the diagnostic healing or attack overrides.

| Check | Observed result |
| --- | --- |
| First 1.2 candidate | Releasing A early left the sigils intact. P1 held A on a Skull Sigil, the count fell from two to one and Skeleton King appeared. |
| Rescue in both directions | P2 regrouped with LT + B and held A to revive P1. A boomerang took P2 from three hearts to zero. P1 stood close and revived P2. The next wipe left four attempts. |
| Revised HUD | We replaced the overlapping prompts with one instruction and progress bars. The final DLL loaded the same boss again. P2 joined on Start. The countdown stayed below the fight. A boomerang took P2 down during the rescue. Forager showed three attempts left. |
| Rejoin after a wipe | P2 loaded with no hearts and revived beside P1. P1 then fell. Holding A on pad 2 brought P1 back. We saw both rescues again in a subsequent fight. |
| Second summon during combat | Both players inspected Slime Sigils and pressed A with Skeleton King present. Both cards showed **Boss already here**. There was no second activation. Forager announced the boss would despawn after the last failed attempt. |
| Summoning after despawn | Ordinary enemies stayed near the spawn area. After moving out of danger and reviving P2, P2 held A on a Slime Sigil. The count went from two to one. Slime King spawned. The final DLL logged three hits by P2, from 1,498 HP to 1,495. The team fell and the game showed four attempts left. |

We did not defeat Skeleton King or Slime King on the release build. If P2 reloads down, move P1 to a safer area before P2 joins and stand together to revive.

## Live diagnostic encounters

We used separate, instrumented builds of the mod in the Steam game. We positioned players near targets and prepared keys, gear, skills and materials as needed. For the three dungeon victories we used frequent health refills, an attack speed override and a damage bonus. Those commands and overrides are excluded from the release. The game ran the boss fights, hit events, gates, chests and return trips.

| Encounter | What happened |
| --- | --- |
| Slime King | P2 released A early without spending a sigil. A full hold spent one Slime Sigil and created a 1,500 HP boss. P2 landed a Meteor hit. |
| Crystal Cave | P2 thawed the boss key with two Meteor hits, taking ice from 180 to 90 to zero. P2 tapped A twice to take the key. It followed P1 to the gate. An ice bolt cost P2 one heart. P2 finished the 500 HP Ice Wizard with a sword and opened the Frozen Seal chest. P1 advanced the reward in that build. |
| Ancient Tomb | P2 took the key, P1 approached the gate and both entered. P2 defeated the 300 HP Thunder Elemental with a sword. After the reward input change P2 opened the chest and used separate A presses for the Ancient Seal and Spirit Orb. Both players returned to the island. |
| Fire Temple | P2 picked up red and white keys. The gate used the white key and left the red key following P1. Both players fought the 700 HP Great Demon. One P2 swing hit the boss and a minion. P2 opened the chest. P1 advanced the Fire Seal and P2 advanced the Spirit Orb. |
| Skull Maze | P2 saw the blue chest confirmation. We did not claim this prize. |
| Galaxy rooms | After direct placement in each of the four rooms, P2 confirmed the exit with A twice. This checks return trips only. |
| Save and reload | After the Ancient Tomb and Fire Temple runs we saved and reloaded. Two Spirit Orbs, five unspent skill points, level eight, 19 coins and P2â€™s item shares persisted. |

The full route through each dungeon, the four tower entry puzzles, the Void, live Beet and Toxic Sigil fights and every projectile or rod interaction still need playtesting. A prepared world can unlock Steam achievements. Keep that in mind when choosing a test account.

## Offline checks

With the [build prerequisites](COUCH.md#rebuild), run these from the package root.

    powershell.exe -NoProfile -File tools\gametest\offline.ps1
    powershell.exe -NoProfile -File tools\gametest\couch_save_test\Recover.ps1 -SelfTest

All **338 groups in 13 suites** passed. Input 12, backpack and menus 123, actor 57, camera 16, crafting 35, placement 11, saving 22, backup 4, skills 10, XP 13, digging 10, meals 13 and deployment 12. The separate recovery self-test passed. Tests include all four supported sigils, release and interruption, changing stock, both players choosing the same item, active bosses, both travel states, reward input, key ownership, rescue timing and disconnects. These checks use simulated fixtures.

Previous live reports cover [backpacks, rods and crafting in 1.1.0](https://github.com/Knaapman/forager-couch/blob/v1.1.0/TESTS.md), [simultaneous meals and camera changes in 1.0.0](https://github.com/Knaapman/forager-couch/blob/v1.0.0/TESTS.md), [land purchases, skill purchases and XP in 0.8.0](https://github.com/Knaapman/forager-couch/blob/v0.8.0/TESTS.md) and [building in 0.7.0](https://github.com/Knaapman/forager-couch/blob/v0.7.0/TESTS.md).

## What stays shared

- Each player can use a personal panel while the other plays. Hunger and enemies stay active. Full menus, reward screens, dialogue and the original skill tree can pause play or move the camera. Both characters travel in the same room.
- P1 approaches the gate with the key and handles unusual transitions, the original toolbar and some special tools, potions and interactions. Some P2 effects differ from P1â€™s.
- Item shares divide one stock. A station handles one active job. Stay in reach with the panel open for a follow-up batch.
- Back up the world and partner profile together. The P2 record is local. Power loss, recovery across PCs, other mods and long campaigns remain unverified. When reporting issues include the Steam build, controller models, resolution, steps and which player opened the menu. Keep personal files and account information private.
