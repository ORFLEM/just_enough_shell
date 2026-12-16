# *JES*-Architektur und Modulstruktur

## Architekturprinzipien
- **Trennung von UI und Logik**: Facet beschreibt Darstellung und Eingabe. Native C++-Controller verwalten Modulzustand, IPC und Systemintegration.
- **Zweckorientierte Modularität**: Jede UI-Komponente (Leiste, Launcher, Benachrichtigungen usw.) liegt in einem eigenen Ordner mit möglichst wenigen Querverbindungen.
- **Ereignisorientiertes Modell (subscribe)**: Langlebige Abonnements für Ereignisse des WM und des Systems sind wiederholten Prozessstarts vorzuziehen.
- **Stabile Shell-Schicht**: Die Skripte nutzen POSIX sh/Bash und benötigen weder fish/zsh noch deren Plugins oder interaktive Funktionen.
- **Dynamisches Theme**: Spectralium gewinnt Farben aus dem Hintergrundbild und stellt semantische Farbrollen bereit. Externe Programme nutzen [Vorlagen und Hooks](./spectralium_deu.md#templates).

## -- Projektbaum und Aufgaben der Module --:
```text
./
├── src/
│   ├── main.cpp, vars.*       # JES / VW
│   ├── jes-cli, jes-ipc.cpp   # CLI / IPC
│   ├── bar/, launch/          # Bar, WM, Launcher, Clipboard
│   ├── wallpaper/, shaders/   # Wallpaper picker, video, shaders
│   ├── notifications/, osd/   # Notifications and on-screen indicators
│   ├── jwindow/, power/       # Jwindow and session menu
│   ├── minimap/, btime/       # Workspace map and time widgets
│   ├── screenpicker/, lock/   # Capture selection and lock UI
│   ├── roundCorners/, utils/  # Shared UI utilities
│   ├── jes_lib/, CoreAura/    # Shared widgets, Spectralium, system notices
│   ├── scripts/               # Service and compositor scripts
│   └── helpers/native/        # Native C++-Hilfsprogramme
├── packaging/                # Nix-independent distro package recipes
├── documentation/            # User and developer guides
├── CMakeLists.txt            # Shared configure/build/install entry
├── flake.nix, flake.lock     # Nix
├── LICENSE
└── README.md
```

## -- Datenfluss und IPC --:
1. **Initialisierung**: `src/main.cpp` lädt die Konfiguration, startet Controller und verbindet Facet-Ansichten mit C++-Komponenten.
2. **Datenerfassung**: Die Controller lesen System- und Compositor-Daten. Hilfsprozesse liefern bei Bedarf Text oder JSON über stdout.
3. **Übergabe an die UI**: Native Controller aktualisieren ihren Zustand. VW zeichnet die betroffenen Ansichten neu.
4. **Rückkopplung**: Klicks und Befehle wie `jes-cli toggleLauncher` erreichen den zuständigen Controller, der die Aktion ausführt.

## -- Stack und Optimierung --:
| Schicht | Technologie | Rolle |
|------|------------|------|
| WM | Wayland; Adapter für Sway/SwayFX, DriftWM, Hyprland, Niri und ZWWM | Tiling, Effekte, Compositor-IPC |
| UI | VW (Vulkan) + Facet | Darstellung, Animationen, Eingabe |
| Backend | C++ und Hilfsprogramme | Modulzustand und Datenverarbeitung |
| Shell | POSIX sh / Bash | Hilfsskripte und CLI |
| Theme | Spectralium | Farbrollen aus dem Hintergrundbild und externe Vorlagen |
| Audio | PipeWire (native `audio listen`) + JES-Musikdienst | Lautstärke, Audioeinstellungen, MPRIS |

Die CPU- und RAM-Werte der Quickshell-Anleitung sind historische Messwerte, keine VW-Messungen.

## -- WM-Kompatibilitätsschicht --:
JES läuft innerhalb eines vorhandenen Wayland-Compositors. Das Profil bindet nur WM-spezifische Daten und Aktionen an. `[settings].wm = "auto"` verwendet den ersten eingebauten Treffer aus dem durch Doppelpunkte getrennten `$XDG_CURRENT_DESKTOP` (unabhängig von Groß-/Kleinschreibung), sonst Sway. Gib eingebaute Namen klein und externe Schlüssel exakt an; ein unbekannter expliziter Name startet keinen WM-Strom. `wm_type` ändert die Bar-Anzeige, nicht das IPC. Der [Leitfaden für WM-Adapter](./wm_deu.md) beschreibt eingebaute Daten/Aktionen, das native DriftWM-Abonnement und das separate externe Register für API v1.0.0.

## -- Erweiterung --:
1. **Neues Widget**: Native Logik und eine Facet-Ansicht im Modulordner anlegen und im Host einbinden. Kacheln im Plugin-Center und Jwindow-Tabs lassen sich ohne Neubau von JES laden.
2. **Theme ändern**: Engine/Profil in der Hintergrundauswahl wählen; siehe [Spectralium](./spectralium_deu.md). Programmspezifische Formatierung gehört in die Vorlagen.
3. **WM hinzufügen**: Das Compositor-IPC abonnieren, einen JSON-Strom bereitstellen und ein Profil deklarieren; siehe unten.
4. **Optimierung**: Zustandsänderungen oder dauerhafte Abonnements statt Polling verwenden; nur betroffene Ansichten neu zeichnen.

## -- Sonstiges --:
- Quellcode und Skripte stehen unter der [BSD 3-Clause License](../LICENSE).
- Dauerhafte Ausgabe aus Skripten und Programmen ist für die Leistung vorzuziehen.
- [Vollständige Quickshell-Architekturreferenz](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/structure_deu.md): QML, `JsonListen`/`JsonPoll`, Go-Hilfsprogramme, Matugen/base16 und frühere Messwerte.

## -- Plugins --:
### Installation
Jedes VW-Plugin erhält einen Unterordner in `~/.config/JES/plugins/` (oder `[settings].directory`) und einen Eintrag in `~/.config/JES/config.toml`:

```toml
[[plugin]]
name = "about-tile"
active = true
```

Live-Widgets und Plugin-Ereignisse fügen JES keine Datensammler hinzu. Siehe [Aufgaben von Host und Add-on](plugin-api-architecture.md).

### [Ausführliche Anleitung zur Plugin-Erstellung](./plugins_deu.md)
### [Anleitung zur Erstellung eines WM-Adapters](./wm_deu.md)
