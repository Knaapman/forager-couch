# Silent controller and camera replay

Run **run.cmd** on Windows with the MSVC x86 Build Tools, a Windows SDK and an available audio output. This optional diagnostic needs a logged-in Windows session. It creates a new folder under **build** each time. It does not install the mod, launch Steam, open Forager, read saves, send input or record the screen.

The launcher creates a separate, inactive Windows desktop. A worker there verifies that its own nonpersistent audio session is muted before starting it and submits only silence. It creates a never-shown window and reads back its own Direct3D software render target. It samples the active foreground process while the worker runs. Changing apps manually during the check can make the focus check fail with exit code 4. The worker log records the simulation result separately.

## What runs

1. **route.h** writes the scripted stick and Start inputs to **drive.txt**. The first ten ticks are neutral.
2. **input.cpp** feeds fake XInput reports through the mod’s controller routing logic, using a simulated clock. **pads.txt** records the axes and button edges for each seat.
3. **actors.cpp** passes those reports into the mod’s guest movement and join logic with simulated world calls. P1 stays stationary. **actors.txt** records positions and membership.
4. **probe.cpp** replays those positions through the mod’s camera and HUD checks. **views.csv** contains the seat masks for each pane. **motion.csv** records projected positions on a 1280 × 720 display. Each bit in a mask represents one player, starting with P1 in the lowest bit.
5. The **proof-*.png** files are diagnostic diagrams read back from the hidden render target. They show where the camera placed each player. They contain no Forager artwork.

## Reading the result

Check the exit code and **worker.log**. The expected route has 2,640 input frames, 2,500 co-op frames, 9,720 projected player positions and 14 PNGs. The launcher prints separate checks for the active desktop and foreground process. Both should read **1**. On a stage failure, check **input.log** or **actors.log**.

For a quick visual check, look at **proof-1480.png**, **proof-1670.png** and **proof-1760.png** in order. P3 and P4 head north, separate into the top corners, then keep those corners when the players below split.

The stages run sequentially. The input fixture mirrors the join and disconnect rules for healthy guests on this route. World collisions, host movement, live rendering, physical controllers, Steam Input and the actual game's audio still require live testing. A separate desktop isolates windows. It does not isolate a Steam account or any hardware.
