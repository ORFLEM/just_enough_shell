# Live bar indicator: Plugin API 1.1.0

This packaged-in-source example publishes synthetic data. It does not enumerate
or unmount USB storage. Copy the directory as `live-bar-indicator` in your JES
plugin folder and authorize the demonstration:

```toml
[[plugin]]
name = "Live Bar Indicator"
uuid = "8a243800-d7f1-46c9-b965-7aba6101c784"
active = true
allow_native = true
native_folder = "live-bar-indicator"
```

Run `python3 publish.py 2` inside the example directory. The bar displays
a USB icon and the count `2`; a click opens Jwindow for this same addon. Run `python3 publish.py 0`
to hide it. JES does not launch the publisher. An actual USB plugin should
keep device inventory and operations outside the shell; publish snapshots
when device state changes and keep unmount controls in its own confirmed UI.
