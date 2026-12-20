# Show Dycon Icons

A Jwindow preview add-on. It reads the live `JES.dycon` catalog rather than
shipping another copy of the icon list.

Copy this folder to `~/.config/JES/plugins/show-dycon-icons` and add or merge
`enable-folders = true` into `[plugins]` in `~/.config/JES/config.toml`.
Alternatively, pack the folder with `jes-cli makePlugin show-dycon-icons` and
install the resulting `.jes.pb` in the plugin directory: archives do not
require `enable-folders`.

In `~/.config/JES/plugins.toml`, add:

```toml
[plugin.show-dycon-icons]
uuid = "f60610e1-1f3a-4254-88df-4d7f50300d6c"
active = true
```

Open Jwindow and select **Show Dycon Icons**. Browse a category with its tabs
and use Prev/Next if the panel is small. A card marked ↔ previews its authored
transition on hover. Click to switch its base pose; click again to switch back.
The **Transitions** tab lists all pairs, including each combination of directions
within the arrow and chevron families. The `external-link` card stays under
**Navigation**: hover for a nudge, click to replay it. It does not open a link.
The add-on does not request permissions or invoke any system actions.

Requires a JES build with the Dycon catalog and Preview component.
