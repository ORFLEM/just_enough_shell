#!/usr/bin/env python3
"""Synthetic state only: does not read or control hardware."""
import argparse
import json
import os
from pathlib import Path
import tempfile
import uuid

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("charge", type=int, help="fake battery percentage 0–100")
parser.add_argument("--case-open", action="store_true", help="emit one fresh demo OSD event")
parser.add_argument("--hide", action="store_true", help="hide the bar widget")
args = parser.parse_args()
if not 0 <= args.charge <= 100:
    parser.error("charge must be in 0–100")
root = Path(os.environ.get("XDG_STATE_HOME") or Path.home() / ".local" / "state")
directory = root / "JES" / "plugin-bar"
directory.mkdir(mode=0o700, parents=True, exist_ok=True)
target = directory / "5d2c3755-9c53-4d4d-a64f-81b31a502c72.json"
state = {"widgets": {"battery": {
    "visible": not args.hide, "text": f"{args.charge}%",
    "popup": {"title": "Case battery", "lines": [f"Charge: {args.charge}%"]}
}}}
if args.case_open:
    state["osd_event"] = {
        "id": uuid.uuid4().hex, "title": "Case opened", "body": f"Charge: {args.charge}%"
    }
with tempfile.NamedTemporaryFile(mode="w", dir=directory, delete=False) as output:
    temporary = Path(output.name)
    json.dump(state, output)
try:
    temporary.replace(target)
finally:
    temporary.unlink(missing_ok=True)
