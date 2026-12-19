# Anleitung zur Erstellung eines WM-Adapters

JES ist eine Wayland-Shell, kein Compositor. Der Compositor muss bereits laufen. JES benötigt kein passendes Bar-Profil; welche WM-Anzeigen und -Aktionen verfügbar sind, hängt von den spezifischen Integrationen ab.

## Eingebaute Profile

| `[settings].wm` | Standard für `wm_type` | Verfügbare Daten | Klick auf Workspace (1–10) |
|---|---|---|---|
| `hyprland` | `workspaces` | Workspaces, aktives Fenster, Tastaturbelegung | `hyprctl dispatch workspace N` |
| `sway` | `workspaces` | Workspaces, aktives Fenster, Tastaturbelegung | `swaymsg workspace number N` |
| `niri` | `workspaces` | Workspaces, aktives Fenster, Tastaturbelegung | `niri msg action focus-workspace N` |
| `driftwm` | `coordinates` | Kamera und Zoom, aktives Fenster, Tastaturbelegung, Fenster für die Minimap | Keine Aktion für nummerierte Workspaces |
| `zwwm` | `workspaces` | Workspaces, aktives Fenster, Tastaturbelegung, Kamera und Zoom, Fenster für die Minimap | `zwwmctl dispatch tag N` |

Jedes eingebaute Profil nutzt ein ereignisgesteuertes [wm-connect-*.sh](../src/scripts) und dasselbe JSON-Protokoll wie externe Adapter. Aktionen werden separat als argv aufgerufen. Benötigt werden Compositor-IPC, Client, Bash und jq; bei Hyprland auch Python 3. Für kompatibles SwayFX ggf. sway manuell auswählen. [Adaptervorlage](../wm-connect-base/).

## Profil auswählen

Ergänze die bestehende `[settings]`-Tabelle in `~/.config/JES/config.toml`:

```toml
[settings]
wm = "sway"
wm_type = "auto"
```

- Standard `wm = "auto"`: JES prüft die durch Doppelpunkte getrennten Werte in `XDG_CURRENT_DESKTOP` von links nach rechts. Der erste eingebaute Name gewinnt (ohne Beachtung der Groß-/Kleinschreibung); ohne Treffer wird `sway` gewählt. Ein leerer Wert oder der alte Wert `custom` verwendet dieselbe Erkennung und wählt kein externes Profil aus.
- Verwende die eingebauten Namen wie in der Tabelle in Kleinschreibung (auch für Workspace-Aktionen), bei einem externen Profil dagegen den exakten Schlüssel einschließlich Groß-/Kleinschreibung. Eine unbekannte manuelle Auswahl fällt nicht auf Sway zurück und startet keinen WM-Strom.
- `wm_type = "auto"` übernimmt den Standard des ausgewählten Profils. Mit `"workspaces"` oder `"coordinates"` änderst du die **Bar-Anzeige**, nicht IPC-Daten oder Aktionen. Bei ZWWM zeigt `coordinates` z. B. bereits verfügbare Kamerakoordinaten, es wechselt nicht den Compositor. Lass `auto` eingestellt, wenn das Profil nur eine Datenart liefert.

## Eigenen Adapter schreiben

- Die alte Quickshell-Vorlage `CustomBar` mit vier Skripten und einer QML-Bar liegt im [Archiv](https://github.com/ORFLEM/just_enough_shell/tree/old-quickshell-jes/for-quickshell). In VW liefert ein Adapter einen JSON-Zeilenstrom und ersetzt nicht die Bar-Ansicht.
- Der Autor akzeptiert PRs ins Core; wer einen eigenen Adapter einreicht, bleibt für dessen Pflege zuständig. Ein [Issue](https://github.com/ORFLEM/just_enough_shell/issues/new) oder PR mit Beschreibung und Verweis ist willkommen. Passt das IPC des Compositors zu keinem der beiden Typen, beschreibe es dort; `custom` aus der alten Anleitung ist kein dritter VW-Profiltyp.

## Externen Adapter registrieren

Externe Adapter gelangen über das separate Register für `manifest.json` ins System, nicht über das Manifest des Plugin-Centers oder von Jwindow. Registereintrag und zwischengespeichertes `manifest.json` benötigen die genaue Zeichenkette `"api_version": "1.0.0"`. JES verlangt einen aktiven Registereintrag mit `wm_connect` und einen eindeutigen aktiven `[[plugin]]`-Eintrag (Suche nach UUID, dann Name). Für Ordner muss `[settings].enableFolders` eingeschaltet bleiben. Ein gültiges externes Profil hat bei demselben Namen Vorrang und ersetzt die Standarddatenströme. Ohne eigene Workspace-Aktion übernimmt es die eingebaute Aktion nicht.

Dieser Testadapter gibt einen festen Workspace aus und prüft so Manifest, Register und Strom. Er steuert keinen Compositor. Erstelle `~/.config/JES/plugins/workspace-demo/` und speichere:

**`manifest.json`**

```json
{
  "api_version": "1.0.0",
  "name": "workspace-demo",
  "uuid": "d1419236-00b4-478e-a508-044ee5359d52",
  "api_request": [
    "wm_connect"
  ],
  "wm_connect": {
    "profiles": {
      "workspace-demo": "profile.json"
    }
  }
}
```

**`profile.json`**

```json
{
  "type": "workspaces",
  "stream": [
    "sh",
    "-c",
    "printf '%s\\n' '{\"active_window\":\"com.example.App\",\"keyboard_layout\":\"us\",\"workspaces\":{\"ws1\":{\"class\":\"active\",\"icon\":\"1\"}}}'; exec sleep 3600"
  ]
}
```

Ergänze in `~/.config/JES/config.toml` die bestehende `[settings]`-Tabelle und den Plugin-Eintrag wie folgt:

```toml
[settings]
directory = "~/.config/JES/plugins"
wm = "workspace-demo"
wm_type = "auto"

[[plugin]]
name = "workspace-demo"
uuid = "d1419236-00b4-478e-a508-044ee5359d52"
active = true
```

`jes-cli pluginBuild --force` erzeugt das Register, `jes-cli reload-daemon` übernimmt das gewählte Profil. Entferne den Testeintrag oder stelle das vorherige `wm` wieder her. Nutze nur vertrauenswürdige Adapter; Strom und Workspace-Aktion können Befehle mit deinen Benutzerrechten ausführen.

## Daten für JES
- `type` ist `workspaces` oder `coordinates`. Bei `wm_type = "auto"` gilt der Profiltyp.
- `stream` ist ein nicht leeres Array aus Argumentzeichenketten. Gib pro Zeile ein kompaktes JSON-Objekt aus und nach einem relevanten Compositor-Ereignis einen neuen Zustand.
- Felder: `active_window` (Anzeigetext), optional `active_app_id` (unveränderte Desktop-ID oder Fensterklasse für das Kontursymbol), `keyboard_layout` (Zeichenkette), `workspaces` (Objekt mit `ws1`, `ws2`, …), `camera` (Zahlen oder Zeichenketten für `x`, `y`, `zoom`), `windows` (Array für die Karte). Workspaces nutzen `icon` und `class` als Zeichenketten (`active`, `urgent`, `occupied`, `empty`).
- `windows` verwendet Zahlenpaare `position: [x,y]` (Fenstermitte), `size: [w,h]`, eine nicht negative ganzzahlige `id` sowie optional `app_id` und `is_focused`. Siehe den [ZWWM-Minimap-Strom](../src/scripts/wm-connect-zwwm.sh). Der Workspace-Zustand `invisible` blendet die Schaltfläche aus.
- Das optionale Argument-Array `actions.change_workspace` ersetzt `{workspace}` durch die angeklickte Workspace-Nummer. Beginnt das Programm mit `./`, ist der Pfad relativ zum Adapterordner; das gilt auch für das Stream-Programm. Ein echter Adapter abonniert das Compositor-IPC statt einer festen Ausgabe.
- Optional minimap actions: `actions.focus_window` substitutes `{window}`; `actions.move_camera` substitutes `{x}` and `{y}`. These are argv arrays like the workspace action.
