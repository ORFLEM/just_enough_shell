#!/usr/bin/env python3
"""JES user_gen after_publish hook: publish session appearance, keep the selected Qt style."""
import os
from pathlib import Path
import re
import stat
import subprocess
import sys
import tempfile

MANAGED_GTK = {"adw-gtk3", "adw-gtk3-light", "adw-gtk3-dark"}
GTK_SCHEMA = "org.gnome.desktop.interface"

def warn(message):
    print(f"jes-desktop-mode: {message}", file=sys.stderr)

def ini_section(text, group):
    headers = list(re.finditer(r"(?m)^[ \t]*\[([^\]\r\n]+)\][ \t]*\r?$", text))
    for n, match in enumerate(headers):
        if match[1] == group:
            return match.end(), headers[n+1].start() if n+1 < len(headers) else len(text)
    return None

def key_pattern(key):
    return re.compile(r"(?m)^([ \t]*" + re.escape(key) + r"[ \t]*=[ \t]*)([^\r\n]*?)([ \t]*)(?=\r?$)")

def get_ini(text, group, key):
    bounds = ini_section(text, group)
    if bounds:
        result = key_pattern(key).search(text, *bounds)
        return result[2].strip() if result else None
    return None

def edit_gtk4(path, theme, mode):
    if path.is_symlink() or not path.is_file():
        return
    before = path.read_bytes().decode("utf-8")
    group = "Settings"
    bounds = ini_section(before, group)
    if not bounds or get_ini(before, group, "gtk-theme-name") not in MANAGED_GTK:
        return
    lo, hi = bounds
    body = before[lo:hi]
    newline = "\r\n" if "\r\n" in before else "\n"
    for key, value in {"gtk-theme-name": theme,
                       "gtk-application-prefer-dark-theme": "1" if mode == "dark" else "0"}.items():
        pattern = key_pattern(key)
        if pattern.search(body):
            body = pattern.sub(lambda m: m[1]+value+m[3], body)
        else:
            body = body + ("" if body.endswith("\n") else newline) + key + "=" + value + newline
    after = before[:lo]+body+before[hi:]
    if before == after:
        return
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as out:
        candidate = Path(out.name)
        try:
            os.fchmod(out.fileno(), stat.S_IMODE(path.stat().st_mode))
            out.write(after.encode("utf-8"))
            out.close()
            os.replace(candidate, path)
        finally:
            candidate.unlink(missing_ok=True)

def gsettings(*args):
    return subprocess.run(["gsettings", *args], check=True, text=True, capture_output=True, timeout=7).stdout.strip()

def gsettings_set(key, value):
    if gsettings("get", GTK_SCHEMA, key).strip("'") != value:
        gsettings("set", GTK_SCHEMA, key, value)

def sync_gtk(config, mode):
    theme = "adw-gtk3-dark" if mode == "dark" else "adw-gtk3"
    gsettings_set("color-scheme", "prefer-" + mode)
    current_theme = gsettings("get", GTK_SCHEMA, "gtk-theme").strip("'")
    if current_theme in MANAGED_GTK:
        gsettings_set("gtk-theme", theme)
    edit_gtk4(config / "gtk-4.0" / "settings.ini", theme, mode)

def refresh_qtct(config):
    for tool in ("qt5ct", "qt6ct"):
        cfg = config / tool / (tool + ".conf")
        if not cfg.is_file():
            continue
        data = cfg.read_text(encoding="utf-8")
        group = "Appearance"
        if get_ini(data, group, "custom_palette") != "true":
            continue
        raw = get_ini(data, group, "color_scheme_path") or ""
        selected = Path(os.path.expanduser(os.path.expandvars(raw.strip('"'))))
        managed = config / tool / "colors" / "matugen.conf"
        if selected != managed or not managed.is_file():
            continue
        # qtct's watcher observes its config directory, not colors/matugen.conf.
        # Trigger it without editing qtct.conf, changing its style, or restarting apps.
        with tempfile.NamedTemporaryFile(prefix=".jes-theme-reload-", dir=cfg.parent):
            pass

def main():
    mode = os.getenv("JES_THEME_MODE")
    if mode not in ("light", "dark"):
        warn("JES_THEME_MODE must be light or dark")
        return 2
    config = Path(os.environ.get("XDG_CONFIG_HOME") or Path.home() / ".config")
    failed = False
    for name, operation in (("GTK", lambda: sync_gtk(config, mode)),
                            ("Qt", lambda: refresh_qtct(config))):
        try:
            operation()
        except (OSError, UnicodeError, subprocess.SubprocessError) as exc:
            detail = getattr(exc, "stderr", None) or str(exc)
            warn(f"{name}: {detail.strip()}")
            failed = True
    return int(failed)

if __name__ == "__main__":
    sys.exit(main())
