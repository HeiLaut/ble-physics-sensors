#!/usr/bin/env bash
# Vergleicht tools/gen.py mit generator/gen.js (gleiche Ausgabe) und prueft den Roundtrip --from.
# Optional: OLD=pfad/zum/alten/gen.py vergleicht zusaetzlich mit einem alten Stand (ohne Layout-Kommentar).
# Aufruf aus dem Repo-Root: bash tools/test_gen.sh   (GEN=... fuer anderes gen.py)
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
GEN="${GEN:-$ROOT/tools/gen.py}"
CAT="$ROOT/sensors.json"
T="$(mktemp -d)"
trap 'rm -rf "$T"' EXIT
fails=0; n=0; i=0

check() { # name, Kommando-Ergebnis
  n=$((n+1))
  if [ "$2" = ok ]; then echo "ok    $1"; else echo "FEHLER $1: $2"; fails=$((fails+1)); fi
}

# 1) Kurzschreibweise: Python -> Layout -> JS, Roundtrip, ggf. alter Stand
while IFS= read -r args; do
  [ -z "$args" ] && continue
  i=$((i+1)); p="$T/c$i"
  # shellcheck disable=SC2086
  python3 "$GEN" -c "$CAT" $args -o "$p.py.phyphox" >/dev/null 2>"$p.py.err" || { check "$args" "gen.py bricht ab: $(cat "$p.py.err")"; continue; }
  # shellcheck disable=SC2086
  python3 "$GEN" -c "$CAT" $args --dump-layout >"$p.json"
  node "$ROOT/generator/gen.js" "$p.json" "$CAT" >"$p.js.phyphox" 2>"$p.js.err"
  r=ok
  cmp -s "$p.py.phyphox" "$p.js.phyphox" || r="Python und JS verschieden"
  cmp -s "$p.py.err" "$p.js.err" || r="Warnungen verschieden"
  python3 "$GEN" -c "$CAT" --from "$p.py.phyphox" -o "$p.rt.phyphox" >/dev/null 2>&1
  cmp -s "$p.py.phyphox" "$p.rt.phyphox" || r="Roundtrip --from verschieden"
  if [ -n "${OLD:-}" ]; then
    # shellcheck disable=SC2086
    python3 "$OLD" -c "$CAT" $args -o "$p.old.phyphox" >/dev/null 2>&1
    head -n -1 "$p.py.phyphox" | cmp -s - "$p.old.phyphox" || r="anders als alter Stand"
  fi
  check "$args" "$r"
done <<'EOF'
-d magnet
-d licht
-d laser -v laser.s -v laser.s,laser.v
-d multimeter -v multimeter.I:multimeter.U
-d multimeter -d kraft -v kraft.F:multimeter.I --debug
-d laser -d magnet -v magnet.B:laser.s -t Magnetfeld
-d a=multimeter -d b=multimeter -v a.U,b.U
-d lichtschranke -d magnet -v lichtschranke.T -v lichtschranke.n:th,magnet.B:th
-d lichtschranke -d magnet -v magnet.B:lichtschranke.n
-d multimeter -m multimeter.I:multimeter.U
-d kraft -m kraft.F
-d kraft -m kraft.F:t
-d licht -d lichtschranke -m licht.E:lichtschranke.n
-d kraft -d kraft -v kraft.F,kraft2.F:kraft.m -m kraft2.F:kraft.F -m kraft.m:t --debug
EOF

# 2) Layouts mit den neuen Funktionen (Werte allein, Rechengroessen, Achsen, Sonderzeichen)
cat >"$T/feat.json" <<'EOF'
{"title": "Leistung --test & <Co>", "debug": true,
 "devices": [{"alias": "mm", "type": "multimeter"}, {"alias": "k", "type": "kraft"}],
 "calc": [{"dev": "mm", "key": "P", "a": "U", "op": "*", "b": "I", "unit": "mW", "label": "Leistung"},
          {"dev": "k", "key": "mkg", "a": "m", "op": "/", "b": "1000", "unit": "kg"},
          {"dev": "k", "key": "G", "a": "9.81", "op": "-", "b": "F", "unit": "N"}],
 "tabs": [
  {"label": "Nur Werte", "items": [{"type": "value", "y": "mm.U", "precision": 3}, {"type": "value", "y": "mm.P", "label": "P"}]},
  {"label": "Log & \"Achsen\" 'x'", "items": [
     {"type": "graph", "y": "mm.P", "x": "mm.U", "style": "lines", "logY": true, "labelX": "Spannung", "label": "P über U"},
     {"type": "graph", "y": "k.mkg", "x": "th", "logX": true, "color": "e040fb"}]},
  {"auto": "calibrate"},
  {"label": "Manuell P", "buttons": true, "items": [{"type": "manual", "y": "mm.P", "x": "k.mkg"}, {"type": "graph", "y": "k.F"}]}
 ]}
EOF
echo '{"devices": [{"type": "laser"}], "calc": [{"dev": "laser", "key": "sm", "a": "s", "op": "/", "b": "100", "unit": "m"}], "tabs": []}' >"$T/def.json"
for f in feat def; do
  p="$T/$f"
  python3 "$GEN" -c "$CAT" --layout "$p.json" -o "$p.py.phyphox" >/dev/null 2>&1
  node "$ROOT/generator/gen.js" "$p.json" "$CAT" >"$p.js.phyphox" 2>/dev/null
  r=ok
  cmp -s "$p.py.phyphox" "$p.js.phyphox" || r="Python und JS verschieden"
  python3 -c "import sys, xml.dom.minidom as m; m.parse(sys.argv[1])" "$p.py.phyphox" 2>/dev/null || r="kein gueltiges XML"
  check "Layout $f" "$r"
done

# 3) Fehlermeldungen gleich
for bad in '{"devices": [{"type": "foo"}]}' '{"devices": [{"type": "kraft"}], "tabs": [{"label": "x", "items": [{"type": "graph", "y": "kraft.X"}]}]}' \
           '{"devices": [{"type": "kraft"}], "calc": [{"dev": "kraft", "key": "f", "a": "F", "op": "*", "b": "2"}]}' '{"devices": []}'; do
  echo "$bad" >"$T/bad.json"
  a=$(python3 "$GEN" -c "$CAT" --layout "$T/bad.json" -o /dev/null 2>&1 >/dev/null)
  b=$(node "$ROOT/generator/gen.js" "$T/bad.json" "$CAT" 2>&1 >/dev/null)
  [ -n "$a" ] && [ "$a" = "$b" ] && check "Fehler: $a" ok || check "Fehler $bad" "py: '$a' js: '$b'"
done

echo "$n Tests, $fails Fehler"
[ "$fails" -eq 0 ]
