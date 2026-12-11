#!/usr/bin/env python3
"""Stage app config changes, Matugen conflict removal and rollback copies.
Never edits the source config tree. Requires Python 3.11+ (tomllib).
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import tomllib

REL = {
    "foot": ("foot/foot.ini", "foot.ini"),
    "zellij": ("zellij/themes/spectralium.kdl", "spectralium.kdl"),
    "kakoune": ("kak/colors/hex_steel.kak", "hex_steel.kak"),
    "btop": ("btop/themes/matugen.theme", "matugen.theme"),
    "helix": ("helix/themes/matugen.toml", "matugen.toml"),
    "cava": ("cava/themes/your-theme", "your-theme"),
}
HEADER = re.compile(r'^\s*\[([^]]+)\]\s*(?:#.*)?$')

def matugen(text, selected):
    lines = text.splitlines(keepends=True)
    in_selected = False
    for i, line in enumerate(lines):
        match = HEADER.match(line.strip())
        if match:
            name = tuple(p.strip().strip("\"'") for p in match[1].split("."))
            in_selected = len(name) >= 2 and name[0] == "templates" and name[1] in selected
        if in_selected and line.strip() and not line.lstrip().startswith("#"):
            lines[i] = "# JES user_gen: " + line
    staged = "".join(lines)
    old = tomllib.loads(text)
    for app in selected:
        old.get("templates", {}).pop(app, None)
    if tomllib.loads(staged) != old:
        raise ValueError("Matugen config includes unsupported syntax or would change unrelated entries")
    return staged

def cava_theme(text):
    """Add only the active theme selector; retain every other setting."""
    lines = text.splitlines(keepends=True)
    colors = [i for i, line in enumerate(lines) if (m := HEADER.match(line.strip())) and m[1] == "color"]
    if len(colors) != 1:
        raise ValueError("Cava config must contain exactly one [color] section")
    begin = colors[0] + 1
    end = next((i for i in range(begin, len(lines)) if HEADER.match(lines[i].strip())), len(lines))
    active = [i for i in range(begin, end) if re.match(r'^\s*theme\s*=', lines[i])]
    if len(active) > 1:
        raise ValueError("Cava config contains multiple active color theme selectors")
    if len(active) == 1 and re.fullmatch(r"\s*theme\s*=\s*['\"]your-theme['\"]\s*(?:[#;].*)?", lines[active[0]].strip()):
        return text
    if active:
        lines[active[0]] = "; JES user_gen: " + lines[active[0]]
    lines.insert(begin,"theme = 'your-theme'\n")
    return "".join(lines)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--config", type=Path, required=True, help="Original config directory, read-only")
    parser.add_argument("--generated", type=Path, required=True, help="JES_external with light/dark/current")
    parser.add_argument("--stage", type=Path, required=True, help="New directory for staging and rollback")
    parser.add_argument("--app", action="append", choices=REL, help="Repeat to limit selected apps (default initial three)")
    a = parser.parse_args()
    source, state, stage = (v.resolve() for v in (a.config, a.generated, a.stage))
    if stage == source or stage.is_relative_to(source) or stage.is_relative_to(state):
        parser.error("--stage must be outside the supplied config and generated directories")
    targets = set(a.app or ("foot", "zellij", "kakoune"))
    for k in targets:
        target = state/"current"/REL[k][1]
        if not target.is_file() or "\n" in str(target) or "\r" in str(target):
            raise SystemExit(f"missing or invalid generated asset for {k}: {target}")
    items = {"matugen/config.toml": matugen((source/"matugen/config.toml").read_text(), targets)}
    for k in targets:
        rel, asset = REL[k]
        asset = state/"current"/asset
        items[rel] = asset
    if "cava" in targets:
        items["cava/config"] = cava_theme((source/"cava/config").read_text())
    stage.mkdir(mode=0o700,parents=True,exist_ok=False)
    manifest = {}
    for rel, item in sorted(items.items()):
        origin, staged, backup = source/rel, stage/"config"/rel, stage/"rollback"/rel
        backup.parent.mkdir(parents=True,exist_ok=True)
        staged.parent.mkdir(parents=True,exist_ok=True)
        before = None
        if origin.exists() or origin.is_symlink():
            if origin.is_symlink():
                backup.symlink_to(origin.readlink())
                before = {"symlink": str(origin.readlink())}
            else:
                shutil.copy2(origin,backup)
                before = {"sha256":hashlib.sha256(origin.read_bytes()).hexdigest()}
        manifest[rel] = {"original": before, "staged": str(staged), "rollback": str(backup) if before else None}
        if isinstance(item, Path):
            staged.symlink_to(item)
        else:
            staged.write_text(item)
            if origin.is_file():
                staged.chmod(origin.stat().st_mode & 0o777)
    (stage/"manifest.json").write_text(json.dumps(manifest,indent=2)+"\n")
    for rel in manifest:
        print(rel)
if __name__ == "__main__":
    main()
