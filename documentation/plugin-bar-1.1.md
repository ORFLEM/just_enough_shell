# Plugin API 1.1.0: live bar widgets

Declare API 1.1.0 in both manifests. Keep the same permanent UUID and name
in both files. Include `"api": 1` and `"enabled": true` in
`addon.plugin.json`; include `"api_request": ["bar"]` in `manifest.json`.
Set `active = true` with that UUID in the user’s named `[plugin."Name"]`
table in the external `plugins.toml`. Without `[plugins].config`, use the
legacy inline `[[plugin]]` entry with its `name` field in `config.toml`.
`bar = false` disables the bar slot without disabling the whole add-on.
Copy the UUID from the manifest, not from another plugin’s example.

Example widget under `addon.plugin.json → bar.widgets`:

```json
{
  "id": "usb-count",
  "text": "USB",
  "live": true,
  "on_click": {"action": "toggle_jwindow", "target": "devices"}
}
```

The target is a declared native Jwindow tab ID in this same add-on, or
`main` for its single Facet Jwindow view. It is not a command.
The host doesn't start a publisher or run shell commands from a widget.
The bar is informational; potentially disruptive actions belong in the
plugin's separate UI and should run only on a deliberate user action.

The plugin's own publisher writes
`$XDG_STATE_HOME/JES/plugin-bar/<uuid>.json` (defaults to
`~/.local/state/JES/plugin-bar/<uuid>.json` if XDG_STATE_HOME is unset).
Update it atomically, by renaming a temporary file in the same directory,
when state changes:

```json
{
  "widgets": {
    "usb-count": {"icon": "󰕓", "text": "2", "visible": true}
  }
}
```

A widget can also supply `icon`. A live widget without a valid snapshot
is hidden; set `visible: false` when there is nothing to show.
Legacy 1.0.0 widgets continue to support static text and sample rotation.
On API 1.1 the optional action opens the addon tab in Jwindow. The separate anchored card is a [1.2 draft feature](plugin-bar-1.2-draft.md). The native worker contract remains
[isolated native Jwindow](jwindow-native-worker.md); do not ship a compiled
shared library. The development build of `jes-cli initPlugin` scaffolds 1.2.0. For a 1.1
plugin use `"api_version": "1.1.0"` in every generated manifest.

Snapshots are capped at 16 KiB and at eight widget entries per plugin. Use a
regular file owned by the session user, not group/world writable. Symlinks and
special files are rejected. The host updates on file events rather than
polling while drawing the bar.

A runnable synthetic producer and Jwindow panel are in
[examples/live-bar-indicator](../examples/live-bar-indicator). It needs no device
access and does not unmount anything.
