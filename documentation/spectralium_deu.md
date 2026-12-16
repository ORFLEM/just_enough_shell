<div align="center">
  <h1>&gt; Spectralium _</h1>
  <p>Gestaltung und Farben aus dem Hintergrundbild</p>
</div>

[JES](deu.md) · [Vorlagen](#templates)

***

Spectralium ist das Desktop-Designsystem von JES und der Name seiner nativen Farb-Engine. Das Designsystem legt fest, wie eine dichte Oberfläche aufgebaut und gelesen wird; die Engine liefert die Palette. Die Stimmung kann wärmer, kühler oder fast monochrom werden, während Bedienung und Verschachtelung vertraut bleiben.

**Eigene UI?** Die [Spectralium-Richtlinien (EN)](spectralium-guidelines.md) enthalten Regeln und eine Checkliste.

***

## -- Konzept: ein Desktop aus Funktionsblöcken --:

Der **Funktionsblock** ist die Grundeinheit von *Spectralium*. Eine Gruppe hat einen eigenen Bereich und kann Schaltflächen, Zeilen, Register oder Vorschauen enthalten. Ausgerichtete Zeilen und Spalten lassen zuerst die Gruppe und dann das einzelne Element erkennen.

**In *JES*:**
- **Leiste**: Desktop-Kontext, Uhr und Wetter sowie Systemstatus bilden eigene Gruppen. Die Mediensteuerung hat ihren eigenen Block.
- **Jwindow**: Navigation und Inhalt sind getrennt; die Register liegen in der Seitenleiste.
- **Hintergrundbildauswahl**: links die Einstellungen, rechts eine breite Suche und das Ergebnisraster.

> Eine eigene Fläche hilft, wenn sie einen Funktionsbereich oder Zustand sichtbar macht. Für verwandte Elemente genügen oft eine gemeinsame Fläche, Ausrichtung oder ein kleiner Abstand.

***

## -- Philosophie: Dichte ohne visuelle Unruhe --:

**Sanfte Farben, strenge Formen, hohe Dichte.** Platz in einer ständig sichtbaren Leiste soll einen Zustand zeigen, das Lesen einer Gruppe erleichtern oder eine Bedienfunktion zugänglich machen.

- **Dichte**: wiederkehrende Abstände statt zusätzlicher Rahmen, Schatten und Ebenen. Uhren, Register und Zeilen haben unterschiedliche Aufgaben, nutzen aber dieselben Bausteine. Dazu muss man weder Schrift noch Klickflächen verkleinern.
- **Hintergrundbild**: ändert die Stimmung, nicht die Anordnung der Bedienung. Nebel hinterlässt einen schwachen warmen oder kühlen Ton. Ein kleiner Farbfleck kann Akzent bleiben.
- **Zustände**: Kontursymbole nehmen die Farbe auf, ohne die ganze Zeile zu füllen. Zeigerposition und aktive Auswahl sollen auf einen Blick unterscheidbar sein.

***

## -- Drei unabhängige Schichten --:

| Schicht | Aufgabe | Was sie nicht tut |
| --- | --- | --- |
| Geometrie | `depth`, gemeinsame Radien, Einzüge und Typografie zeigen die logische Verschachtelung. | Legt weder Hintergrundfarbe noch Zeichenreihenfolge fest. |
| Komposition | Der Facet-Baum gruppiert, platziert und überlagert die Blöcke. | Leitet keine Farben aus dem Hintergrundbild ab. |
| Farbe | Rollen für Flächen, Text, Akzente und Auswahl; Darstellung und Zustände. | Ordnet bei einem Palettenwechsel keine Blöcke neu an. |

> **Beispiel:** In Jwindow nutzt der Rahmen `bg1`, die Seitenleiste `bg2`, das normale Register wieder `bg1`. Das aktive Register kann `selection` und `selectionInk` nutzen und auf derselben Tiefe wie die anderen bleiben. Verschachtelung und Auswahlzustand sind unabhängig. Ton, Transparenz und Verlauf helfen bei Bedarf, erzwingen aber keine Farbfolge nach Tiefe.

```text
Jwindow (0, bg1)
└── Seitenleiste (1, bg2)
    ├── Normales Register (2, bg1)
    └── Aktives Register (2, selection + selectionInk)
```

### -- Rhythmus, Radien und lange Texte --:

- `spacing` bestimmt die Abstände zwischen benachbarten Blöcken, `margins` ist das Maß der Verschachtelung, `wtw` dient dem Rand- und Widgetabstand. Standardwerte sind 3, 3 und 6 px; der Grundradius `mainRad` ist 10 px. Es sind gemeinsame Parameter, keine in jedem Modul neu festgelegten Zahlen.
- Leiste und Jwindow nutzen einen Rahmen auf Stufe `0` und die verschachtelten Stufen `1` und `2`. Standardmäßig ergibt `S.mar(2.0)` 6 px Einzug und `S.rad(2.0)` 4 px Radius. `2.2` fügt 2 px inneren Einzug hinzu und zieht denselben Wert vom Radius ab. Das Suffix bezeichnet eine Unterstufe, etwa für eine Innenfläche, keine kontinuierliche Skala oder beliebige Kapselform.
- Ein langer Medientitel kann in einem festen Bereich als Laufschrift erscheinen, statt benachbarte Elemente zu verdrängen. Die Hintergrundbildauswahl löst eine ähnliche Platzfrage durch eine Seitenleiste für Einstellungen, eine breite Suche und gleichmäßige Abstände zwischen wiederkehrenden Karten.

### -- Verhältnis zu Material 3 --:

Dynamische Farbrollen und sanfte tonale Trennung können Material 3 ähneln; die Tokenwerte lassen sich entsprechend einstellen. Spectralium behält eine eigene Komposition für dichte Desktop-Oberflächen, verschachtelte Formen und lange Texte. Das bedeutet visuelle Kompatibilität, keine Portierung der Komponenten und keine behauptete MD3-Konformität.

***

## -- Herkunft --:

Die Geometrie von JES entstand aus Waybar und einem Tiling-Setup. Am Anfang stand die Idee einer logischen Tiefe, nicht Material 3. Zunächst lieferte Wallust nur die Akzentfarbe. Matugen brachte anschließend sanfte, dynamische Farbrollen bei ähnlicher visueller Helligkeit. Die heutige native Engine behält die JES-Farbrollen bei und entscheidet selbst, wann eine Palette neutral bleibt, einen kleinen Akzent übernimmt oder zwei Farbtöne trennt.

***

## -- Vom Bild zur Palette --:

1. **Bildprobe.** FFmpeg liest ein Standbild oder das erste Bild eines Videos. Die Engine wertet normalerweise 96 × 96 RGB24-Pixel aus. Bei Bedarf prüft sie 384 × 384 Pixel, um kleine Farbakzente zu erhalten. Für Standbilder und Videos analysiert JES zusätzlich den sichtbaren, mittig zugeschnittenen Bildausschnitt im Seitenverhältnis des aktiven Ausgabegeräts. Ab 58 % Helligkeit wählt Auto den hellen Modus; für Shader oder bei fehlender Probe wählt Auto Dark. Ein laufendes Video wird nicht in jedem Frame neu ausgewertet.
2. **Farbfamilien.** sRGB wird zunächst linearisiert, dann nach OKLab umgerechnet. In OKLCH lassen sich Helligkeit, Chroma und Farbton unabhängig behandeln. Die Basisanalyse gruppiert geeignete Pixel in 72 Farbtonsektoren und berücksichtigt Nachbarsektoren. Weitere Prüfungen berücksichtigen Flächenanteil, räumlichen Zusammenhang und Farbkonsistenz.
3. **Typauswahl.** Die Engine analysiert Farben und ihre Verteilung, erkennt aber keine Objekte oder Szenen.
   - **Mono**: neutrale Palette.
   - **Mono +**: neutrale Flächen mit einem kleinen, zusammenhängenden Farbakzent.
   - **Foggy Mono**: leicht getönte Flächen. Helle Teile des Nebels können einen deutlicheren, separaten Akzent liefern.
   - **Color**: eine dominante Farbfamilie.
   - **Duo**: zwei größere Farbbereiche erhalten unterschiedliche Rollen. Die gedämpfte Variante wird separat geprüft und ebenfalls als Duo angezeigt.
4. **Rollen.** Bei geeigneten statischen Duo-Bildern kann die Position der Leiste im automatischen Akzentmodus bei der Wahl der Flächenfarbe helfen. Bei schwachem Signal kommt ein fester Referenzbereich für About System/Jwindow infrage. Sind beide Signale unklar, entscheidet die Bildanalyse. Das ist keine dynamische Auswertung jedes Pop-ups und keine eigene Palette für jedes Widget. Grenzfälle können den Übergang von einer Farbfamilie zu Duo in OKLab mischen. Die manuelle Akzentwahl bleibt separat.
5. **Kontrast und Farbraum.** Farben außerhalb des sRGB-Farbraums werden bei gleichbleibendem gewünschten Farbton und gleicher Helligkeit durch geringeres Chroma eingepasst und danach auf 8 Bit quantisiert. Die Farbpaare für Text und relevante Bedienelemente werden anhand der relativen sRGB-Leuchtdichte auf etwa 4,5:1 geprüft. Manche Pfade prüfen modellierte transparente Flächen. Das ist keine Garantie für jede Darstellung in JES oder einer externen Anwendung.

**Classic / Vibrant** bestimmen die Farbintensität und die Darstellung der Auswahl. Dark Classic dämpft in passenden Zweigen zusätzlich die Buntheit der Flächen. **Light / Dark / Auto** werden unabhängig gewählt.

***

## -- Rollen und Export --:

| Rollen | Verwendung |
| --- | --- |
| `background1`, `backgroundAlt1` | Haupt- und Alternativfläche (`bg1`, `bg2`). |
| `font`, `fontDark` | Normaler Text und Text auf `accent`; letzterer ist nicht zwingend dunkel. |
| `accent`, `accent2` | Primärer und sekundärer Akzent. |
| `selection`, `selectionInk` | Auswahlfläche und dazugehörige Textfarbe. |

JES schreibt die fertigen Paletten `light` und `dark` in `~/.local/state/JES_palettes.json` als `#rrggbb`, nicht die Zwischenfarben einer Animation. Plugins und separate Werkzeuge können diese Paletten lesen. JES verarbeitet keine Anwendungsvorlagen und startet keine anwendungsspezifischen Theme-Hooks.

***

## -- Umfang und Abhängigkeiten --:

Die Farbberechnung ist in C++ implementiert. FFmpeg dekodiert die Proben, nlohmann/json speichert Paletten und den Katalog. Die native Farbberechnung benötigt weder Matugen noch Python, ein KI-Modell oder einen Netzdienst. VW, Facet und Vulkan zeichnen die Shell und berechnen nicht die Palette. Siehe [Build-Abhängigkeiten](deu.md#build-dependencies).

***

## -- Hintergrundbilder und Video --:

> **Hinweis:** Der Katalog nutzt dieselbe Datei für Standbilder und ein separates `video_rows`-Array. Videopalette und Index verwenden dieselbe Analyse des ersten Bildes: Duo, Foggy Mono, Mono, Mono + und Color. Die Palette bleibt während der Wiedergabe fest. Nach einem Update oder einer Änderung des Seitenverhältnisses berechnet **Test themes** im Video-Tab die Bezeichnungen neu. Semantische Tags und Beschreibungen liegen in getrennten Feldern und werden nicht von Spectralium erzeugt.

Quellcode: [Bildanalyse](../src/wallpaper/wallpaper.cpp), [Spectralium-Engine](../src/jes_lib/spectralium_tengine.cpp), [gemeinsame Videoanalyse](../src/wallpaper/video_theme.hpp).
