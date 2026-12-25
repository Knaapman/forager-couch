# Camera and HUD simulation

The camera suite checks small direction arrows, colored pings and boss cues against the usable part of each pane. It exercises fixed seats through crossings, disconnects and lost cameras, as well as automatic split and reunion. The HUD cases cover all 24 corner assignments, 256 combinations of personal menu sizes and a panel reset during a rescue. Simulated native Vault, Market, Trader, Socket and Feats screens should draw without additional co-op cards.

Run these commands from the source tree on Windows with the Visual Studio x86 C++ build tools installed.

```cmd
tools\gametest\couch_view_test\run.cmd
tools\gametest\couch_view_test\hud.cmd
tools\gametest\couch_view_test\motion.cmd
```

The first command exercises the original two-player camera and the party camera against synthetic actors, room cameras and controls. It checks separation and reunion, screen direction, crossing paths, viewport coverage, culling, sparse rosters, placement previews, island pins and restoration when a camera becomes unavailable.

Indoors, the native camera still sets the movement boundary. Tests approach all four edges with each guest across the eleven supported rooms. They check that the arrow toward P1 disappears at rest and stays out of the way during native menus, interactions, combat and rescues.

The second command sends the production HUD through a simulated GameMaker draw API. It checks independent menu coordinates and labels, fractional hearts, shared warnings, skill progression and rescues. The final executable uses the existing couch_bag_test doubles to exercise actual travel and station holds in several rosters, including P1 with only P3 or P4 present. It also sends raw Y presses to the P3 and P4 panel dispatcher. Backpacks, skills, build, land and trade previews must stay private even if a test skips the normal controller filter.

The third command checks the layout solver in isolation. It covers sparse rosters, diagonal departures, paired groups, changes of partner, short detours, crossings at 30 to 144 Hz, available screen space and returning from a full-screen menu.

## Repeat the route suite

The first command also runs the longer scenario sweep. To rerun it without compiling, use the following command.

    tools\gametest\couch_view_test\build\party.exe --routes

It reports the route and tick on failure. The seven sampled party configurations include P1 and any non-empty subset of P2, P3 and P4. The display cases are 1024 × 768 at 30 Hz, 1280 × 720 and 1365 × 767 at 60 Hz, 1920 × 1080 at 60 Hz with a taller base camera, and 2560 × 1080 at 120 Hz. The mixed routes repeat from fixed seeds. Alpha 5 adds 480 partial reunions and checks which camera owns each interaction prompt while the divider closes. See [the controller replay](../../../TESTS.md#alpha-5-controller-and-camera-replay) and [the earlier route matrix](../../../TESTS.md#alpha-4-movement-and-split-screen-tests) for coverage and limits.

## Inspect the camera paths

After running the first command, use the following commands in Command Prompt to export either 16-second synthetic family route.

    tools\gametest\couch_view_test\build\party.exe --replay > camera.jsonl
    tools\gametest\couch_view_test\build\party.exe --wander > wander.jsonl

Each of the 960 lines is one frame at 60 Hz. The three arrays are the four pairs of world positions in seat order, the camera crops, and the optional P3 menu bounds. Each crop gives the seat bitmask, viewport x, y, width and height in 1280 x 720 GUI pixels, the same four values in world coordinates and the left and top divider opacities. Menu bounds are left, top, right and bottom. An opening card can start partially outside the display.

In the first replay the northern pair separates first. P2 goes east, then P4 leaves the southern pair. P3 checks a backpack and the groups reunite in stages. In the second replay, P4 heads east and P3 checks a backpack at home. P2 heads east as well, gets a temporary camera and catches up with P4. The two pairs reunite. The normal test command checks both without writing traces.

These tests do not start Steam or Forager, use game assets or read any save. Frame timing, actual game camera availability, text readability on a TV/monitor, and physical controllers still require a live playtest.
