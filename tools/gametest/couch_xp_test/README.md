# Shared XP tests

Run `run.cmd` from Windows with MSVC x86 Build Tools and the Windows SDK installed. The script builds `build\test.exe` and exits with a nonzero status on failure. The test needs no Steam session, game installation, save or controller.

The fixture compiles the production XP hook in `local_events.cpp`, the rounding code in `couch_xp.h` and the player lookup in `puppet.cpp`. A mock hook table captures the callback. A simulated native award records the amount and asks the production player lookup who receives it. No game process is opened or modified.

The tests cover solo play, both players in co-op, full XP, two thirds, five ninths, positive fractional input, single-point events and mixed amounts. An independent integer calculation checks the cumulative result at every step. Other cases include pace changes, a return to solo play, malformed arguments, nested callbacks and a simulated Windows exception. The original arguments and the acting player must survive the callback.

The combat checks place the second player near a simulated enemy and move them away. They verify that an enemy can target the closest character, that an attack still uses its own character’s damage, and that XP and item collection go to the shared save. A simulated drop passes through the production collection hook with a mock backpack. The check counts native collection calls and verifies that the attack context is restored.

These tests verify the amounts sent to the game and how the mod routes them. Real boss encounters, loot tables, passive bonuses, visible level changes and save persistence require separate in-game checks.
