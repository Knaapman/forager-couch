"""Exercise the ZIP gate with temporary sources and non-executable byte fixtures."""
from pathlib import Path
import runpy
import subprocess
from tempfile import TemporaryDirectory
from zipfile import ZipFile


root = Path(__file__).resolve().parents[3]
packer = 'tools/pack_couch.py'
source = runpy.run_path(str(root / packer))


def fixture(folder):
    for name in source['names']:
        if name.startswith('native/build/') or name == 'tools/GamepadCheck/ControllerCheck.exe':
            continue
        path = folder / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(source['source_path'](name).read_bytes())
    checker = folder / 'tools/GamepadCheck/ControllerCheck.exe'
    checker.write_bytes(b'controller fixture')
    dll = folder / 'native/build/version.dll'
    dll.parent.mkdir()
    dll.write_bytes(b'fixture couch hooks %s GetFileVersionInfoByHandle couch: local event hook failed: '
                    b'couch: stats mode= p1BossDamage= couch: build %s couch-2.0.0-alpha.20-dev')
    checksum = dll.with_suffix('.dll.sha256')
    digest = source['sha256'](dll.read_bytes())
    checksum.write_text(digest, encoding='ascii')
    native = subprocess.check_output(
        ['powershell.exe', '-NoProfile', '-File', str(folder / 'native/build.ps1'), '-SourceManifestOnly'],
        encoding='ascii').splitlines()
    manifest = dll.with_suffix('.dll.manifest')
    lines = ['couch-manifest-v1  couch-2.0.0-alpha.20-dev', digest + '  native/build/version.dll', *native]
    manifest.write_text('\n'.join(lines), encoding='ascii')
    # Model a source checkout with an optional trade suite and unrelated
    # local files. The archive must leave unrelated files behind.
    trade = folder / 'tools/gametest/couch_trade_test'
    if not trade.exists():
        trade.mkdir()
        (trade / 'run.cmd').write_text('fixture', encoding='ascii')
        (trade / 'test.cpp').write_text('fixture', encoding='ascii')
    (folder / 'local.log').write_bytes(b'fixture')
    hidden = 'tools/gametest/couch_hidden_test/'
    local_run = folder / hidden / 'build/run-fixture'
    local_run.mkdir(parents=True)
    for artifact in ('probe.exe', 'pads.txt', 'actors.txt', 'worker.log'):
        (local_run / artifact).write_bytes(b'local sample')
    (folder / hidden / 'debug.cpp').write_bytes(b'unlisted source')
    (folder / 'native/src/unused.cpp').write_bytes(b'fixture')
    p = runpy.run_path(str(folder / packer))
    archive = folder / 'fixture.zip'
    p['pack'](archive)
    with ZipFile(archive) as z:
        assert z.read('README.md') == z.read('START.md')
        assert 'tools/gametest/couch_trade_test/test.cpp' in z.namelist()
        assert 'tools/balance_report/test_sample.cpp' in z.namelist()
        assert {n for n in z.namelist() if n.startswith(hidden)} == {
            hidden + name for name in ('actors.cpp', 'input.cpp', 'probe.cpp', 'route.h', 'run.cmd', 'README.md')
        }
        for variant in ('dev','lab','study'):
            assert f'couch-2.0.0-alpha.20-{variant}'.encode() in z.read('native/build.ps1')
        for suite,files in {
            'party': ('run.cmd','test.cpp'), 'input': ('four.inc',),
            'view': ('party.inc','routes.inc','motion.cmd','motion.cpp','hud.cmd','hud.cpp','actions.cpp','service.cpp'), 'save': ('party.inc','Recover.ps1'),
            'craft': ('tabs.inc',), 'meals': ('party.inc','parity.inc','decision_time.h'), 'place': ('four.inc',)
        }.items():
            for filename in files:
                assert f'tools/gametest/couch_{suite}_test/{filename}' in z.namelist()
        assert all('tools/audit134/'+n in z.namelist() for n in
                   ('run.py','prompts.py','continuity.py','inventory.py','land.py',
                    'flow.inc','observations.inc','probes.inc'))
        assert not {'local.log', 'native/src/unused.cpp'} & set(z.namelist())
        assert z.read('native/build/version.dll.manifest') == manifest.read_bytes()
        assert set(z.namelist()) == p['names']
    print('PASS native inventory matches the ZIP, offline guide, trade, camera and four-seat fixtures included, private desktop sources only')

    def refused(message):
        output = folder / 'rejected.zip'
        try:
            p['pack'](output)
        except ValueError as exc:
            if message not in str(exc) or output.exists():
                raise
        else:
            raise AssertionError('unsafe package accepted')

    for name in ('companion/server/start.mjs', 'companion/dist/CouchCompanion.apk'):
        path = folder / name
        original = path.read_bytes()
        path.write_bytes(original + b' changed')
        refused('stale phone build')
        path.write_bytes(original)
    launcher = folder / 'companion/android/ui/connect.js'
    original = launcher.read_bytes()
    launcher.write_bytes(original + b'\n')
    refused('Android launcher changed')
    launcher.write_bytes(original)
    print('PASS stale host, launcher or Android package rejected')

    for name in ('native/build.ps1', 'native/local-sources.txt', 'native/src/version.def',
                 'native/src/couch.h', 'native/src/couch.cpp', 'native/src/party_seats.h',
                 'native/src/party_rules.h', 'native/src/party_layout.h', 'native/src/couch_shares.h',
                 'native/third_party/minhook/src/hook.c'):
        path = folder / name
        original = path.read_bytes()
        path.write_bytes(original + b'\n')
        refused('stale native build')
        path.write_bytes(original)
    print('PASS source, header, entry list, linker, compiler script and MinHook changes rejected')
    dll.write_bytes(dll.read_bytes() + b' stale')
    refused('release checksum mismatch')
    checksum.write_text(source['sha256'](dll.read_bytes()), encoding='ascii')
    refused('stale native build')
    manifest.unlink()
    refused('missing or unexpected path')
    print('PASS altered binary, stale matching checksum and missing manifest rejected before ZIP creation')


if __name__ == '__main__':
    with TemporaryDirectory(prefix='couch-package-') as temp:
        fixture(Path(temp))
