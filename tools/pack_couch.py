"""Package the local release, native sources and offline checks. Run after building."""
import hashlib
import re
from pathlib import Path
import sys
import runpy
import zipfile

root = Path(__file__).resolve().parents[1]
version = 'couch-2.0.0-alpha.21-dev'
names = set("""
COUCH.md START.md TESTS.md Deploy.ps1 Install.cmd Uninstall.cmd Rollback.cmd LICENSE
tools/gametest/deploy_test/run.ps1 tools/gametest/deploy_test/README.md tools/gametest/deploy_test/package_test.py
tools/gametest/couch_save_test/Recover.ps1
native/build.ps1 native/build/version.dll native/build/version.dll.sha256 native/build/version.dll.manifest
native/third_party/minhook/LICENSE.txt tools/pack_couch.py
tools/gametest/offline.ps1
tools/phone_files.py tools/fetch_phone_runtime.py tools/gametest/phone_fixture.h
companion/README.md companion/server/README.md companion/server/server.test.mjs
companion/tests/demo.test.mjs companion/tests/mounted-flow.js companion/standalone.mjs
companion/android/AndroidManifest.xml companion/android/build.ps1 companion/android/Companion.java
companion/android/Scanner.java companion/android/ZXing-LICENSE.txt companion/android/HomeAddress.java companion/android/HomeAddressTest.java
companion/android/README.md companion/android/ui/connect.html companion/android/ui/connect.js companion/android/.gitignore
companion/native-tests/actions.ps1 companion/native-tests/bridge.mjs companion/native-tests/export.cpp
companion/native-tests/phone-craft.cpp companion/native-tests/phone-host.cpp companion/native-tests/phone-host.mjs
companion/native-tests/phone-host.ps1 companion/native-tests/phone-rows.cpp companion/native-tests/phone-use.cpp
companion/native-tests/smoke.ps1
tools/gametest/couch_craft_test/tabs.inc tools/gametest/couch_input_test/four.inc tools/gametest/couch_input_test/startup.cpp
tools/gametest/couch_meals_test/decision_time.h tools/gametest/couch_meals_test/party.inc tools/gametest/couch_meals_test/parity.inc tools/gametest/couch_place_test/four.inc
tools/gametest/couch_save_test/party.inc tools/gametest/couch_view_test/party.inc
tools/gametest/couch_view_test/routes.inc
tools/gametest/couch_hidden_test/actors.cpp tools/gametest/couch_hidden_test/input.cpp
tools/gametest/couch_hidden_test/probe.cpp tools/gametest/couch_hidden_test/route.h
tools/gametest/couch_hidden_test/run.cmd tools/gametest/couch_hidden_test/README.md
tools/gametest/couch_view_test/motion.cmd tools/gametest/couch_view_test/motion.cpp
tools/gametest/couch_view_test/hud.cmd tools/gametest/couch_view_test/hud.cpp
tools/gametest/couch_view_test/actions.cpp tools/gametest/couch_view_test/service.cpp
tools/audit134/continuity.py tools/audit134/flow.inc tools/audit134/inventory.py
tools/audit134/land.py tools/audit134/observations.inc tools/audit134/probes.inc
tools/audit134/prompts.py tools/audit134/run.py
tools/catalogue/README.md tools/catalogue/audit.py tools/catalogue/test_audit.py tools/catalogue/routes.csv
BALANCE.md BUFFS.md MEASURE.md SPAWNING.md
tools/balance_report/report.py tools/balance_report/test_report.py tools/balance_report/test_sample.cpp
tools/GamepadCheck/ControllerCheck.cs tools/GamepadCheck/ControllerCheck.exe
tools/GamepadCheck/Build.cmd tools/GamepadCheck/README.md
""".split())
mobile = runpy.run_path(str(root / 'tools/phone_files.py'))
phone_files = mobile['runtime_files'](root)
names.update(phone_files)
names.add(mobile['manifest'])
names.add('Quick start.html')
# The repository front page links to screenshots and the published build.
# Make the offline guide the package entry point, even when repacking a ZIP.
names.add('README.md')
def source_path(name):
    return root / ('START.md' if name == 'README.md' else name)

# The development tree can also contain the upstream LAN implementation,
# binary assets and room data. Ship only local entry points and their headers.
pending = ['couch_spawn.h']
names.add('native/src/version.def')
for manifest in ['native/local-sources.txt']:
    names.add(manifest)
    units = (root / manifest).read_text(encoding='ascii').splitlines()
    if not all(re.fullmatch(r'[A-Za-z0-9_]+\.cpp', unit) for unit in units):
        raise ValueError('unexpected source unit')
    pending.extend(units)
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

for pattern in ('native/third_party/minhook/include/**/*',
                'native/third_party/minhook/src/**/*'):
    for path in root.glob(pattern):
        if path.is_file() and path.suffix in {'.cpp','.c','.h','.inc','.def'}:
            names.add(path.relative_to(root).as_posix())
for folder in ('couch_input_test','couch_backup_test','couch_bag_test','couch_save_test',
               'couch_actor_test','couch_view_test','couch_craft_test','couch_place_test',
               'couch_learn_test','couch_xp_test','couch_dig_test','couch_meals_test',
               'couch_spawn_test','couch_buffs_test','couch_combat_test','couch_trade_test','couch_party_test'):
    if folder == 'couch_trade_test' and not (root/'tools/gametest'/folder).exists():
        if re.search(r"""['"]trade['"]""", (root/'tools/gametest/offline.ps1').read_text(encoding='utf-8-sig')):
            raise ValueError('offline checks require the trade suite')
        continue
    names.update('tools/gametest/'+folder+'/'+n for n in ('run.cmd','test.cpp') if n!='test.cpp' or folder!='couch_input_test')
    for name in ('run.cmd','README.md','test.cpp','menu.cpp','flow.cpp','draw.cpp','.gitignore'):
        path = root / 'tools' / 'gametest' / folder / name
        if path.is_file():
            names.add(path.relative_to(root).as_posix())
if (root/'tools/gametest/README.md').is_file():
    names.add('tools/gametest/README.md')

def sha256(data):
    return hashlib.sha256(data).hexdigest().upper()

def verify_build(contents):
    phone_data = {name:contents[name] for name in phone_files}
    if mobile['inventory'](phone_data) != contents[mobile['manifest']]:
        raise ValueError('stale phone build, run tools/phone_files.py')
    mobile['validate'](phone_data)
    dll = 'native/build/version.dll'
    binary = contents[dll]
    digest = sha256(binary)
    if digest != contents[dll+'.sha256'].decode('ascii').strip().upper():
        raise ValueError('release checksum mismatch')
    # Bind the DLL checksum and the exact bytes packaged for every native
    # source, local header, unit list, linker definition and build script.
    expected = [f'couch-manifest-v1  {version}', f'{digest}  {dll}']
    native = sorted(name for name in contents if name.startswith('native/') and not name.startswith('native/build/'))
    expected.extend(f'{sha256(contents[name])}  {name}' for name in native)
    found = contents[dll+'.manifest'].decode('ascii').splitlines()
    if found != expected:
        missing = next((line for line in expected if line not in found), 'unexpected input')
        raise ValueError('stale native build, run native/build.ps1 again - '+missing)
    for marker in (b'\x89PNG\r\n\x1a\n',b'RIFF',b'COOP_ROOM_INTERIORS'):
        if marker in binary:
            raise ValueError('embedded artwork, audio or legacy interiors found')
    if b'WS2_32.DLL' in binary.upper():
        raise ValueError('network dependency found in the release build')
    for marker in ('couch hooks %s','GetFileVersionInfoByHandle','couch: local event hook failed:', 'couch: stats mode=', 'p1BossDamage=', 'couch: build %s', version):
        if marker.encode() not in binary:
            raise ValueError('release marker missing '+marker)
    for marker in ('COOP_DEBUG_PORT','ForagerCouchInput','LabProfiles','couch: growth study'):
        if any(marker.encode(enc) in binary for enc in ('ascii','utf-16le')):
            raise ValueError('lab DLL is not a distributable')
    return digest

def pack(output):
    contents = {}
    for name in sorted(names):
        path=source_path(name)
        if not path.is_file() or path.is_symlink() or root not in path.resolve().parents:
            raise ValueError('missing or unexpected path '+name)
        contents[name] = path.read_bytes()
    digest = verify_build(contents)
    with zipfile.ZipFile(output, 'x', zipfile.ZIP_DEFLATED, compresslevel=9) as package:
        for name, data in contents.items():
            package.writestr(name, data)
    with zipfile.ZipFile(output) as package:
        bad=package.testzip()
        if bad:
            raise ValueError('bad ZIP member '+bad)
        for name, data in contents.items():
            if package.read(name)!=data or source_path(name).read_bytes()!=data:
                raise ValueError('changed while packing '+name)
    print(output, len(names), 'files')
    print('DLL SHA256',digest)
    print('Controller checker SHA256',sha256(contents['tools/GamepadCheck/ControllerCheck.exe']))
    print('ZIP SHA256',sha256(output.read_bytes()))

if __name__ == '__main__':
    pack(Path(sys.argv[1]) if len(sys.argv)>1 else root.parent / 'Forager-Couch.zip')
