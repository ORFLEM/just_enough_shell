"""Exercise a real sandboxed Facet session and backend against a synthetic loopback peer."""
import http.server
import json
import os
import subprocess
import sys
import threading
import time

seen = []

class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, *_):
        pass

    def do_POST(self):
        seen.append((self.path, json.loads(self.rfile.read(int(self.headers["Content-Length"])))))
        assert self.headers["Accept"] == "application/x-ndjson"
        assert not self.headers.get("Authorization")
        self.send_response(307 if mode == "redirect" else 200)
        self.send_header("Content-Type", "text/plain" if mode == "wrong-type" else "application/x-ndjson")
        if mode == "redirect":
            self.send_header("Location", "/must-not-follow")
        self.end_headers()
        if mode == "malformed":
            self.wfile.write(b'not-json\n')
        elif mode == "truncated":
            self.wfile.write(b'{"delta":"not finished"}')
        else:
            self.wfile.write(b'{"delta":"fi')
            self.wfile.flush()
            time.sleep(.025)
            self.wfile.write(b'rst"}\n')
            self.wfile.flush()
            time.sleep(1.5)
            try:
                self.wfile.write(b'{"delta":"second"}\n')
            except (BrokenPipeError, ConnectionResetError):
                pass

with http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler) as server:
    threading.Thread(target=server.serve_forever, daemon=True).start()
    env = dict(os.environ, http_proxy="http://127.0.0.1:1", ALL_PROXY="http://127.0.0.1:1", NO_PROXY="")
    for mode in ("denied", "no-gesture", "redirect", "wrong-type", "malformed", "truncated", "stream", "cancel", "hide"):
        before = len(seen)
        subprocess.run([sys.argv[1], str(server.server_port), sys.argv[2], mode], env=env, timeout=9, check=True)
        assert len(seen) == before + (mode not in ("denied", "no-gesture")), (mode, seen)
    assert all(item == ("/events", {"text": "fixture"}) for item in seen), seen
    server.shutdown()
print("JES_FACET_LOOPBACK_STREAM_EXACT_GRANT_CANCEL_PASS")
