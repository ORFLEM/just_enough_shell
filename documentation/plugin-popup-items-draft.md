# Plugin API 1.2 draft: live rows in an anchored card

Use one carousel widget for an entire list (for example a plugin's tray).
The widget keeps the existing anchored card contract and can send
`items` in its declared popup and live snapshots. Each row has a stable
`id`, a single-line `label`, optional `icon` and optional explicit
`actions`. A status card with just `title` and `lines` still works.

Each icon is data only: `{"width":16,"height":16,"rgba":"..."}`.
Dimensions must be integers in 1–16 and `rgba` is standard padded
base64 for exactly width × height × 4 bytes, row-major RGBA8.
A short glyph string is also accepted as a fallback. The host does not read a file, load an SVG or accept a URL here.
The existing 16 KiB snapshot cap applies, and the card has at most
eight item rows. The publisher can replace the rows as items change.

For input request both `bar` and `popup_input` in the public manifest.
Grant `popup_input = true` explicitly in the active `[plugin."Name"]` table
in `plugins.toml`, with the matching UUID. Without consent the labels and icons
are read-only.
The allowed events are `click`, `right_click`, `middle_click` and
`scroll`. Declare only the actions the row handles.

The publisher binds a private Unix datagram socket:
```text
$XDG_RUNTIME_DIR/jes-plugin-popup-input/<uuid>.sock
```
The parent directory is owned by the session user, mode 0700, and the
socket is session-user-owned mode 0600. The host writes data only,
does not start the process, and never waits on the recipient:

```json
{"api":1,"widget":"items","item":"alpha","action":"right_click","delta":0}
```

Scroll has a nonzero signed delta in −120..120; other events use 0.
Events are best-effort, not a durable command queue. With no listener
or a full socket buffer they are dropped. This is a local same-user
integration, not isolation from other software running as that user.
The plugin owns the meaning of item IDs and verifies it before acting.

For a context menu the producer can replace the current list with
menu rows and add a Back row. JES does not acquire a D-Bus name, interpret
SNI/DBusMenu, invoke shell commands or resolve desktop app icons.
[Popup Items Demo](../examples/popup-items-demo) provides only a fake list
and menu so the API can be tested without touching real applications.
