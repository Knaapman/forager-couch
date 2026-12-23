# Interaction catalogue audit

Run these checks from the project root using Python 3.9 or later. They use the standard library only. The first command works without Forager. Adjust the second path for your Steam library.

~~~powershell
python -B tools/catalogue/test_audit.py
python -B tools/catalogue/audit.py "C:\Program Files (x86)\Steam\steamapps\common\Forager\data.win" --list missing
~~~

The local check opens the file read-only, verifies the same build checksum as the installer and reads object names, parents and Other event numbers in memory. It never starts the game, exports game content, accesses saves or enables an interaction. An unsupported build or a mismatch exits with a nonzero status.

Use **--list all** for the complete review queue or select a category.

| Category | Meaning |
|---|---|
| independent | Personal action or preview. Stock, cooldowns and world changes can still be shared. |
| shared | Native menu, shared decision, dialogue, reward or shared object state. |
| missing | Reviewed world handler without a dedicated P2 route. Some are deliberately reserved for P1. |
| verify | Runtime review required. Includes tool targets and passive objects which may never need an A prompt. |

The report compares the curated routes with the station registry, crafting fixture, focus scan, puzzle IDs and boss list. It checks for the native User 1 (Other 11) event, including inherited events, where the route needs it. Resource collection uses Other 10. Unclassified world User 1 handlers fail review. Interface, screenshot and system callbacks are excluded. Objects activated only by tools, collisions or other events are outside automatic User 1 detection.

**A pass means the reviewed mappings agree.** It does not prove that a player can reach a target, see the correct prompt, pay the right cost or own a native menu. Test those conditions with both controllers, including simultaneous activation, before declaring support. Known missing routes remain visible in a passing report.

When adding support, review the target's actual behaviour, update its row in routes.csv, add a controller regression test and rerun both commands. The source checks intentionally expect the current C++ table and focus-loop syntax. Review the parser if that syntax changes.
