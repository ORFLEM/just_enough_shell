"""Integration fixture for the actual bar loader; no plugin code is executed."""
import json
import os
from pathlib import Path
import stat
import subprocess
import sys
import tempfile
import zipfile


def run(binary, scripts):
    with tempfile.TemporaryDirectory(prefix="jes-bundle-test-") as tmp:
        base = Path(tmp)
        root = base / "plugins"
        root.mkdir()
        cache = base / "cache"
        def files(name, uid):
            public = {"name": name, "uuid": uid, "api_version": "1.2.0", "api_request": ["bar"]}
            addon = public | {"api": 1, "enabled": True,
                             "jwindow": {"native_src": "panel.c", "tabs": [{"id": "main", "title": name}]},
                             "bar": {"widgets": [{"id": "marker", "text": name,
                                 "on_click": {"action": "toggle_popup"},
                                 "popup": {"title": name, "lines": ["Fixture"]}}]}}
            return {"manifest.json": json.dumps(public), "addon.plugin.json": json.dumps(addon), "panel.c": "/* fixture */"}
        pack = files("Packed", "11111111-2222-4333-8444-555555555555")
        folder = files("Folder", "99999999-2222-4333-8444-555555555555")
        with zipfile.ZipFile(root / "packed.jes.pb", "w") as archive:
            for n, data in pack.items():
                archive.writestr(n, data)
        for directory in ("folder", "packed"):
            (root / directory).mkdir()
            for n, text in folder.items():
                (root / directory / n).write_text(text)
        with zipfile.ZipFile(root / "invalid.jes.pb", "w") as archive:
            for n, data in pack.items():
                archive.writestr(n, data)
            special = zipfile.ZipInfo("invalid-link")
            special.create_system = 3
            special.external_attr = (stat.S_IFLNK | 0o777) << 16
            archive.writestr(special, "panel.c")
        env = os.environ | {"XDG_CACHE_HOME": str(cache)}
        subprocess.run([binary, str(root), scripts], env=env, check=True)
        result = json.loads(subprocess.check_output(
            [sys.executable, "-B", str(Path(scripts) / "plugin_bundle.py"), str(root),
             str(cache / "JES/runtime-bundles")], env=env))
        assert len(result) == 1 and Path(result[0]).name == "packed"
        print("Bundle, folder flag, duplicate priority, permission, and invalid package: OK")


if __name__ == "__main__":
    run(*sys.argv[1:])
