# Forager Couch • Alpha 14 phone host

1. In a co-op world, use **Player 2’s controller**. Hold **Select (View) + Start** for **3 seconds**.
2. Press **A** to start sharing. Press **Y** for the optional Android app download. You can also pair directly in a phone browser.
3. Connect the phone to the same home network. Choose its player number and scan the temporary pairing code, or open the displayed address and enter the six-digit code.
4. Repeat for each phone. Players without phones keep their TV controls.

The optional PC screen is **Forager Couch · Pair phones**. Find the card matching the player's number and colour. Choose **View only** or **Use & craft**, then **Pair**. Each invitation expires after two minutes or one use. Selecting another player replaces the active invitation. **Cancel code** withdraws an invitation. **Unpair** releases an occupied seat immediately. The Android app button shows a separate download code if the build includes `dist/CouchCompanion.apk`. Connection help explains the current host and game status.

**Live actions spend real shared supplies.** Pair only trusted players. Change permission on the TV or PC at any time after pairing. New PC invitations start in **View only**. Selecting **Use & craft** on the PC prompts for confirmation. Each choice applies only to that pairing. After an interrupted phone action, check the game before issuing another command. The first command might already have succeeded.

## Standalone host for development

Use Node.js 22 from the companion directory. Alpha 14 only exports to a session started from Phones. Standalone live commands below are for synthetic exporters or compatible earlier development builds. The bundled launcher handles startup for regular play. All server imports are local files or standard Node modules. The host does not start Forager, install a mod, change the firewall or create a background service. An optional `--open` switch opens the local pairing page on Windows.

| Command | Result |
| --- | --- |
| `node server/start.mjs` | PC-only demo, in memory |
| `node server/start.mjs --lan` | Shared demo on the PC and one private IPv4 interface |
| `node server/start.mjs --lan --live` | Read-only native menus and dashboard with a compatible game exporter |
| `node server/start.mjs --lan --live --actions` | Opt into real item use and crafting on compatible builds |
| `node --test server/server.test.mjs` | Loopback tests with simulated seats and temporary native fixtures |

Open **http://127.0.0.1:4173/host** on the PC.

The PC-only mode offers **Open on this PC** for testing. Choose a different port with `--port 4180`. Use `--lan --address 192.168.1.25` with the PC's own private IPv4 address if multiple adapters exist. Stop with Ctrl+C. Local HTTP is unencrypted. Use a trusted home network only. Do not expose the port to the internet.

## Embedded launcher

The launcher uses `--lan --live --parent PID` with optional `--actions`. The host accepts an Alpha 14 snapshot only when its producerPid matches this game process, panels equals 1 and worldSession is a 32-character lowercase hexadecimal string. The PID stays on the PC. A spending invitation requires a joined player. The host checks both the player generation and the world even if a phone redeems its code between two game updates. The launcher can open the pairing page at `http://127.0.0.1:PORT/host` using the port in the ready URL. The host stops on stdin EOF, parent process exit or **Stop sharing** on the PC. Stopping phone sharing leaves the game running.

The game sends one line at a time through the private parent pipe. N is a player number from 1 to 4. P is 0 for view only or 1 for use and craft.

| Command | Result |
| --- | --- |
| `PAIR N P` | Issues a code with this permission. Plain `PAIR N` uses the launch default. |
| `ACCESS N P` | Changes permission for a paired phone only. |
| `CANCEL N` | Cancels an invitation without disconnecting an already paired phone. |
| `REVOKE N` | Disconnects the phone and cancels any invitation for this player. |
| `INSTALL` | Returns `INSTALL QR` with the Android download code, or a dash if the APK is absent. |

A successful startup emits `READY <phoneUrl>`. Setup failures emit `ERROR <reason>`. The host reports `STATUS SSSS N CODE SECONDS QR` followed by `PERMS PPPP` after startup, changes, pairing commands and once per second. Each status digit is 0 for free, 1 for online or 2 for away. Each permission bit describes the paired or invited seat. An inactive invitation has N=0, CODE=000000, SECONDS=0 and QR=-. An active QR uses 1089 row-major bits for a 33 × 33 symbol, where 1 is dark. Leave four modules of white space around it. Treat these lines as private pairing material.

The PC page matches each player’s colour on the TV. Recent panel activity is shown for about two seconds. The phone snapshot passes through recipe work fields and includes at most 128 jobs belonging to the paired seat. Inactive phones remain paired for 15 minutes. A player can resume on the same connection or explicitly unpair and request a new code.

## Host modes

**Demo** loads `public/demo.js` once per host. All paired phones share a simulated party. The server supplies the player number from the session. A client's body cannot switch the acting player. A two-second gap in phone requests calls `release(seat)`. The next request resumes on the dashboard. Fifteen minutes of inactivity expires the token. These behaviours represent simulated TV handoff.

**Live** refreshes `%LOCALAPPDATA%\ForagerCouch\Companion\enabled.flag` about once a second. Normal shutdown removes its own heartbeat. The exporter should ignore heartbeats older than five seconds after an abrupt exit. The host reads `state.json` in the same directory every 300 ms. It discards missing, malformed, incompatible, oversized or two-second-old snapshots. When the paired seat is absent, it returns an empty waiting state. If a previously bound player's generation changes, the phone must pair again. Team requests are shared. Vault, market and land rows are filtered to the paired seat. Controller input and the TV display remain under the game's control.

Only one live host should use a given export directory. If the previous host closed unexpectedly, wait five seconds before restarting. A host whose heartbeat has been replaced stops processing exports and leaves its successor's files alone. World changes and controller reassignment retire old pairings and invitations. A temporary missing export preserves the pairing while withholding frames and actions. On recovery the host checks the same world and player generation before resuming.

## Interface

| Route | Request | Result |
| --- | --- | --- |
| POST /api/pair | JSON with `code` or `token` from the fragment | Session token and seat |
| GET /api/state | Bearer token | Seat snapshot |
| GET /api/panel?page=0&item=54 | Bearer token | Full rendered panel PNG or HTTP 204 while unavailable |
| POST /api/action | Bearer token and JSON containing `type`, `revision` and action fields | `ok`, `message`, authoritative `state` |
| POST /api/unpair | Bearer token | Revokes session |

Expired or revoked sessions get HTTP 401. Host controls under /host require loopback. A phone polls while foregrounded and sends the session token in the Authorization header. An authenticated fetch can display a PNG with a temporary object URL. Responses use `Cache-Control: no-store`.

## Live menus

Use a zero-based `page` (0–255, 15 slots each). The paired session always determines the player. A foreground client polls while the view is open and discards the view when it stops.

| Optional menu | Panel | item selection |
| --- | --- | --- |
| 0 or omitted | Backpack | Numeric item ID from `item-N`, or −1 for first |
| 1 through 6 | Craft, Build, Skills, Gear, Feats, Team | Zero-based row or −1 for first |
| 7 | Goals | Row or −1, with optional goals list |
| 8 through 13 | More, Settings, Requests, Vault, Market, Land | Row or −1 for first |

The item ID or row must be 0–65535 or −1. Only menu 7 permits a `goals` query, for example `goals=1:2,5:4`. Send at most 15 unique numeric item IDs in ascending order with required counts from 1 to 99999999. Omit the query if this page has no goals.

The host atomically replaces `panel-N.req` for seat N. The backpack uses four space-separated ASCII values `1 GENERATION PAGE ITEM`. Other menus use `2 GENERATION PAGE ITEM MENU`, with one space and the optional goals string appended for a nonempty goals list. When actions are on and the phone has decoded a Craft picture, its next request can include `shown=STATION`. If the seat and station match this page, the host uses `3 GENERATION PAGE ITEM 1 STATION`. This only controls the compact TV hint for that station. The native producer reads this heartbeat and can atomically publish `panel-N.rgba`. The 32-byte little-endian header holds eight 32-bit words in order — magic `0x50434F55`, generation, page, signed item, width 900, height 400, seat and menu tag. The tag is `1 + menu`. For nonempty goals, add `256 * (crc32(ASCII goals) % 16777216)`. Exactly 900 × 400 × 4 bytes follow, in top-to-bottom RGBA8 rows. Only the complete matching panel is relayed. Neither the published directory nor the raw files are web routes.

Malformed selections return HTTP 400. An absent, blocked or stale seat, unavailable selection, inactive exporter, expired frame, in-progress render or header mismatch returns HTTP 204. No frame from before the pairing or older than two seconds is served. At most one image is encoded per seat at once. The server verifies the session again after encoding and removes both temporary files on release, normal shutdown or about three seconds after the last valid panel request for that seat. Polling the dashboard alone keeps the pairing alive without retaining a panel. The native producer must expire stale requests independently, including after an unclean shutdown.

## Live action permissions

Only the PC or game can grant access. The phone cannot change the permission attached to a pairing code. Explicit invite permissions override the launch default. Gameplay also requires the native snapshot's `actions: 1` capability. The browser receives a Boolean `state.actions`. Each command targets only the paired player. Send exactly six JSON fields to POST /api/action.

```json
{"type":"use","id":"item-54","revision":123456,"quantity":1,"expected":3,"requestId":"b420fba19cf642f8be50d27f960b4113"}
```

Generate a fresh 16-byte request ID with `crypto.getRandomValues` for each deliberate action. Encode it as 32 lowercase hexadecimal characters. For `use`, expected is the positive stack count and the current item must have useKind 1, 2 or 3. For `craft`, expected is the positive station ID at `recipe.stations[state.seat]`. Remembered or unavailable recipes cannot be requested. The host checks both the displayed revision from the last 1.8 seconds and the current native snapshot. A blocked or downed player cannot act. One action may be pending per seat with a 400 ms minimum interval between submissions. Duplicate IDs are rejected for three minutes.

For seat N the host atomically publishes `action-N.req` as `1 GENERATION REVISION REQUESTID TYPE ITEM EXPECTED OWNER`. Type 1 uses one item and 2 crafts one recipe. OWNER matches the UUID in enabled.flag. The native game independently checks freshness, ownership, player generation, current conditions and shared resources before executing. It replies through `action-N.ack` as `1 GENERATION REQUESTID STATUS MESSAGE` with status 1 for success or 0 for rejection and a single-line UTF-8 message. The host accepts only the matching reply, waits up to 3.3 seconds and never automatically resubmits. Requests are withdrawn on timeout, unpair or shutdown. An already executed action cannot be undone by unpairing. Allow at least 4.8 seconds for a browser request and show an uncertain result on connection loss.
