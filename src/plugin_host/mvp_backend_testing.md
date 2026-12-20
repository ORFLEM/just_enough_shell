# Testing the MVP executable backend sandbox

This test invokes the **real** bubblewrap sandbox with a locally compiled
fixture. It never uses an installed plugin, microphone, or user file.
Use a developer host that allows unprivileged user, PID and network
namespaces. A nested CI/executor sandbox may prohibit namespace setup;
that is not a reason to run the executable outside bubblewrap.

From the JES source root on NixOS with GCC, bubblewrap,
nlohmann/json headers and glibc on PATH or in the development environment:

```bash
set -euo pipefail
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
mkdir "$tmp/fixture"
printf synthetic > "$tmp/note"
ln -s fixture "$tmp/fixture/link"
gcc -O2 src/plugin_host/mvp_backend_fixture.c -o "$tmp/fixture/fixture"
# If nlohmann/json is not on the compiler include path, supply its include
# directory in CPPFLAGS from the selected Nix development environment.
g++ -std=c++23 -O2 ${CPPFLAGS:-} -Isrc src/plugin_host/mvp_backend_test.cpp -o "$tmp/check"
# ldd is used only on the trusted fixture just compiled here.
mapfile -t roots < <(ldd "$tmp/fixture/fixture" | grep -oE '/nix/store/[^/]+' | sort -u)
"$tmp/check" "$(command -v bwrap)" "$tmp/fixture" "$tmp/note" "${roots[@]}"
```

Expected final line: `MVP_BACKEND_DEFAULT_DENY_GRANT_TIMEOUT_CRASH_PASS`.
The fixture verifies that a read works only with both the manifest request and
a host-selected read-only file descriptor, that ambient files, parent
environment, sockets and extra inherited descriptors are absent, and that
invalid entrypoints, unsupported capabilities, bad JSON, excess output,
crashes and timeouts fail closed.

## Current limits

- Backend request and reply are each a single JSON object over standard I/O.
  No shell is invoked by JES. The executable itself can be a directly
  executable script only when the trusted interpreter and its runtime
  closure are present inside the sandbox.
- The package is mounted read-only at `/plugin`; the entry is a regular
  executable basename; nested data are available relative to that directory.
  The process has 16 MiB private `/tmp` and no session sockets. Threads,
  subprocesses and sockets are not allowed by this first runner.
- `BackendPolicy::runtime_roots` is a host-selected immutable Nix runtime
  closure, not data from a plugin manifest. Do not mount an entire Nix
  store or user/system directory to satisfy a package.
- `fs.read` can expose explicit owner-approved regular-file snapshots of
  at most 1 MiB each, at `/grants/<name>`; the code does not use a path
  suggested by the plugin as authority. A manifest request alone supplies
  no descriptors. Direct write, capture, broad system scope and network
  grants are not implemented and are denied, not simulated.
