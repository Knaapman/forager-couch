# Offline snapshot tests

From the repository root on Windows, run the following command with the Visual Studio x86 C++ build tools and Windows SDK installed.

```powershell
.\tools\gametest\couch_backup_test\run.cmd
```

The harness compiles the original `couch_backup.cpp` and `files.cpp` and replaces only the logging function. It uses a fresh temporary directory containing synthetic Cinder headers and payloads. It never requests a Steam installation or a real profile.

The checks cover exact snapshot contents, slot isolation, source preservation, optional profile and settings files, retention of prior backups, malformed or truncated files, an exclusive file lock, mismatched partner and world revisions and the combined 64 MiB world limit. The companion save suite also restores a matching synthetic pair. Loading an actual island still requires a separate game test.

Success prints six PASS lines and removes the test directory and build outputs. On failure the command exits nonzero and leaves its isolated fixtures for diagnosis.
