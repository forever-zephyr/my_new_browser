#!/usr/bin/env bash
set -euo pipefail
export VERSION="${GITHUB_REF_NAME#v}"
python3 ci/deps.py
mkdir -p android/app/src/main/assets
cp vendor/nlohmann/LICENSE.MIT android/app/src/main/assets/LICENSE-json.txt
JAVA_HOME="$JAVA_HOME_21_X64" sdkmanager "platforms;android-35" "build-tools;35.0.0" "ndk;27.2.12479018" "cmake;3.22.1" >/dev/null
mkdir -p out
if [[ -n "$KEY_JKS" ]]; then
  export SIGNING_STORE_FILE="$RUNNER_TEMP/release.jks"
  : "${SIGNING_KEY_ALIAS:?Missing alias}" "${SIGNING_KEY_PASSWORD:?Missing key password}" "${SIGNING_STORE_PASSWORD:?Missing store password}"
  printf '%s' "$KEY_JKS" | base64 --decode >"$SIGNING_STORE_FILE"
  unset KEY_JKS
  gradle -p android --no-daemon :app:assembleRelease
  cp android/app/build/outputs/apk/release/app-release.apk out/my_new_browser.apk
else
  echo "::warning::No release signing credentials. Publishing an explicitly marked debug-signed preview."
  gradle -p android --no-daemon :app:assembleRelease
  cp android/app/build/outputs/apk/release/app-release.apk out/my_new_browser-preview.apk
fi
"$ANDROID_HOME/build-tools/35.0.0/apksigner" verify --print-certs out/*.apk
"$ANDROID_HOME/build-tools/35.0.0/aapt" dump badging out/*.apk | grep -F "versionName='$VERSION'"
badging=$("$ANDROID_HOME/build-tools/35.0.0/aapt" dump badging out/*.apk)
if grep -q '^application-debuggable' <<<"$badging"; then
  echo "Refusing a debuggable APK" >&2
  exit 1
fi
permissions=$("$ANDROID_HOME/build-tools/35.0.0/aapt" dump permissions out/*.apk | grep '^uses-permission')
test "$permissions" = "uses-permission: name='android.permission.INTERNET'"
echo "Verified non-debuggable APK and INTERNET-only permissions"
for arch in armeabi-v7a arm64-v8a x86_64;do
  unzip -Z1 out/*.apk | grep -Fx "lib/$arch/libbrowser.so"
done
python3 ci/bundle.py android
libs=$(unzip -Z1 out/*.apk | grep -E '^lib/[^/]+/[^/]+\.so$' | sort)
echo "$libs"
test "$(wc -l <<<"$libs")" -eq 3
