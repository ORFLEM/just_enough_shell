#!/usr/bin/env python3
"""Reload the same user's btop instances reading the linked active JES theme."""
import os
from pathlib import Path
import re
import shutil
import signal
import sys

def config_home(env):
    home = Path(env.get("HOME") or "/")
    override = Path(env.get("XDG_CONFIG_HOME") or ".")
    return (override if override.is_absolute() else home/".config").resolve()

def main():
    active = os.environ.get("JES_THEME_FILE")
    binary = shutil.which("btop")
    if not active or not binary or not hasattr(os,"pidfd_open") or not hasattr(signal,"pidfd_send_signal"):
        # Fail safely rather than signal unverified PIDs on old platforms.
        return 0
    active = Path(active).resolve()
    exe = Path(binary).resolve()
    uid = os.getuid()
    cfg_home = config_home(os.environ)
    config = cfg_home/"btop/btop.conf"
    try:
        # Keep custom users' other btop themes and app profiles out of scope.
        matches = re.findall(r'^\s*color_theme\s*=\s*"([^"]+)"\s*$',config.read_text(),re.M)
        if len(matches) != 1:
            return 0
        path = Path(matches[0]).expanduser()
        if path.is_absolute():
            theme = path
        elif path.name == str(path):
            theme = cfg_home/"btop/themes"/path
            if theme.suffix != ".theme":
                theme = theme.with_suffix(".theme")
        else:
            return 0
        if theme.resolve() != active or not active.is_file():
            return 0
    except (OSError,ValueError):
        return 0
    events = 0
    for p in Path("/proc").iterdir():
        if not p.name.isdigit():
            continue
        try:
            if p.stat().st_uid != uid or (p/"comm").read_text().strip() != "btop":
                continue
            with open_pidfd(int(p.name)) as fd:
                if Path((p/"exe").readlink()) != exe:
                    continue
                args = (p/"cmdline").read_bytes().split(b"\0")[1:]
                if any(a in (b"-c",b"--config",b"--themes-dir") or
                       a.startswith((b"-c",b"--config=",b"--themes-dir=")) for a in args):
                    continue
                penv = {}
                for line in (p/"environ").read_bytes().split(b"\0"):
                    k, sep, v = line.partition(b"=")
                    if sep and k in (b"HOME",b"XDG_CONFIG_HOME"):
                        penv[os.fsdecode(k)] = os.fsdecode(v)
                if config_home(penv) == cfg_home:
                    signal.pidfd_send_signal(fd,signal.SIGUSR2)
                    events += 1
        except (OSError,ValueError):
            continue
    if events:
        print(f"btop: reloaded {events} matching instance(s)",file=sys.stderr)
    return 0

class open_pidfd:
    def __init__(self,pid):
        self.fd = os.pidfd_open(pid)
    def __enter__(self):
        return self.fd
    def __exit__(self,*_):
        os.close(self.fd)

if __name__ == "__main__":
    sys.exit(main())
