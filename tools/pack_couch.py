"""Package the local release, native sources and offline checks. Run after building."""
import hashlib
import re
from pathlib import Path
import sys
import zipfile

root = Path(__file__).resolve().parents[1]
output = Path(sys.argv[1]) if len(sys.argv)>1 else root.parent / 'Forager-Couch-1.3.0-dev.zip'
names = set("""
COUCH.md START.md TESTS.md Deploy.ps1 Install.cmd Uninstall.cmd Rollback.cmd LICENSE
tools/gametest/deploy_test/run.ps1 tools/gametest/deploy_test/README.md tools/gametest/couch_save_test/Recover.ps1
native/build.ps1 native/build/version.dll native/build/version.dll.sha256
native/third_party/minhook/LICENSE.txt tools/pack_couch.py
tools/gametest/offline.ps1
native/src/couch_spawn.h
BALANCE.md BUFFS.md MEASURE.md SPAWNING.md
tools/balance_report/report.py tools/balance_report/test_report.py
tools/GamepadCheck/ControllerCheck.cs tools/GamepadCheck/ControllerCheck.exe
tools/GamepadCheck/Build.cmd tools/GamepadCheck/README.md
""".split())
names.add('Quick start.html')
# The repository front page links to screenshots and the published build.
# Make the offline guide the package entry point, even when repacking a ZIP.
names.add('README.md')
def source_path(name):
    return root / ('BALANCE.md' if name == 'README.md' else name)

# The development tree can also contain the upstream LAN implementation,
# binary assets and room data. Ship only local entry points and their headers.
pending = []
names.add('native/src/version.def')
for manifest in ['native/local-sources.txt']:
    names.add(manifest)
    pending.extend((root / manifest).read_text(encoding='ascii').splitlines())
while pending:
    filename = pending.pop()
    if filename == 'MinHook.h':
        continue
    if not re.fullmatch(r'[A-Za-z0-9_]+\.(?:cpp|h)', filename) or filename.endswith(('_png.h','_wav.h')):
        raise ValueError('unexpected source or asset '+filename)
    name = 'native/src/'+filename
    if name in names:
        continue
    names.add(name)
    source = (root/name).read_text(encoding='utf-8-sig')
    pending.extend(re.findall(r'^\s*#\s*include\s*"([^"]+)"', source, re.MULTILINE))

for pattern in ('native/third_party/minhook/include/*',
                'native/third_party/minhook/src/**/*'):
    for path in root.glob(pattern):
        if path.is_file() and path.suffix in {'.cpp','.c','.h','.inc','.def'}:
            names.add(path.relative_to(root).as_posix())
for folder in ('couch_input_test','couch_backup_test','couch_bag_test','couch_save_test',
               'couch_actor_test','couch_view_test','couch_craft_test','couch_place_test',
               'couch_learn_test','couch_xp_test','couch_dig_test','couch_meals_test',
               'couch_spawn_test','couch_buffs_test','couch_combat_test'):
    names.update('tools/gametest/'+folder+'/'+n for n in ('run.cmd','test.cpp') if n!='test.cpp' or folder!='couch_input_test')
    for name in ('run.cmd','README.md','test.cpp','menu.cpp','flow.cpp','draw.cpp','.gitignore'):
        path = root / 'tools' / 'gametest' / folder / name
        if path.is_file():
            names.add(path.relative_to(root).as_posix())
dll = root / 'native/build/version.dll'
digest = hashlib.sha256(dll.read_bytes()).hexdigest().upper()
if digest != Path(str(dll)+'.sha256').read_text().strip().upper():
    raise ValueError('release checksum mismatch')
binary=dll.read_bytes()
# Reject stale binaries even if their matching old checksum is present.
for marker in (b'\x89PNG\r\n\x1a\n',b'RIFF',b'COOP_ROOM_INTERIORS'):
    if marker in binary:
        raise ValueError('embedded artwork, audio or legacy interiors found')
if b'WS2_32.DLL' in binary.upper():
    raise ValueError('network dependency found in the release build')
for marker in ('couch hooks %s','GetFileVersionInfoByHandle','couch: local event hook failed:', 'couch: stats mode=', 'p1BossDamage=', 'couch: build %s', 'couch-1.3.0-dev'):
    if marker.encode() not in binary:
        raise ValueError('release marker missing '+marker)
for marker in ('COOP_DEBUG_PORT','ForagerCouchInput','LabProfiles','couch: growth study'):
    if any(marker.encode(enc) in binary for enc in ('ascii','utf-16le')):
        raise ValueError('lab DLL is not a distributable')
for name in names:
    path=source_path(name)
    if not path.is_file() or path.is_symlink() or root not in path.resolve().parents:
        raise ValueError('unexpected path '+name)
with zipfile.ZipFile(output, 'x', zipfile.ZIP_DEFLATED, compresslevel=9) as package:
    for name in sorted(names):
        package.write(source_path(name),name)
with zipfile.ZipFile(output) as package:
    bad=package.testzip()
    if bad:
        raise ValueError('bad ZIP member '+bad)
    for name in names:
        if package.read(name)!=source_path(name).read_bytes():
            raise ValueError('changed while packing '+name)
print(output, len(names), 'files')
print('DLL SHA256',digest)
print('ZIP SHA256',hashlib.sha256(output.read_bytes()).hexdigest().upper())
