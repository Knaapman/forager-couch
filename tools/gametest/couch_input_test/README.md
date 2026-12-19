# Offline controller checks

From the package root, run `.\tools\gametest\couch_input_test\run.cmd` with the MSVC x86 tools and Windows SDK installed. The script compiles the production input filter with an in-memory stand-in for the XInput devices. The game, Steam, physical pads, saves and live vibration motors are never used. A failure reports the test line and returns a nonzero exit code.

The test covers normal solo input, personal menus, controller handoff, held land confirmations, simulated vibration timing, reconnection, extra devices, changing physical slots and loss of focus. It checks each trigger and both sticks across transitions where a held control could otherwise change its meaning. Simulated readings cannot establish how a real controller, Steam Input or the game runner behaves.

## Physical checks for the next game session

- With two pads in a new Classic world, have P2 press Start. When an extra idle XInput device is present and the controller order is normal, the pad pressing Start should join. A joined P2 keeps their assignment. A newly connected spare device can take up to half a second to be discovered.
- In the P2 backpack, split a stack with RT. Keep RT held while closing with B. No tool should fire until you release RT and press it again. Repeat using X, and hold a stick through closing the pack. Check that the stick resumes after returning to centre.
- On the personal land map, press A to review an offer. Check that the first press never buys land. Press B to cancel or release and press A again to buy. Use Y for the original full map. During a separate test, disconnect P2 in a shared menu and check that P1 has control without an extra tab press.
- Swap the controller assignment, open and close the controller tester, and unplug and reconnect each pad separately. Release held controls once before using them again. If a third pad was already connected, it should stay idle during a P1 disconnect. To intentionally move P1 to that spare pad during gameplay, hold Start on it while the original is disconnected.
