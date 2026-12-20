# Offline controller checks

From the package root, run `.\tools\gametest\couch_input_test\run.cmd` with the MSVC x86 tools and Windows SDK installed. The script compiles the production input filter with an in-memory stand-in for the XInput devices. The game, Steam, physical pads, saves and live vibration motors are never used. A failure reports the test line and returns a nonzero exit code.

The script builds the original controller path and the four-seat path separately. Together they run 49 groups with simulated readings. Physical controllers, Steam Input and the live game runner need separate checks.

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
13. P1 or P2 holds **Y alone for five seconds** in a personal panel. A single countdown identifies the first caller. P1 wins an exact tie. There is no request at 4.999 seconds and exactly one at five seconds. Releasing Y, pressing A with Y, changing controllers, losing focus or missing a panel update cancels the hold. A change in the party, a vote, a knockout or a boss fight also interrupts the four-seat path.
14. At the initial input picker, a single fresh Right on another controller can claim an idle first slot. Held input, chords and competing requests are ignored.
15. After a focus change or reconnect, the new pad must return to neutral. Empty slots are checked twice a second.
16. A deliberate button on the primary controller or reaching the title screen ends startup selection.

## Additional four-seat checks

The second executable feeds four independent reports through the production input filter. The tests cover simultaneous joining, press and release edges, physical ownership during disconnects, individual vibration, scoped menu exits and the shared confirmation guard. The right-stick test sends simulated XInput thumb values through the actual controller decoder and catalogue filter. Holding the stick for 45 ticks cannot scroll through several tabs.

Boss tests activate the combat lock directly. They check that the native controller receives movement, aiming, weapon buttons and triggers while menu shortcuts and the normal A interaction are suppressed. Raw input remains available to the mod for quick food and rescue. A Start press can still join. The tests check interrupted lending, a queued menu opening, release after combat and a runner read arriving before the next game tick. Boss detection and actual gameplay still require a game session.

## Physical checks for the next game session

- At the Play screen, release both controllers and tap **Start** alone on your preferred P1 pad. Check that the selected pad can navigate the menu. A pad already moving should keep control.
- In the world, stand still with all menus closed. Both players click and hold the left stick for 1.2 seconds, keeping each stick centred. Check which character moves with each pad, release both sticks, then repeat to switch back. Try interrupting a hold halfway by moving one stick. Check that controls stay put.
- Open P1’s backpack. Hold **Y** for four seconds, release and check that the countdown clears. Hold **Y** again for five seconds to open the full menu. Tap L3 on P2 to borrow control, then tap again to return it. While P1 closes the menu, hold both L3 buttons. Neither player should take over during the transition. After the menu closes, release both sticks before trying again.
- With two pads in a new Classic world, have P2 press Start. When an extra idle XInput device is present and the controller order is normal, the pad pressing Start should join. A joined P2 keeps their assignment. A newly connected spare device can take up to half a second to be discovered.
- In the P2 backpack, keep X held while closing with B. No tool should fire until you release X and press it again. Repeat with RT and hold a stick through closing the pack. Check that the stick resumes after returning to centre.
- On the personal land map, press A to review an offer. Check that the first press never buys land. Press B to cancel. To buy the same tile, hold A on the visible offer for one second. P1 or P2 can hold Y for five seconds to open the original full map. During a separate test, disconnect P2 in a shared menu and check that P1 has control without an extra tab press.
- Swap the controller assignment, open and close the controller tester, and unplug and reconnect each pad separately. Release held controls once before using them again. If a third pad was already connected, it should stay idle during a P1 disconnect. To intentionally move P1 to that spare pad during gameplay, hold Start on it while the original is disconnected.
- Switch away from the game during a private menu, return and release all buttons and triggers. Check that the D-pad responds even with a stick held. That stick should respond after you centre it once.

- With four pads connected, have the three guests press Start together. Move each character independently. Disconnect P2, keep P3 and P4 moving and reconnect P2 on the same controller. Release the controls before pressing Start again.
- Aim at a furnace while opening its private panel. The filter should stay on All until you centre the right stick. Flick right once for Ready and again for Missing. Hold the stick and check the tab stays put.
- During a boss encounter, try to open a shared menu while moving and attacking. Check D-pad Down and a rescue hold. Hold a menu button through the end of the fight. It should work again after releasing and pressing it. If a native reward or dialogue appears, check that a fresh A advances it.
