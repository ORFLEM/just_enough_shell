#!/usr/bin/env python3
"""Publish a synthetic indicator count; does not look at or modify any device."""
import argparse
import json
import os
from pathlib import Path
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("count", type=int, choices=range(100), metavar="0..99")
args = parser.parse_args()
state = Path(os.getenv("XDG_STATE_HOME", ""))
if not state.is_absolute():
    state = Path.home() / ".local/state"
root = state / "JES/plugin-bar"
root.mkdir(mode=0o700, parents=True, exist_ok=True)
uuid = "8a243800-d7f1-46c9-b965-7aba6101c784"
with tempfile.NamedTemporaryFile(dir=root, mode="w", encoding="utf-8", delete=False) as out:
    temp = Path(out.name)
    json.dump({"widgets": {"usb-count": {"icon": "󰕓", "text": str(args.count), "visible": args.count > 0}}}, out)
try:
    temp.replace(root / f"{uuid}.json")
finally:
    temp.unlink(missing_ok=True)
