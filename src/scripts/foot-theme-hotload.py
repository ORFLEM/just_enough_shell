#!/usr/bin/env python3
"""Refresh the current Spectralium colors in this user's Foot terminals only."""
import os
from pathlib import Path
import re
import stat

mode = os.environ.get("JES_THEME_MODE")
filename = os.environ.get("JES_THEME_FILE")
if mode not in ("light", "dark") or not filename:
    raise SystemExit("Foot hotload: missing active theme values")
colors = {}
section = ""
for line in Path(filename).read_text().splitlines():
    line = line.strip()
    if line.startswith("[") and line.endswith("]"):
        section = line[1:-1]
    elif section == f"colors-{mode}" and "=" in line:
        key, value = (x.strip() for x in line.split("=", 1))
        if re.fullmatch(r"#?[0-9a-fA-F]{6}", value):
            colors[key] = "#" + value.removeprefix("#")
codes = {"foreground":"10", "background":"11", "selection-background":"17", "selection-foreground":"19"}
commands = [(code, colors[key]) for key,code in codes.items() if key in colors]
for i in range(16):
    key = f"regular{i}" if i < 8 else f"bright{i-8}"
    if key in colors:
        commands.append((f"4;{i}", colors[key]))
if not commands or "background" not in colors or "foreground" not in colors:
    raise SystemExit("Foot hotload: invalid active colors")
payload = "".join(f"\x1b]{code};{value}\x1b\\" for code,value in commands).encode("ascii")
uid = os.getuid()
sent = set()
for process in Path("/proc").iterdir():
    if not process.name.isdecimal():
        continue
    try:
        if process.stat().st_uid != uid or (process/"comm").read_text().strip() != "foot":
            continue
        # Same Wayland session only, including Foot's server process.
        environ = (process/"environ").read_bytes().split(b"\0")
        for key in ("XDG_RUNTIME_DIR", "WAYLAND_DISPLAY"):
            val = os.environ.get(key)
            if val and os.fsencode(key+"="+val) not in environ:
                break
        else:
            for info in (process/"fdinfo").iterdir():
                try:
                    match = re.search(r"^tty-index:\s*(\d+)$",info.read_text(),re.M)
                    if not match:
                        continue
                    dest = Path("/dev/pts")/match[1]
                    fd = os.open(dest, os.O_WRONLY|os.O_NOCTTY|os.O_NONBLOCK|os.O_NOFOLLOW)
                    try:
                        s=os.fstat(fd)
                        if stat.S_ISCHR(s.st_mode) and s.st_uid == uid and s.st_rdev not in sent:
                            if os.write(fd,payload)==len(payload):
                                sent.add(s.st_rdev)
                    finally:
                        os.close(fd)
                except OSError:
                    continue
    except OSError:
        continue
print(f"[user_gen:Foot] refreshed {len(sent)} terminal(s)")
