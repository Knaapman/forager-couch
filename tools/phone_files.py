"""Create and verify the exact list of files the game needs for Phones."""
from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile
from io import BytesIO

root = Path(__file__).resolve().parents[1]
runtime = '028b5b7034737b404997f65a9f594100d8cd39e0f138e0aaa56f2c991d16909d'
manifest = 'companion/phones.sha256'

def runtime_files(folder):
    files = {'runtime/node.exe','runtime/LICENSE','package.json','dist/CouchCompanion.apk',
             'public/index.html','public/demo.js','public/app.js','public/style.css',
             'server/host.css','server/host.html','server/host.js','server/server.mjs',
             'server/start.mjs','server/live.mjs','server/pair-qr.mjs','server/panels.mjs','server/actions.mjs'}
    for part, exts in [('art', {'.svg'}), ('fonts', {'.woff2','.txt','.woff'})]:
        for f in (folder / 'companion/public' / part).iterdir():
            if f.suffix.lower() in exts and f.is_file() and not f.is_symlink():
                files.add(f.relative_to(folder / 'companion').as_posix())
    return {'companion/'+name for name in files}

def inventory(contents):
    return ''.join(sha256(contents[f]).hexdigest().upper()+'  '+f[len('companion/'):]+'\n'
                   for f in sorted(contents)).encode('ascii')

def validate(contents, folder=root):
    if sha256(contents['companion/runtime/node.exe']).hexdigest()!=runtime:
        raise ValueError('Windows phone runtime failed verification. Run tools/fetch_phone_runtime.py')
    with ZipFile(BytesIO(contents['companion/dist/CouchCompanion.apk'])) as apk:
        for path, data in contents.items():
            if path.startswith('companion/public/'):
                if apk.read('assets/'+path[len('companion/public/'):])!=data:
                    raise ValueError('Android assets differ from the PC host. Rebuild the APK.')
        for name in ('connect.html','connect.js'):
            if apk.read('assets/'+name) != (folder/'companion/android/ui'/name).read_bytes():
                raise ValueError('Android launcher changed. Rebuild the APK.')
        if apk.testzip() or 'classes.dex' not in apk.namelist():
            raise ValueError('Incomplete APK')

if __name__ == '__main__':
    data = {n:(root/n).read_bytes() for n in runtime_files(root)}
    validate(data)
    (root/manifest).write_bytes(inventory(data))
    print('Verified mobile resources and Windows host',len(data),'files')
