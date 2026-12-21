# Web-Generator für phyphox-Experimente

Statische Seite (HTML + JS, keine Bibliotheken) zum Zusammenstellen von `.phyphox`-Experimenten für die BLE-Sensorboxen. Gleiche Ausgabe wie `tools/gen.py`.

- `index.html`, `style.css`, `app.js`: Oberfläche
- `gen.js`: Generator, Port von `build()` aus `tools/gen.py` (auch unter Node: `node generator/gen.js layout.json`)
- liest `../sensors.json`

## Starten

Lokal (wegen `fetch` nicht per Doppelklick):

```bash
python3 -m http.server        # im Repo-Root
# dann http://localhost:8000/generator/ öffnen
```

Online über GitHub Pages (main, root): `https://heilaut.github.io/ble-physics-sensors/generator/`

## Bedienung

1. **Geräte** hinzufügen. Die Reihenfolge ist die Reihenfolge der Auswahldialoge in phyphox. Alias = Name im Experiment (bei zwei gleichen Boxen automatisch `kraft`, `kraft2`). Je Gerät optional **Rechengrößen** (`P = U · I`, `mkg = m ÷ 1000`), nur innerhalb eines Geräts.
2. **Tabs** anlegen und mit Elementen füllen:
   - **Wert**: aktuelle Zahl, Nachkommastellen, Beschriftung, Farbe
   - **Diagramm**: y-Achse, x-Achse (Zeit der Box, Handy-Zeit oder andere Größe), Linie/Punkte, Titel und Achsenbeschriftungen, log x / log y, Farbe
   - **Manuelle Aufnahme**: Button „Aufnehmen“ speichert die aktuellen Werte gegen Nummer, Zeit oder andere Größe
   - Tabs und Elemente lassen sich am Griff ⠿ ziehen oder mit ↑ ↓ verschieben; Elemente auch in einen anderen Tab ziehen.
   - Ohne eigene Tabs: automatisch ein Tab pro Größe.
   - Die gestrichelte Karte „Automatische Tabs“ legt fest, wo Kalibrieren- und Debug-Tabs erscheinen.
3. **Herunterladen** erzeugt die `.phyphox`-Datei. **Layout speichern** sichert die Einstellungen als JSON; **Öffnen** lädt ein JSON oder eine erzeugte `.phyphox`-Datei (das Layout steckt als Kommentar `<!-- gen-layout … -->` am Dateiende).

Der Zustand bleibt im Browser gespeichert (localStorage), bis „Neu“ gedrückt wird.

## Layout-Format

Gleiches Format für Web-Generator und `tools/gen.py --layout datei.json`:

```json
{
  "title": "Kennlinie",
  "debug": false,
  "devices": [{"alias": "mm", "type": "multimeter"}],
  "calc": [{"dev": "mm", "key": "P", "a": "U", "op": "*", "b": "I", "unit": "mW", "label": "Leistung"}],
  "tabs": [
    {"label": "Werte", "items": [{"type": "value", "y": "mm.U", "precision": 3}]},
    {"label": "P(U)", "buttons": true, "items": [
      {"type": "graph", "y": "mm.P", "x": "mm.U", "style": "lines", "logY": true,
       "label": "", "labelX": "Spannung", "labelY": "", "color": "ff7e22"}]},
    {"auto": "calibrate"},
    {"label": "Manuell", "items": [{"type": "manual", "y": "mm.I", "x": "mm.U"}]}
  ]
}
```

| Feld | Bedeutung |
|---|---|
| `devices[].type` | Sensortyp aus `sensors.json` |
| `devices[].alias` | Name im Experiment (Buchstaben/Ziffern), Standard = Typ |
| `calc[]` | `a op b`, `a`/`b` = Größe desselben Geräts oder Zahl, `op` = `+ - * /`. Danach nutzbar als `alias.key`, auch im Export. Name darf auch bei anderer Groß-/Kleinschreibung nicht schon vorkommen. |
| `tabs[].buttons` | `false` = keine Befehls-Buttons (Tarieren, Nullen) in diesem Tab |
| `{"auto": "calibrate"}` | Position der Debug- und Kalibrieren-Tabs (fehlt er: am Ende) |
| `x` (Diagramm) | `t` Zeit der Box, `th` Handy-Zeit, `alias.größe` |
| `x` (Manuell) | leer = Nummer, `t` = Zeit der Box, `alias.größe` |
| `style` | leer = automatisch (Punkte, wenn x eine Größe ist), `lines`, `dots` |
| `color` | eine der Generatorfarben als Hex ohne `#`; leer = feste Farbe je Größe |
| leere Felder | Standard (z. B. Beschriftung aus dem Größennamen) |

## Test

```bash
bash tools/test_gen.sh
```

vergleicht `tools/gen.py` und `generator/gen.js` (Beispiele der Kurzschreibweise, Layouts mit Rechengrößen/Log-Achsen, Fehlermeldungen) und prüft den Roundtrip über `gen.py --from`. Mit `OLD=pfad/gen.py` zusätzlich gegen einen alten Stand (ohne Layout-Kommentar).
