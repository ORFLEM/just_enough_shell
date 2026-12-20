#!/usr/bin/env python3
"""Stage data from JES plugin packages. No code in a package is run here."""
import hashlib
import io
import json
import os
from pathlib import Path
import re
import shutil
import stat
import sys
import tempfile
import zipfile

NAME = re.compile(r"[A-Za-z0-9_.-]{1,80}\Z")
UUID = re.compile(r"[0-9a-fA-F]{8}(?:-[0-9a-fA-F]{4}){3}-[0-9a-fA-F]{12}\Z")
LIMIT = 16 * 1024 * 1024
MANIFEST_LIMIT = 16 * 1024
FORMAT = b"mvp-exec-3-jes-runtime-bundle-v1\0"


def read_archive(path):
    flags = os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW
    with os.fdopen(os.open(path, flags), "rb") as stream:
        file = os.fstat(stream.fileno())
        if not stat.S_ISREG(file.st_mode) or file.st_size > LIMIT:
            raise ValueError("not a regular package or package too large")
        data = stream.read(LIMIT + 1)
        if len(data) > LIMIT:
            raise ValueError("package too large")
        return data


def members(z, name):
    infos = z.infolist()
    if not infos or len(infos) > 512 or sum(i.file_size for i in infos) > LIMIT:
        raise ValueError("package limits exceeded")
    entries = {}
    for i in infos:
        raw = i.orig_filename
        parts = tuple(raw.removesuffix("/").split("/"))
        mode = stat.S_IFMT(i.external_attr >> 16)
        if (len(parts) > 12 or any(x in ("", ".", "..") for x in parts) or
                len(raw) > 512 or "\\" in raw or any(ord(c) < 32 or ord(c) == 127 for c in raw) or
                mode not in (0, stat.S_IFDIR if i.is_dir() else stat.S_IFREG) or
                i.flag_bits & 1 or parts in entries):
            raise ValueError("invalid or duplicate package path")
        entries[parts] = i
    prefix = () if ("manifest.json",) in entries else (name,)
    if (prefix + ("manifest.json",)) not in entries:
        raise ValueError("missing package manifest")
    if prefix and any(p[:1] != prefix for p in entries):
        raise ValueError("unexpected files outside package directory")
    for p in entries:
        if any(parent in entries and not entries[parent].is_dir()
               for parent in (p[:n] for n in range(1, len(p)))):
            raise ValueError("package file is used as a directory")
    return prefix, entries


def identity(z, prefix, entries):
    def manifest(name):
        i = entries[prefix + (name,)]
        if i.is_dir() or i.file_size > MANIFEST_LIMIT:
            raise ValueError("invalid manifest size")
        result = json.loads(z.read(i))
        if not isinstance(result, dict):
            raise ValueError("invalid manifest")
        return result

    public = manifest("manifest.json")
    uuid, name = public.get("uuid"), public.get("name")
    if not isinstance(uuid, str) or not UUID.fullmatch(uuid) or not isinstance(name, str) or not name.strip():
        raise ValueError("package requires a name and a UUID")
    executable = None
    if public.get("api_version") in ("1.3.0-beta.2", "1.3.0-beta.1", "1.3.0") and "backend" in public:
        backend = public["backend"]
        entry = backend.get("entry") if isinstance(backend, dict) else None
        if not isinstance(entry, str) or not NAME.fullmatch(entry) or entry in (".", ".."):
            raise ValueError("invalid backend entry")
        executable = prefix + (entry,)
        if executable not in entries or entries[executable].is_dir():
            raise ValueError("missing backend entry")
    for entry in ("addon.plugin.json", "center.plugin.json"):
        if prefix + (entry,) not in entries:
            continue
        addon = manifest(entry)
        if (addon.get("uuid"), addon.get("name"), addon.get("api_version")) != (
                uuid, name, public.get("api_version")):
            raise ValueError(f"{entry} identity differs from manifest.json")
    return executable


def private_dir(path, create=True):
    if create:
        path.mkdir(mode=0o700, parents=True, exist_ok=True)
    s = path.lstat()
    if not stat.S_ISDIR(s.st_mode) or s.st_uid != os.getuid() or s.st_mode & 0o077:
        raise ValueError("runtime bundle cache must be private")


def stage(path, cache):
    name = path.name.removesuffix(".jes.pb")
    if not NAME.fullmatch(name) or name in (".", ".."):
        raise ValueError("invalid package name")
    data = read_archive(path)
    key = hashlib.sha256(FORMAT + data).hexdigest()
    directory = cache / key
    private_dir(directory)
    dest = directory / name
    # The final directory is published atomically only after validation.
    if dest.exists():
        private_dir(dest, create=False)
        return dest
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        prefix, entries = members(z, name)
        executable = identity(z, prefix, entries)
        with tempfile.TemporaryDirectory(prefix=".prepare-", dir=directory) as tmp:
            work = Path(tmp) / name
            work.mkdir(mode=0o700)
            for parts, i in entries.items():
                target = work.joinpath(*parts[len(prefix):])
                if i.is_dir():
                    target.mkdir(parents=True, exist_ok=True)
                    continue
                target.parent.mkdir(parents=True, exist_ok=True)
                with z.open(i) as source, target.open("xb") as out:
                    shutil.copyfileobj(source, out, length=65536)
                if parts == executable:
                    target.chmod(0o700)
            try:
                work.rename(dest)
            except OSError:
                private_dir(dest, create=False)
    return dest


def main():
    os.umask(0o077)
    root = Path(sys.argv[1])
    cache = Path(sys.argv[2])
    if not root.is_dir():
        print("[]")
        return
    private_dir(cache)
    result = []
    # Bound startup work even when the directory contains many packages.
    from itertools import islice
    for path in sorted(islice(root.glob("*.jes.pb"), 64)):
        try:
            result.append(str(stage(path, cache)))
        except (OSError, ValueError, KeyError, RuntimeError, NotImplementedError, zipfile.BadZipFile) as e:
            print(f"[plugins] rejected {path.name!r}: {e}", file=sys.stderr)
    print(json.dumps(result))


if __name__ == "__main__":
    main()
