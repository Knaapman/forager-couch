# Camera and HUD simulation

Run these commands from the source tree on Windows with the Visual Studio x86 C++ build tools installed.

```cmd
tools\gametest\couch_view_test\run.cmd
tools\gametest\couch_view_test\hud.cmd
tools\gametest\couch_view_test\motion.cmd
```

The first command exercises the original two-player camera and the party camera against synthetic actors, room cameras and controls. It checks separation and reunion, screen direction, crossing paths, viewport coverage, culling, sparse rosters, placement previews, island pins and restoration when a camera becomes unavailable.

The second command sends the production HUD through a simulated GameMaker draw API. It checks independent menu coordinates and labels, fractional hearts, shared warnings, skill progression and rescues. The final executable uses the existing couch_bag_test doubles to exercise actual travel and station holds in several rosters, including P1 with only P3 or P4 present.

The third command checks the layout solver in isolation. It covers sparse rosters, diagonal departures, paired groups, changes of partner, short detours, crossings at 30 to 144 Hz, available screen space and returning from a full-screen menu.

## Inspect the camera path

After running the first command, use the following command in Command Prompt to export the 16-second synthetic family route.

    tools\gametest\couch_view_test\build\party.exe --replay > camera.jsonl

Each of the 960 lines is one frame at 60 Hz. The three arrays are the four pairs of world positions in seat order, the camera crops, and the optional P3 menu bounds. Each crop gives the seat bitmask, viewport x, y, width and height in 1280 x 720 GUI pixels, the same four values in world coordinates and the left and top divider opacities. Menu bounds are left, top, right and bottom. An opening card can start partially outside the display.

The northern pair separates first. P2 goes east, then P4 leaves the southern pair. P3 checks a backpack and the groups reunite in stages. The normal test command checks this route without writing a trace.

These tests do not start Steam or Forager, use game assets or read any save. Frame timing, actual game camera availability, text readability on a TV/monitor, and physical controllers still require a live playtest.
