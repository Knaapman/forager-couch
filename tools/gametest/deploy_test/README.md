# Offline installer tests

From the extracted package root, run

    powershell.exe -NoProfile -File tools\gametest\deploy_test\run.ps1

This test imports the deployment functions without starting deployment. It creates a private fixture folder here and uses short text files for every simulated game, mod and receipt. It substitutes fixture hashes and a simulated game-running check. It never opens the registry, reads an actual Steam library, loads a DLL, launches a game or touches a save.

The nine groups exercise upgrading a recognised copy, repairing a missing receipt, rolling back, rejecting altered or foreign files, lab build detection, compatibility checks, a simulated game start, recovery from concurrent changes and clean installation and removal. The fixture removes only its own generated directory. These tests do not establish that the real Steam library is accessible or that the new DLL loads correctly.

## Using the installer when Forager is closed

Keep the extracted release in a writable folder. **Install.cmd** upgrades the exact known 0.6.0 DLL and keeps a verified copy in **Forager-Couch-0.6.0.rollback** in that folder. **Rollback.cmd** restores the copy. **Uninstall.cmd** removes the recognised co-op DLL and its receipt, preserving the rollback copy. A matching verified release can recover from a missing receipt. A receipt alone never authorises replacing a foreign DLL.

The old mod folder remains separate. After upgrading, use the commands in the new folder. Unknown DLLs, unrecognised receipts and altered backups require inspection. Keep those files intact and use the original package or a fresh extraction. All three commands leave game progress untouched.
