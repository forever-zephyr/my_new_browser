#!/bin/sh
set -eu
apk add --no-cache build-base ninja cmake openssl-dev openssl-libs-static zlib-dev zlib-static pkgconf ca-certificates
tar xf vendor/curl.tar.xz -C /tmp
cmake -S /tmp/curl-8.24.0 -B /tmp/curl -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel \
 -DBUILD_SHARED_LIBS=OFF -DBUILD_CURL_EXE=OFF -DBUILD_TESTING=OFF -DHTTP_ONLY=ON \
 -DCURL_USE_LIBPSL=OFF -DCURL_USE_OPENSSL=ON -DCURL_CA_BUNDLE=/etc/ssl/certs/ca-certificates.crt \
 -DCURL_CA_PATH=/etc/ssl/certs -DCMAKE_INSTALL_PREFIX=/usr/local
cmake --build /tmp/curl -j 3
cmake --install /tmp/curl
export PKG_CONFIG_PATH=/usr/local/lib/pkgconfig
cmake -S . -B build-static -G Ninja -DMB_STATIC=ON -DMB_VERSION="$VERSION" -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build build-static -j 3
ctest --test-dir build-static --output-on-failure
strip build-static/mybrowser
if readelf -lW build-static/mybrowser | grep INTERP || readelf -dW build-static/mybrowser | grep NEEDED; then exit 1; fi
readelf -dW build-static/mybrowser
cp build-static/mybrowser out/mybrowser-linux-musl-static-x64
