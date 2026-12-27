"""Publish one reviewed Windows + Android bundle from the current GitHub main."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile
import urllib.error
import urllib.request
import zipfile

REPO = 'Knaapman/forager-couch'
BASE = 'https://api.github.com/repos/' + REPO
ASSET = 'Forager-Couch.zip'


def git(*args):
    return subprocess.check_output(['git', *args], text=True).strip()


def require(ok, message):
    if not ok:
        raise SystemExit(message)


def verify_android(content):
    # Reject a locally generated preview key before distributing an APK
    # that existing installs would be unable to install as an update.
    java = Path(os.environ.get('JAVA_HOME', r'C:\Program Files\Android\Android Studio\jbr')) / 'bin/java.exe'
    sdk = Path(os.environ.get('ANDROID_HOME') or Path(os.environ['LOCALAPPDATA']) / 'Android/Sdk')
    signer = sdk / 'build-tools/36.0.0/lib/apksigner.jar'
    with tempfile.TemporaryDirectory() as work:
        apk = Path(work) / 'CouchCompanion.apk'
        apk.write_bytes(content)
        output = subprocess.check_output([java, '-jar', signer, 'verify', '--print-certs', apk], text=True)
    certificates = [line.split(': ')[-1] for line in output.splitlines() if 'certificate SHA-256 digest:' in line]
    require(certificates == ['d20d8c434ab237bfd4a9bacb220bc076bb56996768bc81b7625bca7dd5f2522e'],
            'Wrong APK signer. Rebuild with the release preview key using -PreviewKey.')


def verify_bundle(path, tag, sha):
    require(path.name == ASSET, 'Expected ' + ASSET)
    with zipfile.ZipFile(path) as z:
        names = z.namelist()
        verify_android(z.read('companion/dist/CouchCompanion.apk'))
        require(len(names) == len(set(names)) and not z.testzip(), 'Invalid archive')
        require(json.loads(z.read('companion/package.json'))['version'] == tag[1:],
                'Wrong companion version')
        manifest = z.read('native/build/version.dll.manifest').decode('ascii').splitlines()
        require(manifest[0] == 'couch-manifest-v1  couch-' + tag[1:] + '-dev',
                'Wrong native version')
        for line in manifest[1:]:
            digest, name = line.split('  ', 1)
            require(hashlib.sha256(z.read(name)).hexdigest().upper() == digest, name)
        for line in z.read('companion/phones.sha256').decode('ascii').splitlines():
            digest, name = line.split('  ', 1)
            require(hashlib.sha256(z.read('companion/' + name)).hexdigest().upper() == digest, name)
        outputs = {'native/build/version.dll', 'native/build/version.dll.manifest',
                   'native/build/version.dll.sha256', 'companion/phones.sha256',
                   'companion/runtime/node.exe', 'companion/runtime/LICENSE',
                   'companion/dist/CouchCompanion.apk', 'tools/GamepadCheck/ControllerCheck.exe'}
        require(outputs <= set(names), 'Missing build products')
        sources = set(names) - outputs
        # The offline guide is packaged under both names.
        requests = [(name, 'START.md' if name == 'README.md' else name) for name in sorted(sources)]
        query = ''.join(f'{sha}:{src}\n' for _, src in requests).encode()
        blobs = subprocess.check_output(['git', 'cat-file', '--batch'], input=query)
        pos = 0
        for name, src in requests:
            header = blobs.index(b'\n', pos)
            fields = blobs[pos:header].split()
            require(len(fields) == 3 and fields[1] == b'blob', 'Untracked ZIP entry ' + name)
            pos = header + 1
            size = int(fields[2])
            require(blobs[pos:pos+size].replace(b'\r\n', b'\n') == z.read(name).replace(b'\r\n', b'\n'),
                    'Source mismatch in ZIP: ' + src)
            pos += size + 1
    return hashlib.sha256(path.read_bytes()).hexdigest()


def publish(args):
    tag = 'v2.0.0-alpha.' + str(args.alpha)
    sha = git('rev-parse', 'HEAD')
    require(git('remote', 'get-url', 'github') == 'https://github.com/' + REPO + '.git',
            'Check the github remote')
    require(git('ls-remote', 'github', 'refs/heads/main').split()[0] == sha,
            'Push the reviewed commit to github/main first')
    digest = verify_bundle(args.zip, tag, sha)
    print(tag, sha, digest, flush=True)
    if not args.publish:
        return
    auth = subprocess.run(['git', 'credential', 'fill'], capture_output=True, check=True,
                          input='protocol=https\nhost=github.com\npath=' + REPO + '.git\n\n',
                          text=True, env={**os.environ, 'GCM_INTERACTIVE':'Never'})
    token = dict(s.split('=', 1) for s in auth.stdout.splitlines() if '=' in s)['password']

    def api(url, data=None, method=None, optional=False):
        headers = {'User-Agent':'Forager-Couch-release', 'Authorization':'Bearer ' + token,
                   'Accept':'application/vnd.github+json'}
        if data is not None:
            if isinstance(data, bytes):
                headers['Content-Type'] = 'application/zip'
            else:
                data = json.dumps(data).encode()
                headers['Content-Type'] = 'application/json'
        req = urllib.request.Request(url, data, headers, method=method)
        try:
            with urllib.request.urlopen(req, timeout=120) as res:
                return json.load(res)
        except urllib.error.HTTPError as error:
            if error.code == 404 and optional:
                return None
            raise

    ref = 'refs/tags/' + tag
    old = git('ls-remote', 'github', ref)
    require(not old or old.split()[0] == sha, 'Tag already points elsewhere')
    release = api(BASE + '/releases/tags/' + tag, optional=True)
    if release is None:
        release = next((r for r in api(BASE + '/releases?per_page=100') if r['tag_name'] == tag), None)
    if release is None:
        notes = args.notes.read_text(encoding='utf-8-sig').strip()
        release = api(BASE + '/releases', dict(tag_name=tag, target_commitish=sha,
                      name='Forager Couch â€“ Alpha ' + str(args.alpha), draft=True, prerelease=True,
                      body=notes + '\n\n**Forager-Couch.zip** Â· SHA-256 \u0060' + digest + '\u0060'))
    require(release['prerelease'] and (old or release['target_commitish'] == sha),
            'Existing release has a different target')
    rid = str(release['id'])
    assets = release['assets']
    if not assets:
        require(release['draft'], 'Public release missing its original asset')
        content = args.zip.read_bytes()
        require(hashlib.sha256(content).hexdigest() == digest, 'ZIP changed before upload')
        assets = [api('https://uploads.github.com/repos/' + REPO + '/releases/' + rid +
                      '/assets?name=' + ASSET, content)]
    require(len(assets) == 1 and assets[0]['name'] == ASSET and
            assets[0].get('digest') == 'sha256:' + digest and assets[0]['state'] == 'uploaded',
            'Release asset mismatch. Inspect the release without overwriting it.')
    if release['draft']:
        release = api(BASE + '/releases/' + rid, {'draft':False, 'prerelease':True}, method='PATCH')
    require(git('ls-remote', 'github', ref).split()[0] == sha, 'Published tag mismatch')
    url = f'https://github.com/{REPO}/releases/download/{tag}/{ASSET}'
    with urllib.request.urlopen(url, timeout=120) as downloaded:
        require(hashlib.sha256(downloaded.read()).hexdigest() == digest, 'Public download mismatch')
    print('Verified', release['html_url'], url)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('alpha', type=int)
    parser.add_argument('zip', type=Path)
    parser.add_argument('notes', type=Path)
    parser.add_argument('--publish', action='store_true', help='Create and verify the prerelease')
    publish(parser.parse_args())
