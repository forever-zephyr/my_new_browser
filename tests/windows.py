from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from threading import Event, Thread
import subprocess, sys, ctypes, time
seen=Event()
class Page(BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(200)
        self.send_header('Content-Type','text/html')
        self.end_headers()
        if self.path=='/index.html':
            seen.set()
            time.sleep(1)
        self.wfile.write(b'<title>Local page</title><p>Win32 smoke</p><script>document.title="V8 ready"</script>')
with ThreadingHTTPServer(('127.0.0.1',18123),Page) as server:
    Thread(target=server.serve_forever,daemon=True).start()
    proc=subprocess.Popen(['stage/mybrowser.exe','--ci-smoke'])
    try:
        assert seen.wait(45),f'Page missing, rc={proc.poll()}'
        title=ctypes.create_unicode_buffer(256)
        ui=ctypes.windll.user32
        ui.FindWindowW.restype=ctypes.c_void_p
        h=ui.FindWindowW('MyNewBrowser',None)
        assert h
        ui.GetWindowTextW(ctypes.c_void_p(h),title,256)
        print('Loaded',title.value.encode('utf-8'))
        assert sys.argv[1] in title.value
        assert proc.wait(35)==0
    finally:
        if proc.poll() is None:proc.terminate()
        server.shutdown()
