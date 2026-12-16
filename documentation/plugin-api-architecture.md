# Plugin API: host and add-on responsibilities

| Part | JES host | Add-on |
| --- | --- | --- |
| Bar | Keeps one bounded carousel. Renders validated UUID-scoped snapshots and acts on file events. | Publishes display data; owns collection, device discovery and updates. |
| Anchored card (1.2 draft) | Positions and clips a small card at a visible widget. Renders optional icon/label rows. | Chooses row contents, IDs and which actions each row handles. |
| Row input (1.2 draft) | Checks UUID consent and the current card/row. Sends one nonblocking local datagram for allowed input. | Receives input and decides what it means; handles SNI/DBusMenu in its own process if needed. |
| Event OSD (1.2 draft) | Reuses the snapshot watch and OSD surface. Checks consent, deduplicates, rate-limits and respects DND. | Detects events and publishes title/body. No replay or delivery guarantee. |
| Jwindow | Remains an independent surface. Native panels use the separate source-built worker and existing ABI. | Owns detailed UI, settings and optional processing. |

The host does not run manifest commands, start data publishers, add a metrics
collector or implement SNI/DBusMenu for plugins. Popup input is same-user
local IPC, not a sandbox boundary. Do not design a plugin that needs to
poll the host on every frame.

Known scaling points in the current draft: OSD discovery still uses the
existing periodic registry scan; legacy and event OSD discovery currently
scan separately. A snapshot notification refreshes registered feeds; the
watch does not yet route directly to the UUID that changed. Keep producers
low-rate and publish only when visible data changed.

Start with [the Plugin API 1.2 draft](plugin-bar-1.2-draft.md) or
[the 1.1 bar contract](plugin-bar-1.1.md) for released-compatible examples.
