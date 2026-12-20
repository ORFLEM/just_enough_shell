# Facet surfaces

Pure Facet content for a tile in Plugin Center, a tab in Jwindow, an
anchored bar popup, a Launcher tab and a passive event OSD. It has no backend,
filesystem grants, input permission or model access.

Copy the folder to the configured plugin directory with folder loading on,
or pack it with `jes-cli makePlugin sandbox-facet-surfaces` and install the
archive. Activate in the test profile:

```toml
[plugin.sandbox-facet-surfaces]
uuid = "f57e36ae-4a05-4d4a-81eb-b45bd45215b0"
active = true
bar = true
osd = true
```

Open Plugin Center, run `jes-cli toggleJwindow addon:sandbox-facet-surfaces`,
or click **Facet QA** in the bar. All three should read **Facet sandbox OK**.
The bar permission allows placing the widget, not access to input or the system.
In Launcher select **Facet QA**. For OSD publish a synthetic event through the
standard UUID-scoped event feed. An OSD is passive and uses the event payload
only; it does not dispatch actions or start the plugin backend.
