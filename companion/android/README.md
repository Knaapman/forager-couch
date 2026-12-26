# Forager Couch Companion for Android • 2.0.0-alpha.15

Install `companion/dist/CouchCompanion.apk` from the built ZIP on Android 8 or later with an up-to-date Android System WebView. You can also download the APK from the TV screen as described below. Choose **Try the offline demo** to explore a sample party without a PC.

Mount the phone horizontally with the charging port on either side. The app requests both landscape orientations and uses the full space between the system bars. The launcher shows the address and offline preview side by side with the instructions. When the keyboard leaves little space, the address field and **Connect to PC** share a row. You can also use **Go** on the keyboard.

## Pair a phone

1. Connect the phone and PC to the same trusted home network. On the **Player 2** controller, hold **Select (View) + Start** for **3 seconds**. Press **A** to start sharing.
2. If you need the app, press **Y** to show the Android download. Press **Y** again to return.
3. Enter the PC address shown on TV and tap **Connect to PC**. The default port is 4173. Include a custom port if shown, as in `192.168.1.23:4200`. The app remembers the last working address.
4. On TV, select your player and press **A**. Choose **View only** or **Use and craft** and press **A** again. The PC labels the second option **Use & craft**.
5. Enter the six-digit player code on the phone. Use **B** on P2 to go back.

## Use the companion

Live menus display the game's item art and text. Tap **Find** to search, filter and inspect last seen costs. Opening a station on your own controller can bring up Craft. Closing the station restores your previous tab unless you switched tabs yourself. With **Use & craft** enabled, review and confirm any item use or single craft. If confirmation is lost, check the game before issuing another command.

Use the launcher link in **Settings → Preferences** to choose a different PC. Android Back closes a dialog, closes search, or goes up a menu level. From Backpack it returns to the launcher. Back again exits.

The APK uses HTTP on the selected private LAN. Use it only with a PC and network you trust. It needs no phone camera access. QR links scanned with the Android camera open the browser version. Returning to the launcher does not revoke a pairing. Use the companion's unpair control to remove it.

## Rebuild on Windows

Run this command from the companion folder.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\android\build.ps1
```

Pass `-PreviewKey` with the original local preview key path to update an earlier test build. The build uses Android SDK platform 36, Build Tools 36.0.0 and Android Studio's JBR. Paths can be passed as `-Sdk` and `-Jdk`. The script builds the launcher vector from the backpack SVG, compiles Java, tests private address parsing, packages the current public files for offline preview and verifies the APK signature. Rebuild after public UI changes.

After every APK build, return to the repository root and run `python tools\phone_files.py` before installing or packaging. For a first build, [fetch the PC runtime](../../COUCH.md#rebuild) first.

Keep `android/out/` private and out of shared archives. Its local development signing key permits installing updated preview builds over each other. Do not use this key for production distribution. A different signing key requires uninstalling the previous local preview first.

## Physical device checks

1. Open offline preview with airplane mode on. Check the artwork, tabs and dialogs. Test Back with a dialog open, from the Craft tab, then from Backpack.
2. On trusted Wi-Fi try an invalid address, an unavailable PC and the correct running server. Check that the pairing code selects the expected player.
3. Switch apps or lock the phone during a hold, then confirm the action was cancelled and the home PC sees the phone as inactive.
4. Try both landscape orientations on the controller mount. Check a 640 × 300 viewport and a tablet. Confirm that the address, Connect and offline preview fit before opening the keyboard, and that the keyboard leaves the address and submit control reachable.
5. From a paired session and the offline preview, return to the launcher via Settings. Check that the selected player can be changed through the pairing screen.
6. In a live co-op session, inspect a slot, change pages and use **Find**. Check Android Back closes the search. Lock and unlock the phone, disconnect Wi-Fi and check the controller menus on TV.
7. Reopen the launcher and confirm that the last working PC address is selected on focus. Editing it should hide the **Last used** label. Check that a failed connection leaves the previous working address intact.

The manifest uses the [Android 16 large-screen compatibility setting](https://developer.android.com/about/versions/16/behavior-changes-16#adaptive-layouts) to preserve the landscape request on tablets. A device or window manager may still override orientation, especially in multi-window mode.
