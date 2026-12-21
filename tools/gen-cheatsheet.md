# gen.py – Kurzanleitung

Erzeugt phyphox-Experimente (`.phyphox`) für die BLE-Sensorboxen aus `sensors.json`.
Aufruf aus dem Repo-Root: `python3 tools/gen.py …`

## Optionen

| Option | Bedeutung |
|---|---|
| `--list` | alle Sensoren mit Größen und Befehlen anzeigen |
| `-d typ` | Gerät einbinden (mehrfach möglich) |
| `-d alias=typ` | Gerät mit eigenem Namen (nötig bei zwei gleichen Typen) |
| `-v gerät.y` | Tab mit Wert + Graph y(t) |
| `-v gerät.y:gerät.x` | Tab mit y über x (Punkte), auch geräteübergreifend |
| `-v gerät.y:th` | y über Handy-Zeit (gleiche Uhr für alle Geräte) |
| `-v a,b` | mehrere Graphen in einem Tab (Komma) |
| `-t "Titel"` | Titel des Experiments (Standard: Gerätenamen) |
| `-o datei.phyphox` | Ausgabedatei (Standard: `typ1_typ2.phyphox` im aktuellen Ordner) |
| `--debug` | je Größe ein zusätzlicher Tab über Handy-Zeit |
| `-m gerät.y:gerät.x` | Tab mit manueller Aufnahme: Button „Aufnehmen“ speichert das Wertepaar (auch zwei Boxen) |
| `-m gerät.y` / `-m gerät.y:t` | manuelle Aufnahme von y gegen Nummer 1, 2, 3 … bzw. gegen Zeit der Box |
| `--header -` | UUIDs als C-`#define`s ausgeben (zum Abgleich mit Sketchen) |

- Ohne `-v`: ein Tab pro Größe jedes Geräts.
- Jedes `-v` ist ein Tab, Reihenfolge wie angegeben.
- Buttons (Tarieren, Nullen) erscheinen automatisch in jedem Tab des Geräts; Eingabefelder (Kalibrieren) in eigenem Tab.

## Sensoren und Größen

| Typ | Größen | Befehle |
|---|---|---|
| `multimeter` | `U` (V), `I` (mA) | – |
| `kraft` | `F` (N), `m` (g) | Tarieren, Kalibrieren |
| `magnet` | `Bx`, `By`, `Bz`, `B` (mT) | Nullen |
| `temperatur` | `T1`, `T2` (°C) | – |
| `druck` | `p` (hPa), `T` (°C) | – |
| `laser` | `s` (cm), `v` (cm/s) | Nullen |
| `ultraschall` | `s` (cm), `v` (cm/s) | – |
| `umwelt` | `T`, `RH`, `AQI`, `TVOC`, `eCO2` | – |
| `lichtschranke` | `tL`, `tV`, `T`, `n`, `tE` | – |
| `licht` | `E` (lx), `IR` (%) | – |

## Beispiele

```bash
python3 tools/gen.py -d magnet -o magnet.phyphox                       # ein Gerät, alle Größen
python3 tools/gen.py -d laser -v laser.s -v laser.s,laser.v            # Tab s, Tab s+v
python3 tools/gen.py -d multimeter -v multimeter.I:multimeter.U        # Kennlinie I(U)
python3 tools/gen.py -d multimeter -d kraft -v kraft.F:multimeter.I    # F über I, zwei Boxen
python3 tools/gen.py -d laser -d magnet -v magnet.B:laser.s -t "Magnetfeld über Abstand"
python3 tools/gen.py -d a=multimeter -d b=multimeter -v a.U,b.U        # zwei gleiche Boxen
python3 tools/gen.py -d lichtschranke -d magnet -v lichtschranke.T -v lichtschranke.n:th,magnet.B:th
python3 tools/gen.py -d multimeter -m multimeter.I:multimeter.U        # Kennlinie Punkt für Punkt
python3 tools/gen.py -d kraft -m kraft.F                               # F gegen Nummer der Messung
python3 tools/gen.py -d licht -d lichtschranke -m licht.E:lichtschranke.n   # E bei Durchgang n
```

## Manuelle Aufnahme (`-m`)

- Je `-m` ein Tab „Manuell y(x)“: aktuelle Werte, Anzahl, Buttons „Aufnehmen“ und „Alle löschen“, Punkte-Diagramm. Im Export ein eigener Satz „Manuell 1“, „Manuell 2“ …
- „Aufnehmen“ nimmt die Werte im Moment des Drückens, deshalb passt das auch über zwei Boxen und mit der Lichtschranke (anders als `y:x` in `-v`).
- Messung muss laufen (▶).

## Layout-JSON und Web-Generator

Der Web-Generator (`generator/`, Anleitung und Format in `generator/README.md`) und gen.py nutzen dasselbe Layout-JSON. Damit gehen auch Dinge, die die Kurzschreibweise nicht kann: Werte ohne Graph, Rechengrößen (`P = U·I`), Log-Achsen, eigene Achsenbeschriftungen, Linie/Punkte.

| Option | Bedeutung |
|---|---|
| `--layout datei.json` | Experiment aus Layout-JSON erzeugen (statt `-d/-v/-m`) |
| `--from datei.phyphox` | Layout aus einer erzeugten Datei lesen und neu erzeugen (z. B. nach Katalog-Änderung) |
| `--dump-layout` | Layout zur Kurzschreibweise ausgeben, z. B. als Startpunkt für den Web-Generator |

```bash
python3 tools/gen.py --layout leistung.json -o leistung.phyphox
python3 tools/gen.py --from magnet.phyphox -o magnet.phyphox
python3 tools/gen.py -d multimeter -v multimeter.I:multimeter.U --dump-layout > kennlinie.json
python3 -m http.server     # Web-Generator lokal: http://localhost:8000/generator/
bash tools/test_gen.sh     # gen.py und generator/gen.js vergleichen
```

- Jede erzeugte Datei enthält am Ende das Layout als Kommentar `<!-- gen-layout … -->`.
- Änderungen am Generator immer in `tools/gen.py` **und** `generator/gen.js`, danach `tools/test_gen.sh`.

## Lichtschranke kombinieren

- Die Lichtschranke sendet nur bei einem Durchgang (Ereignis-Gerät, `"event": "tE"` im Katalog). Zeitachse ist die Ereigniszeit `tE`, t = 0 beim ersten Durchgang.
- Mit anderen Boxen nur über die Handy-Zeit kombinieren: `-v lichtschranke.n:th,magnet.B:th`. Geräteübergreifend `y:x` passt nicht (gen.py warnt).

## Gut zu wissen

- Reihenfolge der `-d` = Reihenfolge der Bluetooth-Auswahldialoge in phyphox.
- Geräteübergreifende Diagramme (y über x von zwei Boxen) paart phyphox nach Index, nicht nach Zeit → nur sinnvoll, wenn beide Boxen im gleichen Takt senden (20 ms) und für langsame Größen.
- Befehle vom Handy (Buttons) kommen nur bei laufender Messung (▶) an.
- Neue Sensoren/Größen nur in `sensors.json` **anhängen**, Nummern nie ändern (UUIDs hängen daran).
