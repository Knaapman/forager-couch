# Offline controller checks

From the package root, run `.\tools\gametest\couch_input_test\run.cmd` with the MSVC x86 tools and Windows SDK installed. The script compiles the production input filter with an in-memory stand-in for the XInput devices. The game, Steam, physical pads, saves and live vibration motors are never used. A failure reports the test line and returns a nonzero exit code.

The sixteen groups test the following cases with simulated readings. Physical controllers, Steam Input and the live game runner need separate checks.

1. Solo and co-op filtering, independent menus, controller handoff, held land confirmations, vibration timing, rejoining, changing slots and extra pads.
2. Choosing P1 at the title with Start, including ignored button combinations, simultaneous movement and a held button from the previous screen.
3. Unplugging P1 during co-op. The game receives a neutral report while P2 stays connected. Only P2 receives the second pad's actions. Solo and simultaneous disconnects still report missing controllers.
4. Returning from another window with a held button, stick drift or reserved system flags. Once buttons and triggers are released, a held stick waits for its own return to centre.
5. Accessing settings from an extra pad with View, including when co-op is disabled.
6. Continuing with the other controller after the original pad disconnects while roles are swapped. The original controller resumes solo control on reconnection.
7. P2's individual L3 tap in open play takes effect on release. The Tools shortcut and returning borrowed controls stay immediate.
8. A P2 tap inside P1's full menu can take control on release there. Both players holding L3 while the menu closes never hands control to P2 by mistake. Both private Tools shortcuts remain immediate.
9. Both players holding L3 alone for 1.2 seconds. Either player may start first. Both pads receive a pulse. Only the controls switch, and both sticks must be released before a second hold.
10. Interrupting a hold with an unsafe gameplay state, a menu, another control, a release, focus loss, a stalled frame, a missing check or the controller tester.
11. Ending a temporary exchange on disconnect, leaving, changing the saved controller assignment or returning to the title. A temporary exchange leaves the saved preference intact.
12. One fresh P2 confirmation on a reward card, with held or overlapping input blocked.
13. A fresh Y hold in a personal panel requests the shared menu exactly once. Releasing Y, pressing A with Y, changing controllers or losing focus prevents confirmation.
14. At the initial input picker, a single fresh Right on another controller can claim an idle first slot. Held input, chords and competing requests are ignored.
15. After a focus change or reconnect, the new pad must return to neutral. Empty slots are checked twice a second.
16. A deliberate button on the primary controller or reaching the title screen ends startup selection.

## Physical checks for the next game session

- At the Play screen, release both controllers and tap **Start** alone on your preferred P1 pad. Check that the selected pad can navigate the menu. A pad already moving should keep control.
- In the world, stand still with all menus closed. Both players click and hold the left stick for 1.2 seconds, keeping each stick centred. Check which character moves with each pad, release both sticks, then repeat to switch back. Try interrupting a hold halfway by moving one stick. Check that controls stay put.
- Have P1 open the full menu. Tap L3 on P2 to borrow control, then tap again to return it. While P1 closes the menu, hold both L3 buttons. Neither player should take over during the transition. After the menu closes, release both sticks before trying again.
- With two pads in a new Classic world, have P2 press Start. When an extra idle XInput device is present and the controller order is normal, the pad pressing Start should join. A joined P2 keeps their assignment. A newly connected spare device can take up to half a second to be discovered.
- In the P2 backpack, split a stack with RT. Keep RT held while closing with B. No tool should fire until you release RT and press it again. Repeat using X, and hold a stick through closing the pack. Check that the stick resumes after returning to centre.
- On the personal land map, press A to review an offer. Check that the first press never buys land. Press B to cancel or release and press A again to buy. Hold Y for the original full map. During a separate test, disconnect P2 in a shared menu and check that P1 has control without an extra tab press.
- Swap the controller assignment, open and close the controller tester, and unplug and reconnect each pad separately. Release held controls once before using them again. If a third pad was already connected, it should stay idle during a P1 disconnect. To intentionally move P1 to that spare pad during gameplay, hold Start on it while the original is disconnected.
- Switch away from the game during a private menu, return and release all buttons and triggers. Check that the D-pad responds even with a stick held. That stick should respond after you centre it once.
