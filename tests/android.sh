#!/bin/bash
set -euo pipefail
dest="$RUNNER_TEMP/Portable Browser"
unzip -q out/mybrowser-android-webview-universal.zip -d "$dest"
apk=("$dest"/mybrowser-android-webview-universal/*.apk)
cmp out/*.apk "${apk[0]}"
adb install "${apk[0]}"
adb shell dumpsys webviewupdate | grep -i 'Current WebView package'
adb shell am start -W -n org.mybrowser.app/.MainActivity
sleep 6
adb shell uiautomator dump /sdcard/browser.xml
adb exec-out cat /sdcard/browser.xml > "$RUNNER_TEMP/browser.xml"
python3 tests/device.py
adb exec-out screencap -p > "$RUNNER_TEMP/screen.png"
