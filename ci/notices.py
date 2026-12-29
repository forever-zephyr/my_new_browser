"""Ship reviewed license texts from this revision even when upstream sites are offline."""
from pathlib import Path
import zipfile
expected={"json-MIT","CEF-BSD","curl","musl","zlib","OpenSSL-Apache-2.0","GCC-exception","GPLv3","LLVM-libcxx"}
with zipfile.ZipFile("out/licenses.zip","w",zipfile.ZIP_DEFLATED) as archive:
    for name in sorted(expected):
        file=Path("licenses",name+".txt")
        if file.stat().st_size<300:
            raise ValueError(file)
        archive.write(file,file.name)
