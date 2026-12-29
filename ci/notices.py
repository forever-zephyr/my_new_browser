"""Bundle upstream legal notices next to binaries on the Release page."""
from pathlib import Path
from urllib.request import urlopen
import zipfile
sources={
    "json-MIT.txt":"https://raw.githubusercontent.com/nlohmann/json/55f93686c01528224f448c19128836e7df245f72/LICENSE.MIT",
    "CEF-BSD.txt":"https://raw.githubusercontent.com/chromiumembedded/cef/master/LICENSE.txt",
    "curl.txt":"https://raw.githubusercontent.com/curl/curl/curl-8_24_0/COPYING",
    "musl.txt":"https://git.musl-libc.org/cgit/musl/plain/COPYRIGHT",
    "zlib.txt":"https://raw.githubusercontent.com/madler/zlib/develop/LICENSE",
    "OpenSSL-Apache-2.0.txt":"https://raw.githubusercontent.com/openssl/openssl/master/LICENSE.txt",
    "GCC-exception.txt":"https://raw.githubusercontent.com/gcc-mirror/gcc/master/COPYING.RUNTIME",
    "GPLv3.txt":"https://raw.githubusercontent.com/gcc-mirror/gcc/master/COPYING3",
    "LLVM-libcxx.txt":"https://raw.githubusercontent.com/llvm/llvm-project/main/libcxx/LICENSE.TXT",
}
with zipfile.ZipFile("out/licenses.zip","w",zipfile.ZIP_DEFLATED) as archive:
    for name,url in sources.items():
        for attempt in range(3):
            try:
                data=urlopen(url,timeout=30).read()
                if len(data)<300 or b"<html" in data.lower():raise ValueError(url)
                archive.writestr(name,data)
                break
            except Exception:
                if attempt==2:raise
