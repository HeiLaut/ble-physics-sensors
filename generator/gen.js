// phyphox-Generator fuer die BLE-Sensorboxen: JavaScript-Port von build() aus tools/gen.py.
// Beide muessen dieselbe Ausgabe liefern (Test: tools/test_gen.sh).
// Im Browser: globales Objekt GEN. Unter Node: node generator/gen.js layout.json [sensors.json]
(function (root) {
  "use strict";

  const COLORS = ["ff7e22", "39a7ff", "2ec22e", "fe005d", "e040fb", "eeee00", "ffffff"];
  const KEY = /^[A-Za-z][A-Za-z0-9]*$/;
  const NUM = /^[-+]?(\d+\.?\d*|\.\d+)([eE][-+]?\d+)?$/;
  // Rechengroessen: op -> [Modul, Rolle a, Rolle b, Rolle Ergebnis]
  const OPS = {
    "+": ["add", "summand", "summand", "sum"],
    "-": ["subtract", "minuend", "subtrahend", "difference"],
    "*": ["multiply", "factor", "factor", "product"],
    "/": ["divide", "dividend", "divisor", "quotient"],
  };
  const LAYOUT_TAG = "gen-layout";

  class GenError extends Error {}
  function fail(msg) { throw new GenError(msg); }

  // wie xml.sax.saxutils.escape / quoteattr in Python
  function escape(s) {
    return String(s).replace(/&/g, "&amp;").replace(/>/g, "&gt;").replace(/</g, "&lt;");
  }
  function quoteattr(s) {
    s = escape(s).replace(/\n/g, "&#10;").replace(/\r/g, "&#13;").replace(/\t/g, "&#9;");
    if (s.includes('"')) {
      if (s.includes("'")) return '"' + s.replace(/"/g, "&quot;") + '"';
      return "'" + s + "'";
    }
    return '"' + s + '"';
  }
  function partition(s, sep) {
    s = s == null ? "" : String(s);
    const i = s.indexOf(sep);
    return i < 0 ? [s, ""] : [s.slice(0, i), s.slice(i + sep.length)];
  }
  const has = (o, k) => Object.prototype.hasOwnProperty.call(o, k);
  const uniq = (a) => [...new Set(a)];

  // sensors.json -> Katalog (wie load() in gen.py)
  function load(data) {
    const base = data.base, cat = {};
    for (const [typ, s] of Object.entries(data.sensors)) {
      const uid = (nr) => `${base}-${s.id.toString(16).padStart(4, "0")}-4000-8000-${nr.toString(16).padStart(12, "0")}`;
      const ev = s.event || null;
      const tx = ev ? uid(s.q.find((q) => q.key === ev).nr) : uid(1);
      const ch = {}, cmd = {};
      for (const q of s.q) ch[q.key] = Object.assign({}, q, { uuid: uid(q.nr) });
      for (const c of s.cmd || []) cmd[c.key] = Object.assign({}, c, { uuid: uid(c.nr) });
      cat[typ] = { name: s.name, id: s.id, service: uid(0), time: uid(1), tx, event: ev, ch, cmd };
    }
    return cat;
  }

  function layoutComment(layout) {
    const js = JSON.stringify(layout).replace(/--/g, "-\\u002d");
    return `<!-- ${LAYOUT_TAG} ${js} -->\n`;
  }

  function layoutFromPhyphox(text) {
    const m = new RegExp("<!-- " + LAYOUT_TAG + " ([\\s\\S]*?) -->").exec(text);
    if (!m) fail("Datei enthaelt kein Layout (nicht mit gen.py/Web-Generator erzeugt?).");
    return JSON.parse(m[1]);
  }

  // Layout -> {xml, dev, warn}. Muss mit build() in tools/gen.py uebereinstimmen.
  function build(cat, layout) {
    const warn = [];
    const dev = {};
    for (const d of layout.devices || []) {
      const typ = d.type, alias = d.alias || typ;
      if (!has(cat, typ)) fail(`Unbekannter Sensortyp '${typ}'. Bekannt: ${Object.keys(cat).join(", ")}`);
      if (!KEY.test(alias)) fail(`Alias '${alias}' ungueltig (nur Buchstaben und Ziffern, vorne ein Buchstabe).`);
      if (has(dev, alias)) fail(`Alias '${alias}' doppelt.`);
      dev[alias] = Object.assign({}, cat[typ], { calc: {} });
    }
    const aliases = Object.keys(dev);
    if (!aliases.length) fail("Kein Geraet eingebunden.");
    const multi = aliases.length > 1;

    // Rechengroessen (a op b, a/b = Groesse desselben Geraets oder Zahl)
    for (const c of layout.calc || []) {
      const d = c.dev, key = c.key || "";
      if (!has(dev, d)) fail(`Rechengroesse '${key}': Geraet '${d}' nicht eingebunden.`);
      if (!KEY.test(key)) fail(`Rechengroesse '${key}': Name ungueltig (nur Buchstaben und Ziffern, vorne ein Buchstabe).`);
      const used = [...Object.keys(dev[d].ch), ...Object.keys(dev[d].calc)].map((k) => k.toLowerCase());
      if (used.includes(key.toLowerCase()))
        fail(`Rechengroesse '${key}': Name gibt es bei '${d}' schon (Gross-/Kleinschreibung zaehlt nicht).`);
      const a = String(c.a == null ? "" : c.a).trim(), b = String(c.b == null ? "" : c.b).trim(), op = c.op;
      for (const o of [a, b])
        if (!has(dev[d].ch, o) && !NUM.test(o)) fail(`Rechengroesse '${key}': '${o}' ist weder Groesse von '${d}' noch Zahl.`);
      if (!has(dev[d].ch, a) && !has(dev[d].ch, b))
        fail(`Rechengroesse '${key}': mindestens ein Operand muss eine Groesse sein.`);
      if (!has(OPS, op)) fail(`Rechengroesse '${key}': Rechenzeichen '${op}' unbekannt (+ - * /).`);
      dev[d].calc[key] = { key, a, b, op, unit: c.unit || "", label: c.label || key };
    }

    function ref(r) {
      const [d, k] = partition(r, ".");
      if (!has(dev, d)) fail(`Geraet '${d}' nicht eingebunden (-d). Vorhanden: ${aliases.join(", ")}`);
      const c = dev[d];
      if (has(c.ch, k)) return [d, k, c.ch[k].unit];
      if (has(c.calc, k)) return [d, k, c.calc[k].unit];
      fail(`Groesse '${k}' gibt es bei '${d}' nicht. Vorhanden: ${[...Object.keys(c.ch), ...Object.keys(c.calc)].join(", ")}`);
    }
    const lab = (text, al) => (multi ? `${text} (${al})` : text);
    function th(d, k) { // Handy-Zeit; Rechengroesse nimmt die ihres ersten Operanden, der eine Groesse ist
      const c = dev[d].calc[k];
      if (c) k = has(dev[d].ch, c.a) ? c.a : c.b;
      return `${d}_${k}_th`;
    }
    const qkeys = (c) => [...Object.keys(c.ch), ...Object.keys(c.calc)];

    const qcol = {}; // Standardfarbe je Groesse
    let nq = 0;
    for (const al of aliases) for (const k of qkeys(dev[al])) qcol[`${al}.${k}`] = COLORS[nq++ % COLORS.length];

    // Tabs: ohne eigene Tabs einer pro Groesse; Debug- und Kalibrieren-Tabs an der Stelle {"auto": ...}
    let tabs = (layout.tabs || []).slice();
    if (!tabs.some((t) => !has(t, "auto"))) {
      const def = [];
      for (const al of aliases)
        for (const k of qkeys(dev[al]))
          def.push({ label: `${al}.${k}`, items: [{ type: "value", y: `${al}.${k}` }, { type: "graph", y: `${al}.${k}`, x: "t" }] });
      tabs = def.concat(tabs);
    }
    const manual = [];
    for (const t of tabs) for (const it of t.items || []) if (it.type === "manual") manual.push(it);

    // manuelle Aufnahme: aktueller Wert in Container mit einem Platz, direkt vom Bluetooth-Eingang
    const curs = {}, ccur = {};
    function needCur(d, k) {
      const c = dev[d].calc[k];
      if (c) {
        for (const o of [c.a, c.b]) if (has(dev[d].ch, o)) needCur(d, o);
        (ccur[d] = ccur[d] || {})[k] = c;
      } else {
        (curs[d] = curs[d] || {})[`${d}_${k}__cur`] = dev[d].ch[k].uuid;
      }
    }
    for (const it of manual) {
      const y = it.y, x = it.x || "";
      for (const r of [y || "", x]) if (r.includes(".")) { const [d, k] = ref(r); needCur(d, k); }
      if (x === "t") { const d = ref(y)[0]; (curs[d] = curs[d] || {})[`${d}__tcur`] = dev[d].tx; }
    }

    function calcXml(al, c, suf) {
      const [tag, r1, r2, ro] = OPS[c.op];
      const operand = (o, role) => has(dev[al].ch, o)
        ? `<input as="${role}" keep="true">${al}_${o}${suf}</input>`
        : `<input as="${role}" type="value">${o}</input>`;
      return `<${tag}>${operand(c.a, r1)}${operand(c.b, r2)}<output as="${ro}">${al}_${c.key}${suf}</output></${tag}>`;
    }

    let cont = [], inp = [], out = [], ana = [];
    for (const al of aliases) {
      const c = dev[al];
      cont.push(`<container size="0">${al}__t</container>`, `<container size="0">${al}__tv</container>`,
        `<container>${al}__t0</container>`);
      let outs = `<output char="${c.tx}" conversion="string">${al}__t</output>`;
      for (const [k, q] of Object.entries(c.ch)) {
        cont.push(`<container size="0">${al}_${k}</container>`, `<container size="0">${al}_${k}_th</container>`);
        outs += `<output char="${q.uuid}" conversion="string">${al}_${k}</output>`
          + `<output char="${q.uuid}" extra="time">${al}_${k}_th</output>`;
      }
      for (const k of Object.keys(c.calc)) cont.push(`<container size="0">${al}_${k}</container>`);
      for (const [name, uuid] of Object.entries(curs[al] || {})) {
        cont.push(`<container size="1">${name}</container>`);
        outs += `<output char="${uuid}" conversion="string">${name}</output>`;
      }
      for (const k of Object.keys(ccur[al] || {})) cont.push(`<container size="1">${al}_${k}__cur</container>`);
      inp.push(`<bluetooth id="${al}" uuid="${c.service}" mode="notification">${outs}</bluetooth>`);
      ana.push(`<first><input as="value" keep="true">${al}__t</input><output as="first">${al}__t0</output></first>`
        + `<subtract><input keep="true">${al}__t</input><input keep="true">${al}__t0</input><output>${al}__tv</output></subtract>`);
      for (const cc of Object.values(c.calc)) ana.push(calcXml(al, cc, ""));
      for (const cc of Object.values(ccur[al] || {})) ana.push(calcXml(al, cc, "__cur"));
      // Befehle Smartphone -> Box (gleiche id = gleiche Verbindung)
      if (Object.keys(c.cmd).length) {
        let w = "";
        for (const [k, q] of Object.entries(c.cmd)) {
          const buf = `${al}_cmd_${k}`;
          if (q.type === "button") {
            cont.push(`<container size="1">${buf}</container>`);
            w += `<input char="${q.uuid}" conversion="float32LittleEndian" keep="false">${buf}</input>`;
          } else {
            cont.push(`<container size="1">${buf}</container>`, `<container size="1">${buf}_btn</container>`);
            w += `<input char="${q.uuid}" conversion="float32LittleEndian" triggerId="${buf}">${buf}</input>`;
          }
        }
        out.push(`<bluetooth id="${al}" uuid="${c.service}">${w}</bluetooth>`);
      }
    }

    function buttons(al) {
      let h = "";
      for (const [k, q] of Object.entries(dev[al].cmd))
        if (q.type === "button")
          h += `<button label=${quoteattr(lab(q.label, al))}><input type="value">1</input><output>${al}_cmd_${k}</output></button>`;
      return h;
    }

    const manCont = [], manAna = [], manExp = [];

    function valueXml(it, used) {
      const [yd, yk, yu] = ref(it.y);
      used.push(yd);
      const col = it.color || qcol[`${yd}.${yk}`];
      const prec = parseInt(it.precision == null ? 2 : it.precision, 10);
      return `<value label=${quoteattr(it.label || lab(yk, yd))} color="${col}" size="2" `
        + `precision="${prec}" unit=${quoteattr(yu)}><input>${yd}_${yk}</input></value>`;
    }

    function graphXml(it, used) {
      const y = it.y, x = it.x || "t";
      const [yd, yk, yu] = ref(y);
      const col = it.color || qcol[`${yd}.${yk}`];
      let xin, xl, xun, dots;
      if (x === "th") {
        [xin, xl, xun, dots] = [th(yd, yk), "t_Handy", "s", false];
        used.push(yd);
      } else if (x !== "t") {
        const [xd, xk, xu] = ref(x);
        if (xd !== yd && (dev[xd].event || dev[yd].event))
          warn.push(`Warnung: ${y}:${x} paart nach Index, passt bei Ereignis-Geraeten nicht. Handy-Zeit nutzen: -v ${y}:th,${x}:th`);
        [xin, xl, xun, dots] = [`${xd}_${xk}`, xk, xu, true];
        used.push(yd, xd);
      } else {
        [xin, xl, xun, dots] = [`${yd}__tv`, "t", "s", false];
        used.push(yd);
      }
      const st = it.style || "";
      if (st === "dots") dots = true; else if (st === "lines") dots = false;
      const style = dots ? ' style="dots"' : "";
      const logs = ["logX", "logY"].filter((a) => it[a]).map((a) => ` ${a}="true"`).join("");
      return `<graph label=${quoteattr(it.label || lab(`${yk}(${xl})`, yd))}${style} `
        + `labelX=${quoteattr(it.labelX || xl)} labelY=${quoteattr(it.labelY || yk)} `
        + `unitX=${quoteattr(xun)} unitY=${quoteattr(yu)} partialUpdate="true"${logs} color="${col}">`
        + `<input axis="x">${xin}</input><input axis="y">${yd}_${yk}</input></graph>`;
    }

    // Manuelle Aufnahme: Button kopiert die aktuellen Werte in Zwischen-Container (__ynew, __xnew),
    // die Analyse haengt sie an die Messreihe (__y, __x) an
    function manualXml(it, used) {
      const i = manExp.length + 1;
      const y = it.y, x = it.x || "";
      const [yd, yk, yu] = ref(y);
      used.push(yd);
      const yin = `${yd}_${yk}__cur`, p = `man${i}`;
      manCont.push(`<container size="0">${p}__y</container>`, `<container size="0">${p}__x</container>`,
        `<container size="1">${p}__ynew</container>`, `<container size="1">${p}__xnew</container>`,
        `<container size="1">${p}__n</container>`);
      for (const v of ["y", "x"])
        manAna.push(`<append><input as="in">${p}__${v}new</input><output as="out" append="true">${p}__${v}</output></append>`);
      manAna.push(`<count><input as="buffer" keep="true">${p}__y</input><output as="count">${p}__n</output></count>`);
      let xin, xl, xun;
      if (x === "t") {
        [xin, xl, xun] = [`${p}__xcur`, "t", "s"];
        manCont.push(`<container size="1">${xin}</container>`);
        manAna.push(`<subtract><input keep="true">${yd}__tcur</input><input keep="true">${yd}__t0</input><output>${xin}</output></subtract>`);
      } else if (x) {
        const [xd, xk, xu] = ref(x);
        used.push(xd);
        [xin, xl, xun] = [`${xd}_${xk}__cur`, xk, xu];
      } else {
        [xin, xl, xun] = [`${p}__next`, "Nr", ""];
        manCont.push(`<container size="1">${xin}</container>`);
        manAna.push(`<add><input type="value">1</input><input as="summand" keep="true">${p}__n</input><output as="sum">${xin}</output></add>`);
      }
      let h = '<info label="Messung muss laufen (Start). Aufnehmen speichert die aktuellen Werte."/>'
        + `<value label=${quoteattr(lab(yk, yd))} size="2" precision="2" unit=${quoteattr(yu)}><input>${yin}</input></value>`;
      if (x) h += `<value label=${quoteattr(xl)} size="2" precision="2" unit=${quoteattr(xun)}><input>${xin}</input></value>`;
      h += `<value label="Anzahl" precision="0"><input>${p}__n</input></value>`
        + `<button label="Aufnehmen"><input>${yin}</input><output>${p}__ynew</output>`
        + `<input>${xin}</input><output>${p}__xnew</output></button>`
        + `<button label="Alle löschen"><input type="empty"/><output>${p}__y</output>`
        + `<input type="empty"/><output>${p}__x</output></button>`
        + `<graph label=${quoteattr(`${yk}(${xl})`)} style="dots" labelX=${quoteattr(xl)} `
        + `labelY=${quoteattr(yk)} unitX=${quoteattr(xun)} unitY=${quoteattr(yu)} color="${COLORS[0]}">`
        + `<input axis="x">${p}__x</input><input axis="y">${p}__y</input></graph>`;
      const xcol = xun ? `${xl} (${xun})` : xl;
      manExp.push(`<set name="Manuell ${i}"><data name=${quoteattr(xcol)}>${p}__x</data>`
        + `<data name=${quoteattr(`${yk} (${yu})`)}>${p}__y</data></set>`);
      return h;
    }

    const render = { value: valueXml, graph: graphXml, manual: manualXml };

    function tabXml(t) {
      let h = "";
      const used = { value: [], graph: [], manual: [] };
      for (const it of t.items || []) {
        if (!has(render, it.type)) fail(`Unbekanntes Element '${it.type}' in Tab '${t.label}'.`);
        h += render[it.type](it, used[it.type]);
      }
      if (t.buttons === undefined || t.buttons) // Befehls-Buttons der genutzten Geraete
        h += uniq([...used.graph, ...used.value, ...used.manual]).map(buttons).join("");
      return `<view label=${quoteattr(t.label || "")}>${h}</view>`;
    }

    function autoViews() {
      const v = [];
      if (layout.debug)
        for (const al of aliases)
          for (const k of Object.keys(dev[al].ch))
            v.push(tabXml({ label: `${al}.${k}:th`, items: [{ type: "value", y: `${al}.${k}` }, { type: "graph", y: `${al}.${k}`, x: "th" }] }));
      // Tab fuer Eingabefelder (z. B. Kalibrieren)
      for (const al of aliases) {
        let edits = "";
        for (const [k, q] of Object.entries(dev[al].cmd)) {
          if (q.type === "edit") {
            const buf = `${al}_cmd_${k}`;
            edits += `<edit label=${quoteattr(q.label)} unit=${quoteattr(q.unit || "")} `
              + `signed="false" decimal="true"><output>${buf}</output></edit>`
              + `<button label=${quoteattr(q.button)}><input type="value">1</input>`
              + `<output>${buf}_btn</output><trigger>${buf}</trigger></button>`;
          }
        }
        if (edits) {
          const info = '<info label="Messung muss laufen (Start), damit die Eingabe zum Sensor gesendet wird."/>';
          v.push(`<view label=${quoteattr(lab("Kalibrieren", al))}>${info}${edits}</view>`);
        }
      }
      return v;
    }

    let views = [], placed = false;
    for (const t of tabs) {
      if (has(t, "auto")) {
        if (!placed) { views = views.concat(autoViews()); placed = true; }
      } else views.push(tabXml(t));
    }
    if (!placed) views = views.concat(autoViews());
    cont = cont.concat(manCont);
    ana = ana.concat(manAna);

    // Export: pro Geraet ein Satz mit Zeit und allen Groessen
    let exp = "";
    for (const al of aliases) {
      const c = dev[al];
      exp += `<set name=${quoteattr(al)}><data name="t (s)">${al}__tv</data>`;
      for (const [k, q] of Object.entries(c.ch))
        exp += `<data name=${quoteattr(`${k} (${q.unit})`)}>${al}_${k}</data>`
          + `<data name=${quoteattr(`t_Handy ${k} (s)`)}>${al}_${k}_th</data>`;
      for (const [k, q] of Object.entries(c.calc)) exp += `<data name=${quoteattr(`${k} (${q.unit})`)}>${al}_${k}</data>`;
      exp += "</set>";
    }
    exp += manExp.join("");

    const title = layout.title || aliases.map((al) => dev[al].name).join(" + ");
    const output = out.length ? `<output>${out.join("")}</output>` : "";
    const xml = '<?xml version="1.0" encoding="UTF-8"?>\n'
      + '<phyphox xmlns="https://phyphox.org/xml" version="1.20" locale="de">'
      + `<title>${escape(title)}</title><category>Sensor-Boxen</category><color>red</color>`
      + `<description>${escape("Erzeugt mit tools/gen.py: " + aliases.join(", "))}</description>`
      + `<data-containers>${cont.join("")}</data-containers>`
      + `<input>${inp.join("")}</input>${output}<analysis>${ana.join("")}</analysis>`
      + `<views>${views.join("")}</views><export>${exp}</export></phyphox>\n`;
    return { xml: xml + layoutComment(layout), dev, warn };
  }

  const GEN = { COLORS, OPS, KEY, NUM, GenError, load, build, layoutFromPhyphox, layoutComment };
  if (typeof module !== "undefined" && module.exports) {
    module.exports = GEN;
    if (require.main === module) { // node generator/gen.js layout.json [sensors.json]
      const fs = require("fs"), path = require("path");
      const args = process.argv.slice(2);
      if (!args.length) { console.error("Aufruf: node gen.js layout.json|datei.phyphox [sensors.json]"); process.exit(2); }
      const catPath = args[1] || path.join(__dirname, "..", "sensors.json");
      const text = fs.readFileSync(args[0], "utf8");
      try {
        const layout = args[0].endsWith(".phyphox") ? layoutFromPhyphox(text) : JSON.parse(text);
        const r = build(load(JSON.parse(fs.readFileSync(catPath, "utf8"))), layout);
        for (const w of r.warn) console.error(w);
        process.stdout.write(r.xml);
      } catch (e) {
        if (e instanceof GenError) { console.error(e.message); process.exit(1); }
        throw e;
      }
    }
  } else {
    root.GEN = GEN;
  }
})(this);
