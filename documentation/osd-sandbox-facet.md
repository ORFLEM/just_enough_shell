# Passive Facet content for event OSD (Plugin API 1.3.0-beta.2)

This extends the [event OSD format](plugin-event-osd-1.2.md); it does not
replace the 1.2 JSON rendering path. The validated event still owns the
fallback text or percentage. JES owns position, width, the existing
16 px compact row, the 2.5 s deadline, the DND and rate limits, and
priority of volume/brightness. The viewer cannot capture mouse/keyboard
or open its own surface.

The package requests `osd` in its public 1.3.0-beta.2 `manifest.json`.
Both manifests use the same name/UUID; the local plugin record must
activate that exact UUID and set `osd = true`. The add-on manifest
uses `api: 1` and `api_version: "1.3.0-beta.2"`:

```json
"osd": {"events": true, "source": "notify.facet", "view": "Notice"}
```

The source is a regular package-root Facet file. The view receives the
usual geometry arguments for the fixed 208 × 14 px content slot, and
`state.event = {id, text, title, body, value}`. An absent value is null;
absent text fields are empty. The snapshot cannot supply a source,
change dimensions, or override host policy.

```facet
let [ JES.spectralium as S, JES.dycon as D ] in
view Notice(width, height, pad, gap, font) {
  S.Rectangle(width: width, height: height, color: "bg2") {
    D.Icon(name: "check", size: 12, place: { x: 0, y: 1 })
    S.Text(text: state.event.text, size: font, max_lines: 1,
           max_width: width - 18, place: { x: 18, y: 0 })
  }
}
```

Supported output is passive ink only: Rectangle, Text, Clip, Dycon Icon
and Volume; at most 16 nodes. Editors, focus, scroll, Preview, buttons,
callbacks and backend actions aren't available in this surface. JES
doesn't start a package backend or expose file, model, clipboard, camera
or microphone grants here, regardless of grants on other surfaces.

Until the sandboxed view renders, the normal JSON row appears. An
unavailable sandbox or invalid scene leaves that fallback in place
and blocks the offending view version from automatic retries. These
conditions do not delay the OSD deadline or disable a working view
of the same plugin in another surface.
