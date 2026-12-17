# Plugin API 1.2.0 draft: anchored cards and event OSD

JES 1.2.0 RC includes this API as a beta. The contract is still experimental. It does not change the native worker ABI or
turn Jwindow into a popup. API 1.0 manifests stay compatible; API 1.1
retains its live widgets and optional Jwindow action. Declare 1.2.0 in both
manifests for the additions below, with the same permanent UUID and name.

## Anchored bar card

Request `bar` as before. In `addon.plugin.json → bar.widgets`, set
`"on_click":{"action":"toggle_popup"}` and declare a `popup` object with
`title` and `lines`. The user clicks that widget to open its own compact
status card. The host positions it by that widget rather than opening
Jwindow. When a live widget has a declared popup, its snapshot may update
the card with `widgets.<id>.popup`. The card is data only: it does not execute
commands, load a native view, or perform a device operation.

`toggle_jwindow` still opens the plugin's own separate Jwindow tab where
declared. Keep interactive management workflows there for this draft.

## Live rows and popup input

Add bounded icon/label rows to a card with `items`. For typed input,
require separate `popup_input` consent; preserve read-only rendering
if permission is missing. See [row format and local event transport](plugin-popup-items-draft.md).

## Event OSD

Request `osd` in the public manifest, set `"osd":{"events":true}` in
the addon manifest, and obtain the user's OSD consent (`osd = true`).
The plugin handles device events externally. To display a card on one
new event such as opening a headphone case, include a top-level
`osd_event` with an `id` and either `text` or `value` (see the
[event OSD guide](plugin-event-osd-1.2.md)) in the
[existing UUID-scoped state file](plugin-bar-1.1.md). Keep the widget
state in the same object; use one producer to atomically replace it.

Use a new ID per occurrence, not per refresh. The event is transient:
there is no queue guarantee, no display while Do Not Disturb is on,
and no replay of a stale event on startup or reauthorization.
The host suppresses duplicate events and limits their rate.
Neither device integration nor per-device hooks belong to JES core.

## Synthetic test

[Bar Events Demo](../examples/plugin-bar-events) uses no device. Copy the
folder to the configured plugins directory of a test profile. In Config v2,
add this entry to the file named by `[plugins].config` (normally
`plugins.toml`, see `jes-cli configRef plugins`):

```toml
[plugin."Bar Events Demo"]
uuid = "5d2c3755-9c53-4d4d-a64f-81b31a502c72"
active = true
osd = true
```

With JES running, execute `python3 publish.py 72` and click the new bar
widget. Run `python3 publish.py 72 --case-open` to emit a fresh event;
`python3 publish.py 72 --hide` hides the widget.
