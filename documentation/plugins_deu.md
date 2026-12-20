# Anleitung zur Plugin-Erstellung

Für neue Facet-Plugins in der Sandbox verwende mit einem aktuellen JES-Build die [Plugin-API 1.3.0-beta.2](plugin-sandbox-mvp.md). Sie beschreibt Jwindow-Größen, Scrollleisten, das isolierte Backend und den [lokalen Broker mit Streaming](plugin-local-service-beta.md). Der folgende Leitfaden beschreibt die älteren Plugin-Formate.

Verwende für neue Plugins die **Plugin-API 1.1.0**. Sie unterstützt Live-Bar-Widgets und kann einen Tab desselben Add-ons öffnen. Plugins für **1.0.0** bleiben kompatibel; die Jwindow-Worker-ABI bleibt unverändert. [Live-Bar 1.1](plugin-bar-1.1.md) · [Aufgaben von Host und Add-on](plugin-api-architecture.md).

Der [API-Entwurf 1.2](plugin-bar-1.2-draft.md) ist experimentell und für 1.1-Plugins nicht nötig.

## Regel Nr. 1
- Ein Plugin **muss immer** in einem eigenen Ordner liegen.

## Regel Nr. 2
- Ein Plugin **darf nicht** viele Ressourcen verbrauchen. Langlebige Ereignisabonnements sind wiederholten Prozessstarts vorzuziehen.

## Regel Nr. 3
- Dateinamen sollen ihre Aufgabe beschreiben; die Installationsanleitung nennt die benötigten Dateien. Eine Facet-Ansicht befüllt nur ihren Slot und erstellt kein zweites Fenster.

## Regel Nr. 4
- Verwende innerhalb des Plugins relative Pfade. Facet-Quellen sind reguläre `.facet`-Dateien im selben Ordner wie das Manifest, keine symbolischen Links.

## Ein Plugin erstellen, packen und entpacken

1. Starte `jes-cli initPlugin about-tile` für eine native Vorlage oder erstelle `~/.config/JES/plugins/about-tile/` mit den drei Dateien unten. Der aktuelle Entwicklungsbuild erzeugt eine Vorlage für 1.2.0. Für 1.1.0 setze `api_version` in allen erzeugten Manifesten auf `1.1.0` und verwende nur 1.1-Funktionen.
2. Registriere den Ordner in `plugins.toml` wie im Abschnitt zur Registrierung gezeigt. `jes-cli togglePlugin` öffnet das Plugin-Center.
3. `jes-cli makePlugin about-tile` packt den Ordner als normales ZIP-Archiv `about-tile.jes.pb` im Plugin-Verzeichnis. Die Dateien stehen an der Wurzel des Archivs.
4. Lege ein vertrauenswürdiges Archiv ins Plugin-Verzeichnis, führe `jes-cli debuildPlugin about-tile.jes.pb` aus und aktiviere den entpackten Ordner. Existiert das Ziel schon, entpackt der Befehl getrennt; prüfe das Ergebnis vor dem Ersetzen.

Das Packen kompiliert Facet nicht. Die VW-Laufzeit lädt entpackte Ordner, nicht das ZIP direkt. Ein altes QML-Archiv wird durch Entpacken nicht portiert.

`jes-cli getPlugin [--json]` zeigt das separate Register für `manifest.json`, das beispielsweise `initPlugin` erzeugt. VW liest Ordner mit nur `center.plugin.json` oder `addon.plugin.json` direkt; sie müssen in dieser Liste nicht vorkommen. Prüfe ihren Slot und das JES-Protokoll.

## Visueller Teil

Nutze die semantischen JES-Farben (`bg1`, `bg2`, `font`, `accent` usw.) statt fester Light/Dark-Farben. Der Laufzeitimport enthält `Rectangle`, `Text`, `Button` und `Clip`. Vergib stabile Tags, nutze Breite, Höhe, Innenabstand, Zwischenraum und Schriftgröße des Hosts. [Die Bar](../src/bar/hbar.facet) ist die visuelle Referenz; [die Laufzeitbrücke](../src/jes_lib/runtime_spectralium.hpp) definiert die verfügbaren Eigenschaften.

[Spectralium-Richtlinien (EN)](spectralium-guidelines.md) · [JES.dycon-Referenz (EN)](dycon-api.md) · [Beispiel-Plugin](../examples/dycon-preview).

`JES.dycon` ist ein optionaler Import für Facet-Kacheln im Plugin Center und Jwindow-Tabs. Er zeichnet Symbole, ohne weitere Berechtigungen zu erteilen. Ältere Builds müssen gegebenenfalls aktualisiert werden.

Speichere das Beispiel als `entry.facet` in `about-tile/`:

```facet
let [ JES.spectralium as S ] in
view Panel(width,height,pad,gap,font) {
  S.Rectangle(width: width, height: height, color: "bg2") {
    S.Button(tag: "about", label: "About System", width: width,
             height: 24, on_click: openTab("about"))
  }
}
```

## Datenübertragung an die UI
- Kacheln erhalten `system.cpu`, `system.memory` und `system.uptime`. Jeder Eintrag in `palette` enthält `role`, `name`, `hex`, `column` und `row`; `copied` zeigt kurz eine kopierte Farbe.
- Facet ist keine Shell: Ansichten haben weder QML-`JsonListen`/`JsonPoll` noch beliebige Prozessaufrufe oder rohes Compositor-IPC. Verwende bei zusätzlichem Bedarf einen Host-Adapter oder ein ausdrücklich freigegebenes natives Modul.

## JES-Bibliotheken und verfügbare Parameter
- `projectId` ist der schreibgeschützte, case-sensitive Name des Host-Projekts. JES liefert `"Just Enough Shell"` in Facet-Kacheln und Jwindow-Tabs. Das Feld ist weder Plugin-UUID noch Berechtigung oder TOML-Einstellung.
- Der Host ruft `view Panel(width,height,pad,gap,font)` mit fünf Zahlen auf. Das Manifest wählt den Namen der Ansicht.
- `settings` enthält nur in `required_settings` genannte Werte. Nutzerwerte aus TOML schlagen Vorgaben unter `settings` im Manifest. `secret_settings` und geheimnisartige Schlüsselnamen werden nicht übergeben. Ein Schlüssel mit Punkt wird vollständig gelesen, etwa `settings["nested.display"]`. Nutze harmlose Zeichenketten, Zahlen, Boolesche Werte oder kurze Arrays.
- Im Center benötigen `openTab()` und `copyColor()` die Berechtigungen `jwindow.open` bzw. `clipboard.palette` und wirken nur beim Klick. Beispiele sind `openTab("about")`, `openTab("lock")` und `openTab("addon:about-tile")` (mit passendem Jwindow-Add-on). `copyColor("accent")` kopiert eine Palettenrolle, keinen beliebigen Text. Diese Funktionen gehören zu Center-Kacheln.

## Plugin-Registrierung und Kachelmanifest

> **Plugin-API v1.0.0 ist mit allen früheren Plugin-API-Versionen vollständig inkompatibel.** Portiere das Manifest und ersetze QML durch Facet. Eine geänderte Versionsnummer oder ein neu gepacktes Archiv genügt nicht.

Speichere dieses funktionsfähige **`center.plugin.json`** neben `entry.facet`:

```json
{
  "api_version": "1.1.0",
  "api": 1,
  "name": "about-tile",
  "uuid": "f272a1fd-d0a9-4faa-9aae-125be79ad952",
  "enabled": true,
  "permissions": [
    "jwindow.open"
  ],
  "tiles": [
    {
      "id": "about",
      "title": "About System",
      "source": "entry.facet",
      "view": "Panel",
      "colSpan": 1,
      "rowSpan": 1
    }
  ]
}
```

`api_version` ist die Versionszeichenkette der JES-Plugin-API; die Ganzzahl `api` kennzeichnet das Schema des nativen Manifests. Gib in neuen Manifesten beides an. `enabled` ist boolesch, `permissions` ein Array aus Zeichenketten und `tiles` ein Array aus Objekten.

Speichere diese Datei als **`manifest.json`** im Wurzelverzeichnis des Plugins. Die Paketierung liest die dauerhafte UUID aus dieser Datei.

```json
{
  "api_version": "1.1.0",
  "plugin_version": "1.0",
  "name": "about-tile",
  "uuid": "f272a1fd-d0a9-4faa-9aae-125be79ad952",
  "api_request": [],
  "main_source": "entry.facet"
}
```

Nutze dieselbe dauerhafte UUID in allen Manifesten und in TOML. Der Tabellenkopf ist der Anzeigename; ein separates `name`-Feld ist nicht nötig. Setze in `~/.config/JES/config.toml`:

```toml
[plugins]
config = "plugins.toml"
name-fallback = false
```

Ergänze in `~/.config/JES/plugins.toml`:

```toml
[plugin."About Tile"]
uuid = "f272a1fd-d0a9-4faa-9aae-125be79ad952"
active = true
```

`name-fallback = false` erfordert einen UUID-Abgleich. Setze es nur für ältere Manifeste ohne UUID auf `true`. `active = false` entzieht den Zugriff. Fehlt die unter `[plugins].config` angegebene Datei oder ist sie fehlerhaft, übernimmt JES keine alten Inline-Freigaben. `[plugins].enable-folders` und `[plugins].directory` steuern das Laden der Plugin-Ordner.

## Anbindung eines Plugins an JES
Für Launcher und weitere Slots nutze **`addon.plugin.json`** statt des Center-Manifests. `launcher`, `osd`, `jwindow` und `bar` lassen sich in einer Datei kombinieren. Das folgende Beispiel zeigt Launcher, OSD und Jwindow; für den Tab wird zusätzlich `jwindow.facet` unten benötigt.

```json
{
  "api_version": "1.1.0",
  "api": 1,
  "name": "about-tile",
  "uuid": "f272a1fd-d0a9-4faa-9aae-125be79ad952",
  "enabled": true,
  "launcher": {
    "title": "JES",
    "placeholder": "Search GitHub…",
    "icon": "★",
    "search_url": "https://github.com/search?q={query}",
    "rows": [
      {
        "label": "JES on GitHub",
        "url": "https://github.com/ORFLEM/just_enough_shell"
      }
    ]
  },
  "osd": {
    "feeds": [
      {
        "id": "demo",
        "type": "text",
        "interval_seconds": 5,
        "samples": [
          {
            "text": "JES add-on active"
          }
        ]
      }
    ]
  },
  "jwindow": {
    "title": "Hello",
    "source": "jwindow.facet",
    "view": "Panel"
  }
}
```

`rows` verwendet `label` und `url`, `icon` ist ein optionales Glyphenzeichen. `search_url` erlaubt genau ein `{query}` außerhalb des Hostnamens; JES kodiert die Suche. HTTPS-Links öffnen sich nur bei einer Nutzeraktion. Das frühere `exec`/`$id` führt hier keine Befehle aus.

## Anbindung an das JES-Plugin-Center
Das Raster hat **3 Spalten × 7 Zeilen**. Eine Kachel braucht eine eindeutige String-`id`, `title`, einen relativen `source`-Dateinamen und den `view`-Namen. `colSpan`/`rowSpan` sind ganze Zahlen innerhalb des Rasters; optional sortiert `order`. Darstellung und Eingabe bleiben in der Kachel; sie kann die Host-Oberfläche nicht konfigurieren.

## Live-Bar-Widget
Fordere im öffentlichen `manifest.json` die Berechtigung `bar` an, deklariere das Widget unter `addon.plugin.json → bar.widgets` und aktiviere dieselbe UUID in TOML. API 1.1 unterstützt `text/icon/visible` aus dem Snapshot und den Aufruf des eigenen Jwindow-Tabs. [Format und lauffähiges Beispiel](plugin-bar-1.1.md).

## Anbindung an JES OSD
`osd.feeds` ist ein deklaratives Beispiel, kein Prozessstrom. Setze zur Freigabe `osd = true` in derselben Tabelle `[plugin."About Tile"]`. `id` ist je Add-on eindeutig, `type` ist `text` oder `percent`. Ein Textbeispiel nutzt `text`, ein Prozentbeispiel `value` (Ganzzahl 0–100) und `sign`. `interval_seconds` liegt ganzzahlig zwischen 2 und 300. Ein `command` wird nicht ausgeführt.

## Anbindung an JES Jwindow
Speichere dies als `jwindow.facet` neben `addon.plugin.json`:

```facet
let [ JES.spectralium as S ] in
view Panel(width,height,pad,gap,font) {
  S.Rectangle(width: width, height: height, color: "bg2") {
    S.Text(text: "Hello from Facet", size: font, color: "font")
  }
}
```

Neue native Tabs verwenden den [separaten Worker](jwindow-native-worker.md). Das alte In-Process-ABI wird nicht mehr geladen; portiere das Modul auf das Worker-SDK.

## Anbindung anderer WMs an JES
Verwende ein [WM-Adapterprofil](./wm_deu.md). `wm_connect` verwendet den separaten Manifest-/Registerweg und ersetzt keine Facet-Bar.

## Erweiterung der JES-API
Nutze die beschriebenen Slots und Aktionen oder schlage eine neue Integration für JES vor. Facet stellt kein allgemeines `api_extending` und keinen QML-Cache-Einstieg bereit. Bei einer Portierung bleiben portable Dateien erhalten; Ansichten und Aktionen werden den unterstützten Slots zugeordnet. Siehe auch die [vollständige Quickshell-Anleitung](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/plugins_deu.md).
