# Offline installer tests

From the extracted package root, run

    powershell.exe -NoProfile -File tools\gametest\deploy_test\run.ps1
    python tools\gametest\deploy_test\package_test.py

This test imports the deployment functions without starting deployment. It creates a private fixture folder here and uses short text files for every simulated game, mod and receipt. It substitutes fixture hashes and a simulated game-running check. It never opens the registry, reads an actual Steam library, loads a DLL, launches a game or touches a save.

The 54 installer groups cover UTF-8 library names, missing and repeated paths, ambiguous installations, missing or stale packages, all 32 approved upgrade paths, receipt repair, rollback, altered or foreign files, mixed backup folders, lab and study build detection, compatibility, a simulated game start, concurrent changes, clean installation and removal, and cleanup of recognised receipts. The fixture removes only its own generated directory.

The Python checks build a temporary archive with a fixture DLL, a fixture controller checker and verified phone files. They reject changes to the host or APK after the manifest was written. They compare the PowerShell source inventory to the ZIP, check the offline guide, camera motion, routes and trade suites, and verify that changed sources, mismatched checksums and stale or missing manifests stop packaging. The private desktop test ships with its source files, command script and guide. Local controller reports, logs and compiled test binaries stay out of the archive. Neither test launches the mod or verifies a real Steam installation.

## Using the installer when Forager is closed

Extract **Forager-Couch.zip** into a new writable folder. The automatic source archives require a [local build](../../../COUCH.md#rebuild). **Install.cmd** recognises 31 exact prior binaries by their SHA-256 digests and keeps a verified copy in that folder.

| Prior build | Digest prefix | Rollback copy |
|---|---|---|
| 1.2.0 | 083DE216 | Forager-Couch-1.2.0.rollback |
| 2.0.0-alpha.20-dev | A15BFC8C | Forager-Couch-2.0.0-alpha.20-dev.rollback |
| 2.0.0-alpha.19-dev | 81A9A48A | Forager-Couch-2.0.0-alpha.19-dev.rollback |
| 2.0.0-alpha.18-dev | FD74170E | Forager-Couch-2.0.0-alpha.18-dev.rollback |
| 2.0.0-alpha.17-dev | C9B17E93 | Forager-Couch-2.0.0-alpha.17-dev.rollback |
| 2.0.0-alpha.16-dev | D85D13AE | Forager-Couch-2.0.0-alpha.16-dev.rollback |
| 2.0.0-alpha.15-dev | AA8F72BE | Forager-Couch-2.0.0-alpha.15-dev.rollback |
| 2.0.0-alpha.14-dev | C5902482 | Forager-Couch-2.0.0-alpha.14-dev.rollback |
| 2.0.0-alpha.13-dev | DD6B5E2F | Forager-Couch-2.0.0-alpha.13-dev.rollback |
| 2.0.0-alpha.12-dev | BF546C0F | Forager-Couch-2.0.0-alpha.12-dev.rollback |
| 2.0.0-alpha.11-dev | 975D27C1 | Forager-Couch-2.0.0-alpha.11-dev.rollback |
| 2.0.0-alpha.10-dev | 74AC72B0 | Forager-Couch-2.0.0-alpha.10-dev.rollback |
| 2.0.0-phone.03 | 353A477F | Forager-Couch-2.0.0-phone.03.rollback |
| 2.0.0-phone.04 | F5D053B7 | Forager-Couch-2.0.0-phone.04.rollback |
| 2.0.0-alpha.9-dev | 472661B1 | Forager-Couch-2.0.0-alpha.9-dev.rollback |
| 2.0.0-alpha.8-dev | 91AF003F | Forager-Couch-2.0.0-alpha.8-dev.rollback |
| 2.0.0-alpha.7-dev | AA71CA6D | Forager-Couch-2.0.0-alpha.7-dev.rollback |
| 2.0.0-alpha.6-dev | F2229EA6 | Forager-Couch-2.0.0-alpha.6-dev.rollback |
| 2.0.0-alpha.5-dev | 86B1F8F0 | Forager-Couch-2.0.0-alpha.5-dev.rollback |
| 2.0.0-alpha.4-dev | A080C6A6 | Forager-Couch-2.0.0-alpha.4-dev.rollback |
| 2.0.0-alpha.3-dev | 8BBDAE57 | Forager-Couch-2.0.0-alpha.3-dev.rollback |
| 2.0.0-alpha.2-dev | FD8ED211 | Forager-Couch-2.0.0-alpha.2-dev.rollback |
| 2.0.0-alpha.1-dev | B9761B29 | Forager-Couch-2.0.0-alpha.1-dev.rollback |
| 1.3.6-dev | 9F86650D | Forager-Couch-1.3.6-dev.rollback |
| 1.3.5-dev | 86B5797A | Forager-Couch-1.3.5-dev.rollback |
| 1.3.4-dev | 010B5DD7 | Forager-Couch-1.3.4-dev.rollback |
| 1.3.3-dev | B4CF9C0A | Forager-Couch-1.3.3-dev.rollback |
| 1.3.2-dev | 0801184C | Forager-Couch-1.3.2-dev.rollback |
| 1.3.1-dev | 2AEDFDC8 | Forager-Couch-1.3.1-dev.rollback |
| 1.3.0-dev polish | 4AFC6E7C | Forager-Couch-1.3.0-dev-polish.rollback |
| 1.3.0-dev recipes | 6827B5EA | Forager-Couch-1.3.0-dev-recipes.rollback |
| 1.3.0-dev cues | 2CBBDDAB | Forager-Couch-1.3.0-dev-cues.rollback |

An upgrade from Alpha 13 through 20 verifies the complete active phone folder and saves it in **ForagerCouch.Phones.rollback** beside the previous DLL. Rollback checks both phone folders and restores the original files. Keep the extracted folder even after installation.

**Rollback.cmd** restores the previous DLL and any verified phone folders archived alongside it. Alpha 1 through Alpha 21 use the same party profile format. Earlier two-player builds cannot read party profiles. Keep your matching pre-migration world and Player 2 backup if you plan to roll back. **Uninstall.cmd** removes the recognised co-op DLL, verified phone files and receipt, preserving the rollback copy. A matching verified release can recover from a missing receipt. A receipt alone never authorises replacing a foreign DLL. On success, the command window briefly displays the result and closes automatically.

The old mod folder remains separate. After upgrading, use the commands in the new folder. Unknown DLLs, unrecognised receipts and altered backups require inspection. Keep those files intact and use the original package or a fresh extraction. All three commands leave game progress untouched.

## Packaging a build

Prepare the [bundled runtime, Android app and phone manifest](../../../COUCH.md#rebuild). Run **native\build.ps1** with the default release settings, build the checker with **tools\GamepadCheck\Build.cmd**, then run **python tools\pack_couch.py** with a new ZIP path. The default destination is the parent of the source directory. The packer refuses to overwrite an existing ZIP.

Keep **version.dll**, **version.dll.sha256** and **version.dll.manifest** together in **native\build**. The build compares its source inventory before and after compilation. The packer checks the release identifier, DLL digest and exact bytes of the included native sources, headers, entry list, linker definition, build script and MinHook files. Rebuild after changing any of those files, including line endings. Changes to guides and offline checks can be packaged separately. The manifest checks consistency. Verify published release checksums independently.
