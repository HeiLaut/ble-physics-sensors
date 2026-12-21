#!/usr/bin/env python3
"""phyphox-Generator fuer die BLE-Sensorboxen (Rohsender).

Beispiele:
  python3 tools/gen.py --list
  python3 tools/gen.py -d multimeter -v multimeter.U -v multimeter.I:multimeter.U
  python3 tools/gen.py -d multimeter -d kraft -v multimeter.U,multimeter.I -v multimeter.I:kraft.F
  python3 tools/gen.py -d a=multimeter -d b=multimeter -v a.U,b.U
  python3 tools/gen.py --layout kennlinie.json        # Layout aus dem Web-Generator
  python3 tools/gen.py --from alt.phyphox             # erzeugte Datei neu erzeugen
  python3 tools/gen.py --header -

-d [alias=]typ      Geraet einbinden (Reihenfolge = Reihenfolge der Auswahldialoge)
-v y[:x][,y2[:x2]]  ein Tab; ohne x: Wert + y(t), mit x: y ueber x (Punkte)
                    x = th: y ueber Handy-Zeit (Empfangszeit in phyphox, fuer alle
                    Geraete gleiche Uhr), z. B. -v kraft.F:th,multimeter.I:th
                    ohne -v: ein Tab pro Groesse jedes Geraets
                    Ereignis-Geraete (Lichtschranke) mit anderen Boxen nur ueber
                    Handy-Zeit kombinieren, z. B. -v lichtschranke.n:th,magnet.B:th
--debug             haengt je Groesse einen Tab y(t_Handy) an
-m y[:x]            Tab mit manueller Aufnahme: Button "Aufnehmen" speichert die
                    aktuellen Werte. x = andere Groesse (auch andere Box), t (Zeit
                    der Box) oder leer (Nummer 1, 2, 3, ...)
--layout DATEI      Layout-JSON (gleiches Format wie der Web-Generator generator/)
--from DATEI        Layout aus einer erzeugten .phyphox-Datei lesen (Kommentar gen-layout)
--dump-layout       Layout zur Kurzschreibweise ausgeben statt Datei erzeugen
Befehle (cmd im Katalog) werden immer erzeugt: Buttons in jedem Tab des Geraets,
Eingabefelder (z. B. Kalibrieren) in einem eigenen Tab.

Der Python-Generator und generator/gen.js muessen dieselbe Ausgabe liefern
(Test: tools/test_gen.sh).
"""
import argparse, json, re, sys
from pathlib import Path
from xml.sax.saxutils import escape, quoteattr

ROOT = Path(__file__).resolve().parent.parent
# Graphfarben als Hex (RRGGBB ohne #), phyphox kennt nicht alle Farbnamen (z. B. kein purple)
COLORS = ["ff7e22", "39a7ff", "2ec22e", "fe005d", "e040fb", "eeee00", "ffffff"]
KEY = re.compile(r"[A-Za-z][A-Za-z0-9]*$")
NUM = re.compile(r"[-+]?(\d+\.?\d*|\.\d+)([eE][-+]?\d+)?$")
# Rechengroessen: op -> (Modul, Rolle a, Rolle b, Rolle Ergebnis)
OPS = {"+": ("add", "summand", "summand", "sum"),
       "-": ("subtract", "minuend", "subtrahend", "difference"),
       "*": ("multiply", "factor", "factor", "product"),
       "/": ("divide", "dividend", "divisor", "quotient")}
LAYOUT_TAG = "gen-layout"


class GenError(Exception):
    pass


def fail(msg):
    raise GenError(msg)


def load(path):
    data = json.loads(Path(path).read_text(encoding="utf-8"))
    base = data["base"]
    cat = {}
    for typ, s in data["sensors"].items():
        uid = lambda nr, i=s["id"]: f"{base}-{i:04x}-4000-8000-{nr:012x}"
        ev = s.get("event")
        tx = uid(next(q["nr"] for q in s["q"] if q["key"] == ev)) if ev else uid(1)
        cat[typ] = dict(name=s["name"], id=s["id"], service=uid(0), time=uid(1), tx=tx, event=ev,
                        ch={q["key"]: dict(q, uuid=uid(q["nr"])) for q in s["q"]},
                        cmd={c["key"]: dict(c, uuid=uid(c["nr"])) for c in s.get("cmd", [])})
    return cat


def header(cat):
    out = ["// Automatisch erzeugt von tools/gen.py aus sensors.json - nicht von Hand aendern.",
           "#pragma once", ""]
    for typ, c in cat.items():
        p = typ.upper()
        out.append(f"// {c['name']}")
        out.append(f'#define {p}_SERVICE_UUID "{c["service"]}"')
        out.append(f'#define {p}_CHAR_UUID_t "{c["time"]}"')
        for k, q in c["ch"].items():
            out.append(f'#define {p}_CHAR_UUID_{k} "{q["uuid"]}"  // {q["label"]} ({q["unit"]})')
        for k, q in c["cmd"].items():
            out.append(f'#define {p}_CMD_UUID_{k} "{q["uuid"]}"  // Befehl: {q["label"]} ({q["type"]})')
        out.append("")
    return "\n".join(out)


def cli_to_layout(cat, devs, views_arg, manual=(), title=None, debug=False):
    """Kurzschreibweise (-d/-v/-m) -> Layout, mit festen Farben wie im alten gen.py."""
    devices, aliases = [], []
    for s in devs:
        alias, typ = s.split("=", 1) if "=" in s else (None, s)
        if typ not in cat:
            fail(f"Unbekannter Sensortyp '{typ}'. Bekannt: {', '.join(cat)}")
        if alias is None:
            alias, i = typ, 2
            while alias in aliases:
                alias, i = f"{typ}{i}", i + 1
        aliases.append(alias)
        devices.append({"alias": alias, "type": typ})
    if not views_arg:
        views_arg = [f"{d['alias']}.{k}" for d in devices for k in cat[d["type"]]["ch"]]
    if debug:
        views_arg = list(views_arg) + [f"{d['alias']}.{k}:th" for d in devices for k in cat[d["type"]]["ch"]]
    tabs, n = [], 0
    for v in views_arg:
        vals, grs = [], []
        for g in v.split(","):
            y, _, x = g.partition(":")
            col = COLORS[n % len(COLORS)]; n += 1
            vals.append({"type": "value", "y": y, "color": col})
            grs.append({"type": "graph", "y": y, "x": x or "t", "color": col})
        tabs.append({"label": v, "items": vals + grs})
    tabs.append({"auto": "calibrate"})
    for m in manual:
        y, _, x = m.partition(":")
        xl = "t" if x == "t" else (x.partition(".")[2] if x else "Nr")
        tabs.append({"label": f"Manuell {y.partition('.')[2]}({xl})", "buttons": False,
                     "items": [{"type": "manual", "y": y, "x": x}]})
    return {"title": title, "debug": False, "devices": devices, "calc": [], "tabs": tabs}


def layout_from_phyphox(text):
    m = re.search(r"<!-- " + LAYOUT_TAG + r" (.*?) -->", text, re.S)
    if not m:
        fail("Datei enthaelt kein Layout (nicht mit gen.py/Web-Generator erzeugt?).")
    return json.loads(m.group(1))


def layout_comment(layout):
    js = json.dumps(layout, ensure_ascii=False, separators=(",", ":")).replace("--", "-\\u002d")
    return f"<!-- {LAYOUT_TAG} {js} -->\n"


def build(cat, layout):
    """Layout -> (phyphox-XML, Geraete, Warnungen). Muss mit build() in generator/gen.js uebereinstimmen."""
    warn = []
    dev = {}
    for d in layout.get("devices") or []:
        typ = d.get("type")
        alias = d.get("alias") or typ
        if typ not in cat:
            fail(f"Unbekannter Sensortyp '{typ}'. Bekannt: {', '.join(cat)}")
        if not KEY.match(alias):
            fail(f"Alias '{alias}' ungueltig (nur Buchstaben und Ziffern, vorne ein Buchstabe).")
        if alias in dev:
            fail(f"Alias '{alias}' doppelt.")
        dev[alias] = dict(cat[typ], calc={})
    if not dev:
        fail("Kein Geraet eingebunden.")
    multi = len(dev) > 1

    # Rechengroessen (a op b, a/b = Groesse desselben Geraets oder Zahl)
    for c in layout.get("calc") or []:
        d, key = c.get("dev"), c.get("key") or ""
        if d not in dev:
            fail(f"Rechengroesse '{key}': Geraet '{d}' nicht eingebunden.")
        if not KEY.match(key):
            fail(f"Rechengroesse '{key}': Name ungueltig (nur Buchstaben und Ziffern, vorne ein Buchstabe).")
        used = [k.lower() for k in list(dev[d]["ch"]) + list(dev[d]["calc"])]
        if key.lower() in used:
            fail(f"Rechengroesse '{key}': Name gibt es bei '{d}' schon (Gross-/Kleinschreibung zaehlt nicht).")
        a, b, op = str(c.get("a", "")).strip(), str(c.get("b", "")).strip(), c.get("op")
        for o in (a, b):
            if o not in dev[d]["ch"] and not NUM.match(o):
                fail(f"Rechengroesse '{key}': '{o}' ist weder Groesse von '{d}' noch Zahl.")
        if a not in dev[d]["ch"] and b not in dev[d]["ch"]:
            fail(f"Rechengroesse '{key}': mindestens ein Operand muss eine Groesse sein.")
        if op not in OPS:
            fail(f"Rechengroesse '{key}': Rechenzeichen '{op}' unbekannt (+ - * /).")
        dev[d]["calc"][key] = dict(key=key, a=a, b=b, op=op, unit=c.get("unit") or "",
                                   label=c.get("label") or key)

    def ref(r):
        d, _, k = (r or "").partition(".")
        if d not in dev:
            fail(f"Geraet '{d}' nicht eingebunden (-d). Vorhanden: {', '.join(dev)}")
        c = dev[d]
        if k in c["ch"]:
            return d, k, c["ch"][k]["unit"]
        if k in c["calc"]:
            return d, k, c["calc"][k]["unit"]
        fail(f"Groesse '{k}' gibt es bei '{d}' nicht. Vorhanden: {', '.join(list(c['ch']) + list(c['calc']))}")

    def lab(text, al):
        return f"{text} ({al})" if multi else text

    def th(d, k):  # Handy-Zeit; Rechengroesse nimmt die ihres ersten Operanden, der eine Groesse ist
        c = dev[d]["calc"].get(k)
        if c:
            k = c["a"] if c["a"] in dev[d]["ch"] else c["b"]
        return f"{d}_{k}_th"

    qcol = {}  # Standardfarbe je Groesse
    for al, c in dev.items():
        for k in list(c["ch"]) + list(c["calc"]):
            qcol[f"{al}.{k}"] = COLORS[len(qcol) % len(COLORS)]

    # Tabs: ohne eigene Tabs einer pro Groesse; Debug- und Kalibrieren-Tabs an der Stelle {"auto": ...}
    tabs = list(layout.get("tabs") or [])
    if not any("auto" not in t for t in tabs):
        tabs = [{"label": f"{al}.{k}", "items": [{"type": "value", "y": f"{al}.{k}"},
                                                 {"type": "graph", "y": f"{al}.{k}", "x": "t"}]}
                for al, c in dev.items() for k in list(c["ch"]) + list(c["calc"])] + tabs
    manual = [it for t in tabs for it in t.get("items") or [] if it.get("type") == "manual"]

    # -m: aktueller Wert in eigenem Container mit nur einem Platz, direkt vom Bluetooth-Eingang
    # (der Button kopiert sonst den ganzen Container); Rechengroessen daraus berechnet
    curs, ccur = {}, {}

    def need_cur(d, k):
        c = dev[d]["calc"].get(k)
        if c:
            for o in (c["a"], c["b"]):
                if o in dev[d]["ch"]:
                    need_cur(d, o)
            ccur.setdefault(d, {})[k] = c
        else:
            curs.setdefault(d, {})[f"{d}_{k}__cur"] = dev[d]["ch"][k]["uuid"]

    for it in manual:
        y, x = it.get("y"), it.get("x") or ""
        for r in (y, x):
            if "." in r:
                d, k, _ = ref(r)
                need_cur(d, k)
        if x == "t":
            d = ref(y)[0]
            curs.setdefault(d, {})[f"{d}__tcur"] = dev[d]["tx"]

    def calc_xml(al, c, suf):
        tag, r1, r2, ro = OPS[c["op"]]

        def operand(o, role):
            if o in dev[al]["ch"]:
                return f'<input as="{role}" keep="true">{al}_{o}{suf}</input>'
            return f'<input as="{role}" type="value">{o}</input>'
        return (f'<{tag}>{operand(c["a"], r1)}{operand(c["b"], r2)}'
                f'<output as="{ro}">{al}_{c["key"]}{suf}</output></{tag}>')

    cont, inp, out, ana = [], [], [], []
    for al, c in dev.items():
        cont += [f'<container size="0">{al}__t</container>',
                 f'<container size="0">{al}__tv</container>',
                 f'<container>{al}__t0</container>']
        outs = f'<output char="{c["tx"]}" conversion="string">{al}__t</output>'
        for k, q in c["ch"].items():
            cont += [f'<container size="0">{al}_{k}</container>',
                     f'<container size="0">{al}_{k}_th</container>']
            outs += (f'<output char="{q["uuid"]}" conversion="string">{al}_{k}</output>'
                     f'<output char="{q["uuid"]}" extra="time">{al}_{k}_th</output>')
        for k in c["calc"]:
            cont.append(f'<container size="0">{al}_{k}</container>')
        for name, uuid in curs.get(al, {}).items():
            cont.append(f'<container size="1">{name}</container>')
            outs += f'<output char="{uuid}" conversion="string">{name}</output>'
        for k in ccur.get(al, {}):
            cont.append(f'<container size="1">{al}_{k}__cur</container>')
        inp.append(f'<bluetooth id="{al}" uuid="{c["service"]}" mode="notification">{outs}</bluetooth>')
        ana.append(f'<first><input as="value" keep="true">{al}__t</input>'
                   f'<output as="first">{al}__t0</output></first>'
                   f'<subtract><input keep="true">{al}__t</input>'
                   f'<input keep="true">{al}__t0</input><output>{al}__tv</output></subtract>')
        ana += [calc_xml(al, cc, "") for cc in c["calc"].values()]
        ana += [calc_xml(al, cc, "__cur") for cc in ccur.get(al, {}).values()]
        # Befehle Smartphone -> Box (gleiche id = gleiche Verbindung)
        if c["cmd"]:
            w = ""
            for k, q in c["cmd"].items():
                buf = f"{al}_cmd_{k}"
                if q["type"] == "button":
                    cont.append(f'<container size="1">{buf}</container>')
                    w += (f'<input char="{q["uuid"]}" conversion="float32LittleEndian" '
                          f'keep="false">{buf}</input>')
                else:  # edit, gesendet beim Druck auf den zugehoerigen Button
                    cont += [f'<container size="1">{buf}</container>',
                             f'<container size="1">{buf}_btn</container>']
                    w += (f'<input char="{q["uuid"]}" conversion="float32LittleEndian" '
                          f'triggerId="{buf}">{buf}</input>')
            out.append(f'<bluetooth id="{al}" uuid="{c["service"]}">{w}</bluetooth>')

    def buttons(al):
        h = ""
        for k, q in dev[al]["cmd"].items():
            if q["type"] == "button":
                h += (f'<button label={quoteattr(lab(q["label"], al))}>'
                      f'<input type="value">1</input><output>{al}_cmd_{k}</output></button>')
        return h

    man_cont, man_ana, man_exp = [], [], []

    def value_xml(it, used):
        yd, yk, yu = ref(it.get("y"))
        used.append(yd)
        col = it.get("color") or qcol[f"{yd}.{yk}"]
        prec = int(it.get("precision", 2))
        return (f'<value label={quoteattr(it.get("label") or lab(yk, yd))} color="{col}" size="2" '
                f'precision="{prec}" unit={quoteattr(yu)}><input>{yd}_{yk}</input></value>')

    def graph_xml(it, used):
        y, x = it.get("y"), it.get("x") or "t"
        yd, yk, yu = ref(y)
        col = it.get("color") or qcol[f"{yd}.{yk}"]
        if x == "th":  # Handy-Zeit (Empfang der Groesse in phyphox)
            xin, xl, xun, dots = th(yd, yk), "t_Handy", "s", False
            used.append(yd)
        elif x != "t":
            xd, xk, xu = ref(x)
            if xd != yd and (dev[xd]["event"] or dev[yd]["event"]):
                warn.append(f"Warnung: {y}:{x} paart nach Index, passt bei Ereignis-Geraeten nicht. "
                            f"Handy-Zeit nutzen: -v {y}:th,{x}:th")
            xin, xl, xun, dots = f"{xd}_{xk}", xk, xu, True
            used += [yd, xd]
        else:
            xin, xl, xun, dots = f"{yd}__tv", "t", "s", False
            used.append(yd)
        st = it.get("style") or ""
        dots = True if st == "dots" else False if st == "lines" else dots
        style = ' style="dots"' if dots else ""
        logs = "".join(f' {a}="true"' for a in ("logX", "logY") if it.get(a))
        return (f'<graph label={quoteattr(it.get("label") or lab(f"{yk}({xl})", yd))}{style} '
                f'labelX={quoteattr(it.get("labelX") or xl)} labelY={quoteattr(it.get("labelY") or yk)} '
                f'unitX={quoteattr(xun)} unitY={quoteattr(yu)} partialUpdate="true"{logs} color="{col}">'
                f'<input axis="x">{xin}</input><input axis="y">{yd}_{yk}</input></graph>')

    # Manuelle Aufnahme: Button kopiert die aktuellen Werte in Zwischen-Container (__ynew, __xnew),
    # die Analyse haengt sie an die Messreihe (__y, __x) an
    def manual_xml(it, used):
        i = len(man_exp) + 1
        y, x = it.get("y"), it.get("x") or ""
        yd, yk, yu = ref(y)
        used.append(yd)
        yin = f"{yd}_{yk}__cur"
        p = f"man{i}"
        man_cont.extend([f'<container size="0">{p}__y</container>', f'<container size="0">{p}__x</container>',
                         f'<container size="1">{p}__ynew</container>', f'<container size="1">{p}__xnew</container>',
                         f'<container size="1">{p}__n</container>'])
        for v in ("y", "x"):
            man_ana.append(f'<append><input as="in">{p}__{v}new</input>'
                           f'<output as="out" append="true">{p}__{v}</output></append>')
        man_ana.append(f'<count><input as="buffer" keep="true">{p}__y</input>'
                       f'<output as="count">{p}__n</output></count>')
        if x == "t":  # Zeit der Box ab Start = aktuelle Zeit - erste Zeit
            xin, xl, xun = f"{p}__xcur", "t", "s"
            man_cont.append(f'<container size="1">{xin}</container>')
            man_ana.append(f'<subtract><input keep="true">{yd}__tcur</input><input keep="true">{yd}__t0</input>'
                           f'<output>{xin}</output></subtract>')
        elif x:
            xd, xk, xun = ref(x)
            used.append(xd)
            xin, xl = f"{xd}_{xk}__cur", xk
        else:  # Nummer der Messung = Anzahl + 1
            xin, xl, xun = f"{p}__next", "Nr", ""
            man_cont.append(f'<container size="1">{xin}</container>')
            man_ana.append(f'<add><input type="value">1</input><input as="summand" keep="true">{p}__n</input>'
                           f'<output as="sum">{xin}</output></add>')
        h = ('<info label="Messung muss laufen (Start). Aufnehmen speichert die aktuellen Werte."/>'
             f'<value label={quoteattr(lab(yk, yd))} size="2" precision="2" unit={quoteattr(yu)}>'
             f'<input>{yin}</input></value>')
        if x:
            h += (f'<value label={quoteattr(xl)} size="2" precision="2" unit={quoteattr(xun)}>'
                  f'<input>{xin}</input></value>')
        h += (f'<value label="Anzahl" precision="0"><input>{p}__n</input></value>'
              f'<button label="Aufnehmen"><input>{yin}</input><output>{p}__ynew</output>'
              f'<input>{xin}</input><output>{p}__xnew</output></button>'
              f'<button label="Alle löschen"><input type="empty"/><output>{p}__y</output>'
              f'<input type="empty"/><output>{p}__x</output></button>'
              f'<graph label={quoteattr(f"{yk}({xl})")} style="dots" labelX={quoteattr(xl)} '
              f'labelY={quoteattr(yk)} unitX={quoteattr(xun)} unitY={quoteattr(yu)} color="{COLORS[0]}">'
              f'<input axis="x">{p}__x</input><input axis="y">{p}__y</input></graph>')
        xcol = f"{xl} ({xun})" if xun else xl
        man_exp.append(f'<set name="Manuell {i}"><data name={quoteattr(xcol)}>{p}__x</data>'
                       f'<data name={quoteattr(f"{yk} ({yu})")}>{p}__y</data></set>')
        return h

    render = {"value": value_xml, "graph": graph_xml, "manual": manual_xml}

    def tab_xml(t):
        h, used = "", {"value": [], "graph": [], "manual": []}
        for it in t.get("items") or []:
            typ = it.get("type")
            if typ not in render:
                fail(f"Unbekanntes Element '{typ}' in Tab '{t.get('label')}'.")
            h += render[typ](it, used[typ])
        if t.get("buttons", True):  # Befehls-Buttons der genutzten Geraete
            als = dict.fromkeys(used["graph"] + used["value"] + used["manual"])
            h += "".join(buttons(al) for al in als)
        return f'<view label={quoteattr(t.get("label") or "")}>{h}</view>'

    def auto_views():
        v = []
        if layout.get("debug"):
            v += [tab_xml({"label": f"{al}.{k}:th", "items": [{"type": "value", "y": f"{al}.{k}"},
                                                               {"type": "graph", "y": f"{al}.{k}", "x": "th"}]})
                  for al, c in dev.items() for k in c["ch"]]
        # Tab fuer Eingabefelder (z. B. Kalibrieren)
        for al, c in dev.items():
            edits = ""
            for k, q in c["cmd"].items():
                if q["type"] == "edit":
                    buf = f"{al}_cmd_{k}"
                    edits += (f'<edit label={quoteattr(q["label"])} unit={quoteattr(q.get("unit", ""))} '
                              f'signed="false" decimal="true"><output>{buf}</output></edit>'
                              f'<button label={quoteattr(q["button"])}><input type="value">1</input>'
                              f'<output>{buf}_btn</output><trigger>{buf}</trigger></button>')
            if edits:
                info = ('<info label="Messung muss laufen (Start), damit die Eingabe '
                        'zum Sensor gesendet wird."/>')
                v.append(f'<view label={quoteattr(lab("Kalibrieren", al))}>{info}{edits}</view>')
        return v

    views, placed = [], False
    for t in tabs:
        if "auto" in t:
            if not placed:
                views += auto_views()
                placed = True
        else:
            views.append(tab_xml(t))
    if not placed:
        views += auto_views()
    cont += man_cont
    ana += man_ana

    # Export: pro Geraet ein Satz mit Zeit und allen Groessen
    exp = ""
    for al, c in dev.items():
        exp += f'<set name={quoteattr(al)}><data name="t (s)">{al}__tv</data>'
        for k, q in c["ch"].items():
            exp += (f'<data name={quoteattr(f"{k} ({q["unit"]})")}>{al}_{k}</data>'
                    f'<data name={quoteattr(f"t_Handy {k} (s)")}>{al}_{k}_th</data>')
        for k, q in c["calc"].items():
            exp += f'<data name={quoteattr(f"{k} ({q["unit"]})")}>{al}_{k}</data>'
        exp += "</set>"
    exp += "".join(man_exp)

    title = layout.get("title") or " + ".join(c["name"] for c in dev.values())
    output = f'<output>{"".join(out)}</output>' if out else ""
    xml = ('<?xml version="1.0" encoding="UTF-8"?>\n'
           '<phyphox xmlns="https://phyphox.org/xml" version="1.20" locale="de">'
           f'<title>{escape(title)}</title><category>Sensor-Boxen</category><color>red</color>'
           f'<description>{escape("Erzeugt mit tools/gen.py: " + ", ".join(dev))}</description>'
           f'<data-containers>{"".join(cont)}</data-containers>'
           f'<input>{"".join(inp)}</input>{output}<analysis>{"".join(ana)}</analysis>'
           f'<views>{"".join(views)}</views><export>{exp}</export></phyphox>\n')
    return xml + layout_comment(layout), dev, warn


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("-d", action="append", default=[], metavar="[ALIAS=]TYP")
    ap.add_argument("-v", action="append", default=[], metavar="Y[:X][,...]")
    ap.add_argument("-m", action="append", default=[], metavar="Y[:X]", help="manuelle Aufnahme")
    ap.add_argument("-o", help="Ausgabedatei (.phyphox)")
    ap.add_argument("-t", "--title", help="Titel des Experiments")
    ap.add_argument("-c", "--catalog", default=ROOT / "sensors.json")
    ap.add_argument("--debug", action="store_true", help="je Groesse ein Tab ueber Handy-Zeit")
    ap.add_argument("--layout", metavar="DATEI", help="Layout-JSON (wie Web-Generator)")
    ap.add_argument("--from", dest="src", metavar="DATEI", help="Layout aus erzeugter .phyphox-Datei")
    ap.add_argument("--dump-layout", action="store_true", help="Layout ausgeben statt Datei erzeugen")
    ap.add_argument("--list", action="store_true", help="Sensoren und Groessen auflisten")
    ap.add_argument("--header", metavar="DATEI", help="C-Header mit UUIDs schreiben ('-' = stdout)")
    a = ap.parse_args()

    cat = load(a.catalog)
    if a.list:
        for typ, c in cat.items():
            qs = ", ".join(f"{k} [{q['unit']}]" for k, q in c["ch"].items())
            cm = ", ".join(q["label"] for q in c["cmd"].values())
            print(f"{typ:14} {c['service']}  {qs}" + (f"  | Befehle: {cm}" if cm else "")
                  + ("  (Ereignisse)" if c["event"] else ""))
        return
    if a.header:
        h = header(cat)
        if a.header == "-":
            print(h)
        else:
            Path(a.header).write_text(h + "\n", encoding="utf-8")
            print("geschrieben:", a.header)
        return
    try:
        if a.layout:
            layout = json.loads(Path(a.layout).read_text(encoding="utf-8"))
        elif a.src:
            layout = layout_from_phyphox(Path(a.src).read_text(encoding="utf-8"))
        elif a.d:
            layout = cli_to_layout(cat, a.d, a.v, a.m, a.title, a.debug)
        else:
            ap.error("mindestens ein Geraet mit -d angeben (oder --layout / --from / --list / --header)")
        if a.title and (a.layout or a.src):
            layout["title"] = a.title
        if a.dump_layout:
            print(json.dumps(layout, ensure_ascii=False, indent=2))
            return
        xml, dev, warn = build(cat, layout)
    except GenError as e:
        sys.exit(str(e))
    for w in warn:
        print(w, file=sys.stderr)
    out = a.o or "_".join(dev) + ".phyphox"
    Path(out).write_text(xml, encoding="utf-8")
    print("geschrieben:", out)


if __name__ == "__main__":
    main()
