#!/usr/bin/env python3
"""Exercise the API only: fake items, no SNI, D-Bus or real device actions."""
from base64 import b64encode
import json
import os
from pathlib import Path
import socket
import stat
import tempfile

UUID = "00d687cb-39d2-479a-8f77-c7c865516573"
runtime = Path(os.environ["XDG_RUNTIME_DIR"])
endpoints = runtime / "jes-plugin-popup-input"
endpoints.mkdir(mode=0o700, exist_ok=True)
metadata = endpoints.lstat()
if (not stat.S_ISDIR(metadata.st_mode) or metadata.st_uid != os.getuid()
        or metadata.st_mode & 0o077):
    raise SystemExit("refusing a non-private endpoint directory")
endpoint = endpoints / (UUID + ".sock")

state = Path(os.environ.get("XDG_STATE_HOME") or Path.home() / ".local/state")
feed = state / "JES/plugin-bar"
feed.mkdir(parents=True, mode=0o700, exist_ok=True)
snapshot = feed / (UUID + ".json")

def icon(rgb):
    pixels = bytes((*rgb, 255)) * 144
    return {"width": 12, "height": 12, "rgba": b64encode(pixels).decode("ascii")}

def row(id_, label, rgb, actions):
    return {"id": id_, "label": label, "icon": icon(rgb), "actions": actions}

def publish(rows):
    payload = {"widgets": {"items": {"text": "Items", "visible": True,
        "popup": {"title": "Popup Items Demo", "lines": [], "items": rows}}}}
    with tempfile.NamedTemporaryFile(mode="w", dir=feed, delete=False) as output:
        temporary = Path(output.name)
        json.dump(payload, output)
    try:
        temporary.replace(snapshot)
    finally:
        temporary.unlink(missing_ok=True)

home_rows = [
    row("alpha", "Demo player", (240, 126, 62), ["click", "right_click", "middle_click", "scroll"]),
    row("beta", "Demo sync", (40, 174, 132), ["click"]),
]
menu_rows = [
    row("one", "Mock menu action", (180, 122, 224), ["click"]),
    row("back", "Back to apps", (100, 145, 202), ["click"]),
]

with socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM) as receiver:
    # Bind directly without replacing an existing socket.
    old_mode = os.umask(0o177)
    try:
        receiver.bind(str(endpoint))
    finally:
        os.umask(old_mode)
    try:
        os.chmod(endpoint, 0o600)
        publish(home_rows)
        while True:
            try:
                event = json.loads(receiver.recv(512))
            except (UnicodeDecodeError, ValueError):
                continue
            if (not isinstance(event, dict) or event.get("api") != 1
                    or event.get("widget") != "items"):
                continue
            print(json.dumps(event), flush=True)
            if event.get("item") == "alpha" and event.get("action") == "right_click":
                publish(menu_rows)
            elif event.get("item") == "back" and event.get("action") == "click":
                publish(home_rows)
    except KeyboardInterrupt:
        pass
    finally:
        endpoint.unlink(missing_ok=True)
