# Partner saves and recovery

Forager stores the world. The mod stores P2's stats, location, selected tool, personal level and item allocations in a separate text file under **%LOCALAPPDATA%\ForagerCouch\Profiles**. Steam Cloud does not sync that file. Keep the profile and matching world together. Closing Forager and copying both **%LOCALAPPDATA%\Forager** and **%LOCALAPPDATA%\ForagerCouch\Profiles** gives you a manual backup.

## Experimental four-player build

Until P3 or P4 changes state, a world with only P2 uses the existing **player2-...** format. The first successful extra guest save combines all three guest records in **party-ACCOUNT-SLOT-TIME.txt**. The same **-W** naming rules apply. Guest numbers stay fixed when controllers reconnect or someone leaves. All three guests share a single world stamp, atomic write, previous revision and backup.

The old **player2-...** file stays at the migration point. Earlier builds cannot read the new party file or follow later world changes. For a rollback with the original partner stats, use a matching pre-migration world and profile backup. Keep the newer files separately.

Party recovery uses **Recovery\party-recovery-ACCOUNT-SLOT-TIME-PID.txt**. To prepare a copy, follow the manual procedure below with a party record for both inputs. The helper restores all three guests together. It refuses to mix single-guest and party files.

Local play measurement defaults to on for this experimental build. **Measure play** in settings saves the choice to **party-measure.txt** independently of the two-player preference in **balance.txt**.

## Upgrading to 1.3.6-dev

- **From 1.2.0 or a supported development build** — Matching records carry over automatically. Back up both folders, run the new **Install.cmd** with Forager closed and open the same world on the same PC and Steam account. Join with Start on controller 2. No conversion is needed. **Rollback.cmd** restores the previous mod after a supported upgrade. It leaves the latest world and P2 files in place.
- **From 1.1.0, 1.0.0, 0.8.0 or 0.7.0** — Matching records also carry over. Use that release’s uninstaller before installing 1.3.6-dev.
- **From 0.6.0 or earlier** — Use the old release’s uninstaller before installing 1.3.6-dev. Older records lack a world stamp. If you want to keep those stats for the same island, follow the manual procedure below. A fresh co-op world needs no migration.
- **If P2 looks new** — Check the active Steam account and world slot before continuing. A replaced world or a cloud rollback can produce a different stamp even when the slot number is unchanged. Keep both records and look for the matching backup before attempting recovery.

With the default Shared level setting, P2’s maximum hearts and stamina now follow the permanent upgrades in the world. The maximum can change on your first join after upgrading. A different maximum alone does not mean you have lost your partner record. Check your selected tool and item shares too.

## How the mod chooses a profile

- The active Steam account, save slot, save directory creation time and last observed Data.cin contents must match. A record normally has the name **player2-ACCOUNT-SLOT-TIME.txt**. Additional worlds in the same folder can have a **-W** suffix with an optional counter. The current content stamp is stored *inside* the file. The suffix stays the same during normal play.
- The mod checks the world every two seconds and again on return to the menu. When P2 has left or you play solo, the stamp on an already matched record can advance with your normal saves. This preserves existing P2 stats and the previous revision. The mod never writes to the world to add an identifier.
- Another save placed into the same folder between sessions normally starts a fresh P2. The old profile stays intact. An old partner file without a content stamp, including versions through 0.6.0, is kept separately for manual migration. A corrupt file, an unexpected live edit or a missing primary beside an older revision can block writing.
- The stamp is a check of Data.cin contents. Two files with identical bytes cannot be distinguished. A world saved outside this mod, a cloud rollback or an interrupted save can leave the last P2 record unmatched. Replacing files while Forager is open can be mistaken for an ordinary autosave. Always exit first.
- In dungeons and interiors the mod keeps using the same partner record. Indoor coordinates are cleared on return so P2 can regroup near P1. Finish in the overworld and use Forager’s **Save and exit to menu** before closing.

## Warnings and backups

**P2 profile waiting for world save** can appear before the first autosave. **File busy** and **incomplete file** warnings mean the mod will retry. Leave the game running for the next autosave and look for **P2 profile saved**. If the warning persists, save normally and check the profile before continuing. A Data.cin larger than 64 MiB prevents matching a partner file. If the Steam account cannot be verified, P2 saving remains off for the session.

The mod computes the same world stamp as older releases in chunks of up to 1 MiB. For files of at least 1 MiB, it can reuse the result for up to a minute while the Windows file identity, length and timestamps remain unchanged. It reads the full file on entry and exit.

With automatic backups on, each successful P2 change normally keeps one earlier revision with the suffix **.previous**. A damaged previous copy remains untouched. Automatic snapshots are separate and use the **Backups** folder.

Snapshots wait until a rescue finishes. P2 saves continue during a rescue. Each snapshot checks the last committed partner revision against the actual Data.cin copy. A fresh world can have no P2 file yet. **P2 backup waiting for matching save** means a world or partner change delayed the snapshot. The mod retries after about ten seconds of active co-op on the island. The combined world files must fit in 64 MiB, and the backup folder has a 512 MiB limit. Existing snapshots are never removed automatically. Ignore folders ending in **.partial**.

After a failed final P2 save, the mod tries to store a new **Recovery\recovery-ACCOUNT-SLOT-TIME-PID.txt** file without replacing anything. It needs a valid partner, the original verified account and a writable folder. Recovery files have no world stamp and are never loaded automatically. Inspect the folder after a warning. A power loss, forced exit or unwritable disk can still lose unsaved changes.

## Recover or migrate an older P2 manually

Prefer restoring a matching world and partner backup. Use the helper only if you know the original and current partner files belong to the same island, Steam account and slot. The helper can check account and slot numbers but cannot establish that the island is the same.

1. Back up the entire world and partner folders. Pick the older P2 record, earlier revision or recovery file. Keep its original filename.
2. Identify the current stamped partner file for the intended world. Matching 0.7.0, 0.8.0, 1.0.0, 1.1.0, 1.2.0, 1.3.5-dev and 1.3.6-dev files use the same format. If none exists, join that world with P2 in 1.3.6-dev and save normally to create one. Close Forager and Steam. Copy that current file and the older file into separate working folders. Keep the originals intact.
3. Create an empty output folder. Run the following in PowerShell from the package root, substituting paths to **copies** and the empty folder.

        powershell.exe -NoProfile -File tools\gametest\couch_save_test\Recover.ps1 -Previous "old\player2-111-3-12345.txt" -Current "now\player2-111-3-12345-W6789.txt" -DestinationDirectory "output"

4. The helper writes a new record under the current filename, carrying the older partner stats and the current world stamp. It does not install it or rewrite the world. With the game and Steam still closed, move the current profile to a separate safe location and copy the prepared result into its place. Keep your backups. If it does not work, return the original file with the same precautions.

## Run the offline tests

Use Windows with Visual Studio C++ x86 Build Tools and a Windows SDK. From the package root run

    tools\gametest\couch_save_test\run.cmd
    tools\gametest\couch_save_test\run.cmd party
    powershell.exe -NoProfile -File tools\gametest\couch_save_test\Recover.ps1 -SelfTest

The native groups use production save and snapshot code with synthetic accounts, worlds, notifications and temporary directories. They cover account checks, world replacement, cloud-like rollbacks, solo and post-disconnect saves, first autosave, emergency copies, damaged settings, XP, inventory, contention, malformed files, large worlds, rescue timing and reloading a matched pair. The party run also checks nested guest selection, migration, reconnects, solo saves, indoor coordinates, backups, slot reuse, invalid party records, measurement preferences and whole-party recovery. The separate helper check covers manual migration, ownership and slot checks, invalid input and refusal to overwrite. Neither test launches Steam or Forager.

The optional **run.cmd probe** reads the actual Steam user number and compares it with the local Forager Steam Auto-Cloud marker when present. It prints only the outcome. It does not write to the registry or save directory.
