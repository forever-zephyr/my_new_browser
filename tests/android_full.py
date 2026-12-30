"""Exercise the signed APK without a WebView provider on a disposable Android VM."""
import http.server
import os
from pathlib import Path
import re
import subprocess
import threading
import time
import xml.etree.ElementTree as ET
from zipfile import ZipFile

APP = "org.mybrowser.full"
TEMP = Path(os.environ["RUNNER_TEMP"])
seen = threading.Event()


def adb(*args):
    return subprocess.check_output(["adb", *args], timeout=135, text=True).strip()


class Handler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path == "/v8-ready" and "Chrome/" in self.headers.get("User-Agent", ""):
            seen.set()
        self.send_response(200)
        self.send_header("Content-Type", "text/html")
        self.end_headers()
        self.wfile.write(b"""<title>Full browser</title><p>Test page</p>
        <script>if (document.querySelector('p').textContent === 'Test page')
        fetch('/v8-ready')</script>""")


def exercise():
    abi = adb("shell", "getprop", "ro.product.cpu.abilist")
    print("Emulator ABIs", abi)
    if "arm64-v8a" not in abi:
        raise RuntimeError("Requires ARM64 support or translation")
    providers = adb("shell", "pm", "list", "packages", "-e")
    for pkg in set(re.findall(r"(?:com\.google\.android\.webview|com\.android\.(?:chrome|webview))\b", providers)):
        print(adb("shell", "pm", "disable-user", "--user", "0", pkg))
    time.sleep(3)
    status = adb("shell", "dumpsys", "webviewupdate")
    print(status)
    if not re.search(r"Current WebView package.*(?:null|none)", status, re.I):
        raise RuntimeError("Expected no WebView provider")
    if os.environ["EMULATOR_CHECK"] == "probe":
        return
    archive, = Path("out").glob("mybrowser-android-arm64-*.zip")
    with ZipFile(archive) as z:
        name, = [p for p in z.namelist() if p.endswith(".apk")]
        apk = Path(z.extract(name, TEMP))
        assert apk.read_bytes() == (Path("out")/apk.name).read_bytes()
    print(adb("install", str(apk)))
    with http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler) as server:
        threading.Thread(target=server.serve_forever, daemon=True).start()
        port = server.server_port
        adb("reverse", f"tcp:{port}", f"tcp:{port}")
        url = f"http://127.0.0.1:{port}/"
        def navigate():
            print(adb("shell", "am", "start", "-a", "android.intent.action.VIEW", "-d", url, "-p", APP))
        adb("logcat", "-c")
        navigate()
        for attempt in range(34):
            if seen.wait(4):
                print("Verified JavaScript with WebView disabled")
                return
            if attempt % 4 == 0:
                print("Foreground", [line.strip() for line in adb("shell", "dumpsys", "activity", "activities").splitlines()
                                      if "mResumedActivity" in line][:2], "PID", adb("shell", "ps", "-A").count(APP))
            result = adb("shell", "uiautomator", "dump", "/sdcard/full.xml")
            if "dumped" not in result.lower():
                print(result[:160])
                continue
            tree = adb("exec-out", "cat", "/sdcard/full.xml")
            (TEMP/"full.xml").write_text(tree)
            labels = []
            for node in ET.fromstring(tree).iter("node"):
                label = node.get("text", "")
                if label:
                    labels.append(label)
                if label.lower() in {"accept & continue", "continue", "no thanks", "skip",
                                     "use without an account", "got it", "not now", "continue without an account"}:
                    x,y,r,b = map(int, re.findall(r"\d+",node.get("bounds")))
                    adb("shell", "input", "tap", str((x+r)//2), str((y+b)//2))
                    break
            print("UI", labels[:10])
            if any("keeps stopping" in label for label in labels):
                raise RuntimeError("Browser process stopped during first launch")
            if attempt in (6, 16):
                navigate()
        raise RuntimeError("No JavaScript callback")


try:
    exercise()
except Exception:
    for line in adb("logcat", "-d", "-s", "AndroidRuntime:E", "libc:F", "DEBUG:F", "chromium:W", "ActivityManager:W", "ActivityTaskManager:I", "NativeBridge:W").splitlines()[-160:]:
        if any(item in line for item in ("FATAL", "chromium", APP, "UnsatisfiedLink", "DEBUG", "AndroidRuntime", "NativeBridge")):
            print(line[:350])
    raise
finally:
    (TEMP/"full.png").write_bytes(subprocess.check_output(["adb", "exec-out", "screencap", "-p"]))
