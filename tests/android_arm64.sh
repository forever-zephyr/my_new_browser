#!/usr/bin/env bash
# Only for a disposable GitHub-hosted ARM64 device job. No host volume mounts.
set -euo pipefail
[[ "${GITHUB_ACTIONS:-}" == true && "${RUNNER_ENVIRONMENT:-}" == github-hosted ]]
[[ "$(uname -m)" == aarch64 ]]
uname -r
sudo apt-get update -qq
sudo apt-get install -y --no-install-recommends adb
if ! modinfo binder_linux >/dev/null 2>&1; then
  sudo apt-get install -y --no-install-recommends "linux-modules-extra-$(uname -r)"
fi
sudo modprobe binder_linux devices=binder,hwbinder,vndbinder
image=redroid/redroid@sha256:2b9921f302a2bf37c2b379e84f36ce8a200e0ccda8045c75d7e6e9bf5d282906
docker pull "$image"
test "$(docker image inspect --format '{{.Architecture}}' "$image")" = arm64
cleanup_android_vm() {
  adb disconnect 127.0.0.1:5555 || true
  docker rm -fv android-device || true
}
trap cleanup_android_vm EXIT
export ANDROID_SERIAL=127.0.0.1:5555
# Retry only a failed boot. Never mask an application failure.
for attempt in 1 2; do
  echo "$(date -u '+%Y-%m-%d %H:%M:%S') Boot attempt $attempt"
  docker run --name android-device --privileged --detach -p 127.0.0.1:5555:5555 "$image" \
  androidboot.use_memfd=true ro.vendor.api_level=202604 androidboot.redroid_gpu_mode=guest androidboot.redroid_fps=15
  for n in {1..32}; do
    if ((n % 5 == 0)); then
      docker inspect --format '{{.State.Status}} {{.State.ExitCode}}' android-device
      timeout 5s docker exec android-device /system/bin/getprop sys.boot_completed || true
      adb devices
      if [[ "$(adb get-state 2>/dev/null)" != device ]]; then
        adb disconnect "$ANDROID_SERIAL" || true
      fi
    fi
    timeout 5s adb connect "$ANDROID_SERIAL" || true
    if [[ "$(timeout 5s adb shell getprop sys.boot_completed 2>/dev/null | tr -d '\r')" == 1 ]]; then
      adb shell getprop ro.build.version.release
      echo "Synthetic vendor API for Chromium sealed memfd support"
      adb shell getprop ro.vendor.api_level
      adb shell input keyevent KEYCODE_WAKEUP
      adb shell wm dismiss-keyguard
      python3 -u tests/android_full.py
      exit 0
    fi
    sleep 4
  done
  docker logs --tail 20 android-device
  cleanup_android_vm
  adb kill-server || true
done
exit 1
