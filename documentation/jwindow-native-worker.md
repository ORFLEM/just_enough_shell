# Isolated native Jwindow tabs

A native tab declares `native_src`, a single .c/.cc/.cpp/.cxx filename
in its plugin directory, in `jwindow` of `addon.plugin.json`.
The same layout works in a `.jes.pb` package: put the source next to the
manifest, and use the package filename without `.jes.pb` as `native_folder`.
The same explicit `allow_native` permission is required.

Use the `tabs` array to declare one or more views. See
`examples/native-jwindow`. Do not distribute prebuilt .so files;
JES builds and caches a local shared library and loads it only in the worker.

To authorize the example in the user's Config v2 `plugins.toml`:

    [plugin."native-jwindow"]
    uuid = "2d101860-8837-4e88-bf59-0624f21357c7"
    active = true
    allow_native = true
    native_folder = "native-jwindow"

Neither a manifest nor plugin settings can grant this permission. `native_folder` is the actual directory, not the display name. Legacy configuration can omit it when its name already equals the directory.
Use `jes-cli toggleJwindow addon:native-jwindow` to open it. Paths are
declared in the manifest, not in this user permission. A source build
runs the fixed JES compiler helper, not a command from the manifest.

The SDK header is `jes-native-panel.h`. Export `jes_isolated_panel_v1`.
Input is a NUL-terminated JSON object with `panel` (tab ID), `action`
(empty on open), `settings` (object), and `projectId` (read-only host-project
name; JES sends `"Just Enough Shell"`). The new JSON field does not change
the worker ABI. Return the byte count in the
provided output buffer, or a negative number on failure. Output is
`{"rows":[{"text":"Label"},{"text":"Button","action":"refresh"}]}`.
Only text and optional action IDs are accepted; JES draws the controls.
There are at most 24 rows, 384 bytes of UTF-8 per row, 48 ASCII token
characters per action, and 64 KiB in each direction.

Each request gets a new worker. Persist state explicitly if needed;
global C/C++ state does not carry across clicks. A crash, timeout or bad
result leaves the daemon alive and the tab can be reopened. Source compilation and execution are limited to 35 seconds together.
There are at most eight active worker jobs across Jwindow. There is no shell interpretation of the action or any manifest
command.

This is crash isolation, not a sandbox for hostile code: the worker
runs as your user and generally has your user's filesystem and network
permissions. Authorize only trusted code. Old manifests with `native_library` can display a migration-required
message, but JES never runs them. Port them to the source SDK.

### Source build cache

Native modules are distributed as one source file, not as a shared library.
C17 uses `cc`, C++23 uses `c++`; choose the installed toolchain with
`JES_NATIVE_CC` or `JES_NATIVE_CXX` in the daemon environment.
There are no manifest-supplied build commands or flags. The only JES SDK
header is `jes-native-panel.h`; the system compiler provides its standard headers.

JES builds on first use and reuses the result in `$XDG_CACHE_HOME/JES/native`
(default `~/.cache/JES/native`). The key includes the source, SDK and compiler
identity. A cache hit starts no compiler. Cold builds are serialized per user,
run with reduced priority, and time out without blocking JES.

### Optional interactive views

The same export also supports interactive views. Responses may include
`timeline` (up to 48 entries with bounded UTF-8 `text`, optional
`role` and `style`), `composer` (`action`, `placeholder`,
`send_label`, `enabled`, optional `value` and `revision`), or
a row `field` (`placeholder`, `value`, `password`). The host
draws and retains the editors; change the composer revision to replace its
draft. Enter sends; Shift+Enter inserts a newline.

Requests include `plugin_dir` for the worker's own resources,
`text` for submitted input (up to 4096 bytes), and the last accepted
`composer_action` when present. Optional `refresh_ms` requests bounded
refreshes with action `refresh`, while the tab is visible only.
`scroll_to_end` follows updates only near the end of the timeline.
No feature uses a process-wide plugin singleton or a plugin-specific
backend in the host. Existing text/button-only workers do not need to
change.
