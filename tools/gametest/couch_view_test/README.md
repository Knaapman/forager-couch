# Camera and HUD simulation

Run these commands from the source tree on Windows with the Visual Studio x86 C++ build tools installed.

```cmd
tools\gametest\couch_view_test\run.cmd
tools\gametest\couch_view_test\hud.cmd
```

The first command exercises the original two-player camera and the party camera against synthetic actors, room cameras and controls. It checks separation and reunion, screen direction, crossing paths, viewport coverage, culling, sparse rosters, placement previews, island pins and restoration when a camera becomes unavailable.

The second command sends the production HUD through a simulated GameMaker draw API. It checks independent menu coordinates and labels, fractional hearts, shared warnings, skill progression and rescues. The final executable uses the existing couch_bag_test doubles to exercise actual travel and station holds in several rosters, including P1 with only P3 or P4 present.

These tests do not start Steam or Forager, use game assets or read any save. Frame timing, actual game camera availability, text readability on a TV/monitor, and physical controllers still require a live playtest.
