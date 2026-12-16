# Plugin API 1.2: event OSD

This is a short, text-only OSD, not a notification history, shell hook, or an anchored popup.
JES does not implement device-specific events. A separate producer detects changes such as an
earbud case opening and chooses the text it wants to show. JES does not start that producer.

Both manifests must declare `"api_version":"1.2.0"` and the same `name` and `uuid`.
In the public `manifest.json`, request `"osd"` in `api_request`. In
`addon.plugin.json`, set `"enabled":true` and `"osd":{"events":true}`.
The user's active `[[plugin]]` record must explicitly match the UUID and contain
`osd = true`. Name fallback alone does not grant event access; bar permission is separate.

Publish the merged snapshot by renaming a temporary file in
`${XDG_STATE_HOME:-$HOME/.local/state}/JES/plugin-bar/` over `<uuid>.json`.
An example from a synthetic producer:

```json
{
  "widgets": {"battery": {"text":"70%", "visible":true}},
  "osd_event": {"id":"case-open-81", "title":"Earbuds", "body":"Case open · 70%"}
}
```

Omit `widgets` for an event-only producer; for mixed plugins, preserve unrelated widget
entries on every write. The snapshot is last-value-wins, not a queue. Retain the most recent
event ID on ordinary updates or remove the event field; do not generate a new ID unless
there is an actual new event. The ID is 1–64 ASCII letters, digits, dot, underscore or
hyphen; title is 1–80 UTF-8 bytes and body 1–240 bytes. Use plain single-line text without
control characters. The event object has exactly those three fields, no icons or actions.
JES accepts regular files owned by the current user, not group-/world-writable, up to 16 KiB.

A snapshot already present at startup or opt-in is treated as baseline state. Duplicate IDs
are dropped (latest 128 remembered per enabled producer). DND drops events rather than
deferring them. Event producers are limited to one displayed event per UUID per 3 seconds
and one event globally per 750 ms; superseded or throttled events are not replayed.
Revoking consent hides the producer's OSD. Built-in volume/backlight indicators are unchanged.
