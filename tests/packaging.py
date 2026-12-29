"""Exercise the threshold and actual compressor without modifying a release binary."""
import tempfile,sys,shutil,subprocess
from pathlib import Path
sys.path.insert(0,'ci')
from package import pack,threshold,compressible
with tempfile.TemporaryDirectory() as d:
    p=Path(d)/'mybrowser-probe'
    # Build a disposable self-contained large ELF to exercise both threshold paths.
    src=Path(d)/'s.c'
    src.write_text('volatile char data[22*1024*1024]={1}; int main(void){return data[0]!=1;}')
    p.touch()
    with p.open('wb') as f:f.truncate(threshold)
    assert not compressible(p)
    subprocess.run(['gcc','-static',str(src),'-o',str(p)],check=True)
    assert compressible(p)
    compressed=pack(p)
    assert compressed.stat().st_size<p.stat().st_size
    subprocess.run([compressed],check=True)
