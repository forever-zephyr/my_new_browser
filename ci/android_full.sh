#!/usr/bin/env bash
set -euo pipefail
python3 -u ci/android_payload.py
tools="$ANDROID_HOME/build-tools/35.0.0"
if [[ ! -x "$tools/zipalign" ]]; then
  "$ANDROID_HOME/cmdline-tools/latest/bin/sdkmanager" "build-tools;35.0.0"
fi
mkdir -p out
name="mybrowser-android-arm64-$PROFILE"
key="$RUNNER_TEMP/full.jks"
trap 'rm -f "$key"' EXIT
if [[ -n "${KEY_JKS:-}" ]]; then
  : "${SIGNING_KEY_ALIAS:?Missing alias}" "${SIGNING_STORE_PASSWORD:?Missing password}" "${SIGNING_KEY_PASSWORD:?Missing key password}"
  printf '%s' "$KEY_JKS" | base64 --decode > "$key"
  unset KEY_JKS
else
  name="$name-preview"
  export SIGNING_STORE_PASSWORD="$(openssl rand -hex 24)"
  export SIGNING_KEY_PASSWORD="$SIGNING_STORE_PASSWORD"
  SIGNING_KEY_ALIAS=preview
  keytool -genkeypair -keystore "$key" -storepass:env SIGNING_STORE_PASSWORD -keypass:env SIGNING_KEY_PASSWORD \
    -alias preview -keyalg RSA -keysize 3072 -validity 365 -dname "CN=My Browser Preview"
fi
apk="out/$name.apk"
"$tools/zipalign" -P 16 -f 4 unsigned/unsigned.apk aligned.apk
"$tools/apksigner" sign --ks "$key" --ks-key-alias "$SIGNING_KEY_ALIAS" --ks-pass env:SIGNING_STORE_PASSWORD \
  --key-pass env:SIGNING_KEY_PASSWORD --v4-signing-enabled false --out "$apk" aligned.apk
"$tools/apksigner" verify --print-certs "$apk"
"$tools/zipalign" -P 16 -c 4 "$apk"
badging=$("$tools/aapt" dump badging "$apk")
grep -F "package: name='org.mybrowser.full'" <<< "$badging"
grep -F "versionName='$(jq -r .version extracted/android-"$PROFILE".json)'" <<< "$badging"
if grep -q '^application-debuggable' <<< "$badging"; then echo 'Refusing a debuggable Chromium APK' >&2; exit 1; fi
"$tools/aapt" dump permissions "$apk"
PYTHONPATH=ci python3 -c 'from android_payload import native_hash; import sys,json; assert native_hash(sys.argv[1]) == json.load(open(sys.argv[2]))["native_sha256"]' "$apk" "extracted/android-$PROFILE.json"
mkdir "$name"
cp "$apk" unsigned/{LICENSE,args.gn} "extracted/android-$PROFILE.json" THIRD_PARTY.md "$name/"
echo "Install the included ARM64 APK. Preview keys change per build. Back up before uninstalling. Third-party credits: chrome://credits" > "$name/START-HERE.txt"
zip -qr -2 "out/$name.zip" "$name"
ls -l out
