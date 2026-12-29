#!/bin/bash
set -euo pipefail
mkdir -p out
python3 ci/deps.py
sudo bash ci/apache.sh
cmake -S . -B build -DMB_VERSION="$VERSION" -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 3
ctest --test-dir build --output-on-failure
strip build/mybrowser
cp build/mybrowser out/mybrowser-linux-x64
python3 tests/integration.py out/mybrowser-linux-x64 "$VERSION"
curl -fLsS --retry 3 https://curl.se/download/curl-8.24.0.tar.xz -o vendor/curl.tar.xz
echo 'fc2186817a3966cc99567da5d7284bcd5ed0538d654a634f666ebeeeebe4b174  vendor/curl.tar.xz' | sha256sum -c -
docker run --rm -v "$PWD:/src" -w /src -e VERSION alpine:3.22 sh ci/static.sh
python3 tests/integration.py out/mybrowser-linux-musl-static-x64 "$VERSION"
file out/*
