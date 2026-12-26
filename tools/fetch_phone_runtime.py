"""Fetch only the portable Windows runtime and its accompanying notices."""
from pathlib import Path
from hashlib import sha256
from io import BytesIO
from urllib.request import urlopen
from zipfile import ZipFile

version = 'v22.24.0'
name = 'node-' + version + '-win-x86'
url = 'https://nodejs.org/dist/' + version + '/' + name + '.zip'
archive_hash = '84d57b85e8e4feb8331359194863713979278f5d27e1c50a2cd9a83aacfb532d'
exe_hash = '028b5b7034737b404997f65a9f594100d8cd39e0f138e0aaa56f2c991d16909d'

def fetch():
    root = Path(__file__).resolve().parents[1] / 'companion' / 'runtime'
    root.mkdir(exist_ok=True, parents=True)
    with urlopen(url, timeout=90) as response:
        payload = response.read()
    if sha256(payload).hexdigest() != archive_hash:
        raise ValueError('Node archive checksum failed')
    with ZipFile(BytesIO(payload)) as z:
        binary = z.read(name + '/node.exe')
        license_text = z.read(name + '/LICENSE')
        if sha256(binary).hexdigest() != exe_hash or not license_text:
            raise ValueError('Invalid runtime or missing notices')
        (root / 'node.exe').write_bytes(binary)
        (root / 'LICENSE').write_bytes(license_text)
    print('Verified', name, root)

if __name__ == '__main__':
    fetch()
