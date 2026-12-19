# Private skill purchase tests

Run `run.cmd` on Windows with the MSVC x86 Build Tools and Windows SDK installed. The script compiles into the local `build` directory and returns a nonzero exit code on failure. No game installation, Steam session, save or controller is required.

The executable includes the production `couch_learn.cpp` and skill reader. A mock hook table captures the two detours and supplies simulated original functions. All actor handles, grid nodes, native events and skill values live in memory. The executable never installs a hook.

Both controllers exercise each eligible selection against a shuffled grid. The simulated event finds neighbors by their settled positions. An independent check verifies that only the expected neighbors become available, including at the edges and center seams. The tests check that the temporary avatar cannot reset upgraded equipment or reload a save, and that ordinary edits and loads still work afterward. They also cover invalid choices, incomplete grids, missing collision masks, partial purchases, rejected cleanup and injected Windows exceptions during creation and the selected event.

These tests establish how the mod dispatches and cleans up a purchase. They cannot establish that a Steam build uses the expected addresses, unlocks a particular recipe or retains upgrades across save and reload. Those checks require a separate in-game test.
