# JES Plugin API 1.3.0-beta.2

This API will stay in beta while the sandbox contract is tested. Use
`1.3.0-beta.2` for new manifests. Existing `1.3.0-beta.1` and local MVP
`1.3.0` packages still use the sandbox; versions must match across each
package’s manifests. The JES CalVer is independent.

This is a test API, not a change to the installed profile or the legacy 1.0–1.2 loader.
Old packages keep their old rights and execution model; they are not retroactively sandboxed.
Jwindow's left navigation is unchanged.

## Package and UI

`manifest.json` declares the package identity, `api_version: "1.3.0-beta.2"`,
optional `backend: {"entry":"backend"}` and an `api_request` array. The
backend is a packaged executable, not a shell command. `addon.plugin.json`
declares the same identity/API and `jwindow: {"source":"entry.facet","view":"Panel"}`.
There is no per-view renderer flag. A pure Facet view does not need a backend
or any grants. Spectralium and Dycon are normal Facet imports. The experimental loader
uses the surfaces listed below and never falls back to the legacy in-process loader.

JES sends source, dimensions, configuration and state to a bounded Facet
process. On input it sends an event from its current scene; returned actions
are passed to the distinct backend process. JES replays only the validated
widget tree, never arbitrary backend drawing code. The evaluator does not
receive the backend's resource grants. The two processes do not see host
desktop sockets or the user's normal home.

`actions.call("name", payload)` emits one named action per event.
The backend reads a single JSON object on stdin, e.g.
`{"action":"increment","payload":null,"state":{"count":0}}`,
and emits `{"state":{"count":1}}` on stdout. `init` is reserved for the
first snapshot. Keep actions short: this first implementation uses bounded
request/response processes, not a long-lived streaming or audio service.
A replacement executable needs only the same data contract, not a C++ ABI.

## Permissions and faults

The Nix package depends on Bubblewrap and embeds its trusted executable
path at build time. There is no runtime environment setting, plugin
manifest key or TOML setting for the sandbox executable.

- Nothing is granted merely by appearing in `api_request`. In the first Nix
  test build `fs.read` can expose a snapshot of one locally chosen regular
  file. The owner sets `mvp_read_file` to an absolute path in that plugin's
  existing `plugins.toml` record. The backend sees only `/grants/selected`,
  read-only. The Facet process does not see that file or its host path.
- File writes, arbitrary host network and device sockets, capture from the
  microphone/camera/screen, and arbitrary host commands are **not implemented
  grants**. Declaring them does not grant access. A future host broker can give
  only the selected resource/session after explicit consent; it must not
  fall back to mounting HOME or exposing the session bus.
- The first backend fixture is a self-contained executable. A production
  runtime with external dependencies needs a trusted, explicitly scoped runtime
  closure; the manifest cannot nominate arbitrary host mount paths.
- If the runner cannot create its sandbox, it fails closed. Invalid Facet
  evaluation, invalid scene, failed backend or a timeout is isolated to the tab.
  A quarantine marker in JES's local state prevents automatic relaunch of that
  package revision; it does not affect neighboring packages or the rest of JES.
  Replace a broken package with a corrected revision before testing again.

The separate BonsaiChat Facet demonstration is not Astra's plugin. Its
offline response fixture is not a connection to a language model. To choose
a real local server, the owner can explicitly set `mvp_model_port` in that
plugin's local TOML record. The package must also request `model.chat`.
Only a click or submit can activate the host broker. It accepts text turns,
uses plain HTTP to literal 127.0.0.1 at the selected port and only POSTs
to `/v1/chat/completions`. It uses no redirects, proxies, keys or model tool
calls; results are returned as data. The plugin itself gets no network socket.
This path is non-streaming and an abandoned request is stopped on the client
side; it does not promise to cancel computation inside the model server.

The separate [local service broker](plugin-local-service-beta.md) supports
bounded streaming with an explicitly approved local operation.

## Rendering surfaces

The same experimental package can define `source` and `view` for a Jwindow
tab, `center.plugin.json → tiles[]`, a bar widget's `popup`, or
`launcher` in `addon.plugin.json`. Set `on_click.action` to
`toggle_popup` to open the bar popup. In Launcher the Facet view fills only
the addon's results pane; the host retains the chrome and navigation.
Facet and the optional backend use the same sandbox and permission model,
with separate view state on each surface.

### Jwindow size and Scroll

For sandbox Jwindow views, optional `width` and `height` in the
`jwindow` object are preferred **outer window** dimensions in logical pixels.
Missing dimensions use the available monitor space. The shell clamps the
size to the work area after its active bar and screen insets. Navigation stays
on the left; `view Panel(width, height, pad, gap, font)` receives the actual
available **content** size, excluding the tabs and chrome. Old non-sandbox
views and the other surfaces retain their existing placement and sizes.

```facet
S.Scroll(tag: "history", width: width, height: height,
         scrollbar: true, follow_end: true, scroll_to_end: state.jump_to_latest) {
    // Render history rows here.
}
```

- `follow_end: true` starts at the end and follows new content only when the
  user was at or near the previous bottom. If they scroll up, their offset is
  kept until they return to the bottom.
- `scroll_to_end` is an optional non-negative integer revision (start it at
  zero, increment on an explicit “jump to latest” action). A new revision
  moves only that Scroll to its bottom once. Leaving both properties out keeps
  ordinary wheel scrolling. Use a stable, unique `tag` per view.

The scroll API does not expose offsets in other plugins or other surfaces.
Set `scrollbar: true` to reserve a narrow draggable vertical rail. It shares
the Wallpaper Picker thumb and its 3-pixel end insets. For custom layouts
`S.ScrollBar(width, height, vertical, viewport, value, maximum)` supports
either axis (`vertical: false` for horizontal); use `on_change` to receive
the new value after a thumb drag. `S.Slider` is a separate 0–100 control:
horizontal increases to the right, vertical increases upward. Plugin
Center still has seven rows and three columns. The shell positions and clips
each pane, tile or popup; plugins cannot create additional shell surfaces.

An anchored Facet popup is read-only unless `popup_input` is requested in
the public manifest and enabled for the same UUID in the local plugin config.
Existing JSON cards, launcher tabs and bar snapshots retain their previous
behavior. An event OSD can additionally declare `source` and `view` under
`osd`: it is a passive Facet display of `state.event`, with no input,
backend, or resource grants. The host still controls placement, timing,
clipping and event consent. Built-in shell views still use their separately
built trusted Facet. This does not introduce an arbitrary window or a desktop
widget API.

[Facet surfaces test](../examples/sandbox-facet-surfaces) is a pure Facet
package exercising each plugin surface without an executable or media grant.
