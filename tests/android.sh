#!/bin/bash
set -euo pipefail
adb install out/*.apk
adb shell am start -W -n org.mybrowser.app/.MainActivity
sleep 6
adb shell uiautomator dump /sdcard/browser.xml
adb exec-out cat /sdcard/browser.xml > "$RUNNER_TEMP/browser.xml"
python3 tests/device.py
adb exec-out screencap -p > "$RUNNER_TEMP/screen.png"
