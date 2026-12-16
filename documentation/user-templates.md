# User theme templates (config v2)

Enable `[tengine].user-gen = true`. One folder is a complete template:

```text
~/.config/JES/templates/foot/
  props.toml
  light
  dark
  reload.py
```

```toml
enabled = true
file = "colors.ini"
outputs = ["~/.config/foot/colors.ini"]
after-load = ["python3", "./reload.py"]
```

There is no shared actions file, and no `name` field. The folder name is the ID.
`file` is the output filename used for a preview under JES's state directory.
Use `{{ accent.hex }}` for colors with `#`, or `{{ accent.hex_stripped }}` without it.
The appearance setting chooses between `light` and `dark`. After a successful
changed write the hook runs once, even with multiple output paths. It is an argv
array, not a shell command string. Relative hook files are read from the approved copy.

A template initially has no permission to overwrite the listed destinations or
run a hook. It can only write the JES state preview. After reviewing its files,
run `jes-cli trustTemplate foot`, then `jes-cli refreshTemplates`. JES keeps
this exact approved revision in private state, separately from the shareable
folder. Changing the template files requires approving it again;
`jes-cli revokeTemplate foot` removes the approval without editing the template.
The folder must be flat and contain regular files, no symlinks. Custom output
paths must be files under the user's home, outside JES's settings directory,
with existing parent directories. The previous shared actions file is no
longer read.

Use `{{ light.accent.hex }}` or `{{ dark.accent.hex }}` to explicitly pick a bank.
Color filters include `mix:<role>:<percent>`, `lighten:<percent>`,
`darken:<percent>`, `set_saturation:<percent>` and `set_hue:<degrees>`.
`{{ wallpaper.json }}` gives the selected wallpaper path as a JSON string.
Hooks receive `JES_THEME_MODE` and `JES_THEME_FILE` for the first output.


For a batch, run `jes-cli trustTemplate --all` in a terminal. It lists pending
revisions, marks external writes and hooks, then asks `Are you sure? [y/N]`.
The default is no. New folders and changes after the review are never
approved by that confirmation. Approval never runs hooks by itself.
