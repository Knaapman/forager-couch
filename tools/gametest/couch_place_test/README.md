# Offline placement and inventory checks

Run `tools\gametest\couch_place_test\run.cmd` from the extracted source tree on Windows with Visual Studio x86 C++ Build Tools and the Windows SDK. The fixture builds a standalone console program. It uses no Forager installation, Steam session, save files, or physical controllers.

The test compiles the production placement and backpack files together. It supplies two in-memory cursors, a synthetic player and companion, controller reports, a stock grid, a fake native placement event and draw callbacks. A local registration table captures each hook and supplies a fake original. The addresses and caller tag are identifiers only. No MinHook implementation runs.

The checks cover independent motion, routing across nested calls, confirmation edges and repeated queries, both orders for competing purchases, invalid prices and missing players, P2 share reconciliation, timers, view visibility, five display sizes, host movement, cancellation, disconnection and stale IDs.

## Pending live tests

In a disposable Classic world, open Build on P2 and verify that P1 can still walk. Open a second placement on P1 and move both cursors in different directions. Tap A once and then hold it. Verify the real tile checks, number of objects placed, inventory totals, shares and visible feedback. Repeat while competing for the last materials, aiming at the same tile, cancelling one cursor and unplugging one pad. Verify camera transitions, timing, shared-menu interruptions and a normal solo placement after P2 leaves. The synthetic events cannot establish actual native timing, placement costs or compatibility with this game build.
