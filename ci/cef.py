"""Acquire the pinned CEF SDK on the Windows runner before configuring CMake."""
import hashlib
import tarfile
import shutil
import subprocess
from pathlib import Path
from urllib.parse import quote

name = 'cef_binary_150.0.26+g3457369+chromium-150.0.7871.323_windows64_minimal'
url = 'https://cef-builds.spotifycdn.com/' + quote(name) + '.tar.xz'
archive = Path('cef.tar.xz')
subprocess.run(['curl.exe','--fail','--retry','2','--max-time','180','-sSL',url,'-o',str(archive)],check=True)
print('Downloaded CEF',archive.stat().st_size,flush=True)
with archive.open('rb') as stream:
    if hashlib.file_digest(stream,'sha1').hexdigest()!='1aaa6f741402f2abea0f6a7d36779fec3c734398':
        raise ValueError('Unexpected CEF archive')
with archive.open('rb') as stream:
    if hashlib.file_digest(stream,"sha256").hexdigest()!="c9a56b734303c9958177cb2d64a8cfca3995e19a28cbcfabe586a2d9e69e5ac9":
        raise ValueError("CEF SHA-256 mismatch")
print('Verified archive. Extracting SDK',flush=True)
with tarfile.open(archive,'r|xz') as tar:
    tar.extractall('sdk',filter='data')
shutil.move(Path('sdk')/name,Path('cef'))
print('CEF SDK ready',flush=True)
