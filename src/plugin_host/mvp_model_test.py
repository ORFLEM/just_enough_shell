"""Test the model broker against a synthetic loopback server, not a local model."""
import http.server
import json
import os
import subprocess
import sys
import threading
import time

seen = []
mode = "plain"

class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, *_):
        pass
    def do_POST(self):
        seen.append((self.path, json.loads(self.rfile.read(int(self.headers["Content-Length"])))))
        assert self.headers["Content-Type"] == "application/json"
        assert not self.headers.get("Authorization")
        if mode == "redirect":
            self.send_response(307)
            self.send_header("Location", "/should-not-be-requested")
            self.end_headers()
            return
        if mode == "slow":
            time.sleep(2.5)
            return
        if mode == "tool":
            msg = {"content": "not permitted", "tool_calls": [{"id": "test"}]}
        elif mode == "large":
            msg = {"content": "x"*300000}
        else:
            msg = {"content": "synthetic reply"}
        result = json.dumps({"choices": [{"message": msg, "finish_reason": "stop"}]}).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(result)))
        self.end_headers()
        try:
            self.wfile.write(result)
        except (BrokenPipeError, ConnectionResetError):
            pass

with http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler) as server:
    threading.Thread(target=server.serve_forever, daemon=True).start()
    env = dict(os.environ, http_proxy="http://127.0.0.1:1", ALL_PROXY="http://127.0.0.1:1", NO_PROXY="")
    def request(local_mode="plain"):
        return json.loads(subprocess.check_output([sys.argv[1], str(server.server_port),local_mode],
                                                  env=env, timeout=5))
    for local_mode in ("not-declared", "not-granted", "invalid", "already-canceled"):
        assert not request(local_mode)["ok"]
    assert seen == []
    assert request() == {"ok": True, "text": "synthetic reply"}
    assert seen == [("/v1/chat/completions", {
        "messages": [{"role":"user","content":"hello, local test"}],
        "max_tokens": 512, "stream": False})]
    for mode in ("redirect", "tool", "large"):
        before=len(seen)
        assert not request()["ok"]
        assert len(seen)==before+1 and seen[-1][0]=="/v1/chat/completions"
    mode = "slow"
    now=time.monotonic()
    assert request("cancel") == {"ok":False,"error":"Model request canceled"}
    assert time.monotonic()-now<2.5
    server.shutdown()
print("JES_MODEL_BROKER_LOOPBACK_PASS")
