"""Release gate for the standalone executable variants, run on GitHub only."""
import hashlib, os, subprocess, sys, tarfile
from pathlib import Path
from urllib.request import urlopen

out=Path('out')
threshold=20*1024*1024
def compressible(path):
    return path.name.startswith("mybrowser-") and path.suffix in ('','.exe') and path.stat().st_size>threshold

def upx():
    folder=Path(os.environ['RUNNER_TEMP'])
    binary=folder/'upx'
    if not binary.exists():
        archive=folder/'upx.tar.xz'
        url='https://github.com/upx/upx/releases/download/v5.3.1/upx-5.3.1-amd64_linux.tar.xz'
        archive.write_bytes(urlopen(url, timeout=60).read())
        assert hashlib.sha256(archive.read_bytes()).hexdigest()=='a559745c9de96101f77cab4a71c396556181b748fcade73e51cc5a6268dcecad'
        with tarfile.open(archive) as tar:
            binary.write_bytes(tar.extractfile('upx-5.3.1-amd64_linux/upx').read())
        binary.chmod(0o755)
    return binary

def pack(path):
    if compressible(path):
        dest=path.with_name(path.stem+'-upx'+path.suffix)
        subprocess.run([upx(), '--best','-o',dest,path],check=True)
        subprocess.run([upx(),'-t',dest],check=True)
        print(dest.name,dest.stat().st_size,'bytes, compressed')
        return dest
    print(path.name,path.stat().st_size,'bytes, original')
    return path

if __name__=='__main__':
    expected={'mybrowser-linux-musl-static-x64','mybrowser-linux-x64',
              'mybrowser-windows-static-x64.exe','mybrowser-windows-cef-x64.zip'}
    assert all((out/name).is_file() for name in expected)
    assert len(list(out.glob('my_new_browser*.apk')))==1
    for name in expected: pack(out/name)
    with (out/'SHA256SUMS').open('w') as sums:
        for path in sorted(out.iterdir()):
            if path.name!='SHA256SUMS':
                print(hashlib.sha256(path.read_bytes()).hexdigest(),path.name,sep='  ',file=sums)
