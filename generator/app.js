// Weboberflaeche des phyphox-Generators. Zustand = Layout-JSON (gleiches Format wie tools/gen.py --layout).
"use strict";

const STORE = "phyphoxGenLayout";
const COLOR_NAMES = ["Orange", "Blau", "Grün", "Rot", "Lila", "Gelb", "Weiß"];
const OP_SIGNS = { "+": "+", "-": "−", "*": "·", "/": "÷" };
let cat = null;        // Katalog (GEN.load)
let L = null;          // Layout
let lastXml = null;    // letzte erfolgreiche Ausgabe
let drag = null;       // {kind, ti, ii}

const $ = (id) => document.getElementById(id);

// ---------- kleine DOM-Hilfe ----------
function el(tag, attrs, ...kids) {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs || {})) {
    if (v == null || v === false) continue;
    if (k.startsWith("on")) e.addEventListener(k.slice(2), v);
    else if (k === "class") e.className = v;
    else if (k === "value") e.value = v;
    else if (k === "checked") e.checked = !!v;
    else e.setAttribute(k, v === true ? "" : v);
  }
  for (const c of kids.flat()) if (c != null && c !== false) e.append(c.nodeType ? c : document.createTextNode(c));
  return e;
}
function select(options, value, onchange, attrs) {
  const s = el("select", Object.assign({ onchange: (ev) => onchange(ev.target.value) }, attrs || {}));
  for (const o of options) {
    if (o.group) {
      const g = el("optgroup", { label: o.group });
      for (const x of o.options) g.append(el("option", { value: x.value }, x.label));
      s.append(g);
    } else s.append(el("option", { value: o.value }, o.label));
  }
  s.value = value == null ? "" : value;
  return s;
}
const iconBtn = (text, title, fn) => el("button", { class: "icon", title, "aria-label": title, onclick: fn }, text);

// ---------- Zustand ----------
function newLayout() { return { title: "", debug: false, devices: [], calc: [], tabs: [{ auto: "calibrate" }] }; }
function normalize(l) {
  l = Object.assign(newLayout(), l || {});
  for (const k of ["devices", "calc", "tabs"]) if (!Array.isArray(l[k])) l[k] = [];
  for (const d of l.devices) if (!d.alias) d.alias = d.type;
  if (!l.tabs.some((t) => "auto" in t)) l.tabs.push({ auto: "calibrate" });
  for (const t of l.tabs) if (!("auto" in t) && !Array.isArray(t.items)) t.items = [];
  return l;
}
function save() { try { localStorage.setItem(STORE, JSON.stringify(L)); } catch (e) { /* privat-Modus */ } }
function changed(rerender) { save(); if (rerender) render(); else updateStatus(); }

function setOpt(obj, key, val) { // optionale Felder: leer = Standard (Feld entfernen)
  if (val === "" || val === false || val == null) delete obj[key]; else obj[key] = val;
}
function move(arr, from, to) { const [x] = arr.splice(from, 1); arr.splice(to, 0, x); }

// ---------- Groessen ----------
function quantities() { // [{dev, key, ref, unit, label, calc}]
  const out = [];
  for (const d of L.devices) {
    const c = cat[d.type];
    if (!c) continue;
    for (const [k, q] of Object.entries(c.ch)) out.push({ dev: d.alias, key: k, ref: `${d.alias}.${k}`, unit: q.unit, label: q.label });
    for (const cc of L.calc.filter((x) => x.dev === d.alias))
      out.push({ dev: d.alias, key: cc.key, ref: `${d.alias}.${cc.key}`, unit: cc.unit || "", label: cc.label || calcText(cc), calc: true });
  }
  return out;
}
function quantityOptions(extra) {
  const groups = [];
  for (const d of L.devices) {
    const qs = quantities().filter((q) => q.dev === d.alias);
    const name = cat[d.type] ? cat[d.type].name : d.type;
    groups.push({ group: `${d.alias} (${name})`, options: qs.map((q) => ({ value: q.ref, label: `${q.key} – ${q.label}${q.unit ? ` (${q.unit})` : ""}` })) });
  }
  return (extra || []).concat(groups);
}
function unitOf(ref) { const q = quantities().find((x) => x.ref === ref); return q ? q.unit : ""; }
function calcText(c) { return `${c.a} ${OP_SIGNS[c.op] || c.op} ${c.b}`; }
function defaultColor(ref) {
  const i = quantities().findIndex((q) => q.ref === ref);
  return GEN.COLORS[(i < 0 ? 0 : i) % GEN.COLORS.length];
}
const keyOf = (ref) => (ref || "").split(".").slice(1).join(".");
function refsDevice(it, alias) { return [it.y, it.x].some((r) => r && r.split(".")[0] === alias); }

// ---------- Drag and Drop (nur Umsortieren) ----------
function dragHandle(card, info) {
  const h = el("span", { class: "handle", draggable: "true", title: "Ziehen zum Verschieben" }, "⠿");
  h.addEventListener("dragstart", (ev) => {
    drag = info;
    ev.dataTransfer.effectAllowed = "move";
    ev.dataTransfer.setData("text/plain", "");
    ev.dataTransfer.setDragImage(card, 10, 10);
  });
  h.addEventListener("dragend", () => { drag = null; document.querySelectorAll(".drop-over").forEach((e) => e.classList.remove("drop-over")); });
  return h;
}
function dropTarget(node, accepts, onDrop) {
  node.addEventListener("dragover", (ev) => {
    if (!drag || !accepts(drag)) return;
    ev.preventDefault(); ev.stopPropagation();
    node.classList.add("drop-over");
  });
  node.addEventListener("dragleave", (ev) => { if (!node.contains(ev.relatedTarget)) node.classList.remove("drop-over"); });
  node.addEventListener("drop", (ev) => {
    if (!drag || !accepts(drag)) return;
    ev.preventDefault(); ev.stopPropagation();
    node.classList.remove("drop-over");
    const d = drag; drag = null;
    onDrop(d);
    changed(true);
  });
}

// ---------- Geraete ----------
function renderDevices() {
  const box = $("devices");
  box.replaceChildren();
  if (!L.devices.length) box.append(el("p", { class: "empty" }, "Noch kein Gerät. Unten Typ wählen und „+ Gerät“."));
  L.devices.forEach((d, i) => {
    const c = cat[d.type];
    const card = el("div", { class: "card" });
    const alias = el("input", { type: "text", value: d.alias, class: "grow", "aria-label": "Alias", title: "Alias (Name im Experiment)" });
    alias.addEventListener("change", () => renameDevice(i, alias.value.trim(), alias));
    card.append(el("div", { class: "head" },
      dragHandle(card, { kind: "dev", ti: i }), alias,
      el("span", { class: "type" }, c ? c.name : `? ${d.type}`),
      iconBtn("↑", "nach oben", () => { if (i > 0) { move(L.devices, i, i - 1); changed(true); } }),
      iconBtn("↓", "nach unten", () => { if (i < L.devices.length - 1) { move(L.devices, i, i + 1); changed(true); } }),
      iconBtn("✕", "Gerät entfernen", () => removeDevice(i))));
    dropTarget(card, (g) => g.kind === "dev", (g) => move(L.devices, g.ti, i));

    const sub = el("div", { class: "sub" });
    if (c) {
      const cmds = Object.values(c.cmd).map((q) => q.type === "edit" ? `${q.button} (eigener Tab)` : q.label);
      sub.append(el("div", { class: "row" }, `Größen: ${Object.keys(c.ch).join(", ")}`));
      if (cmds.length) sub.append(el("div", { class: "row" }, `Befehle: ${cmds.join(", ")}`));
      if (c.event) sub.append(el("div", { class: "row" }, "Ereignis-Gerät: mit anderen Boxen nur über Handy-Zeit kombinieren."));
    }
    L.calc.forEach((cc, ci) => {
      if (cc.dev !== d.alias) return;
      sub.append(el("div", { class: "row" },
        el("b", {}, `${cc.key} = ${calcText(cc)}`), cc.unit ? ` [${cc.unit}]` : "", cc.label ? ` ${cc.label}` : "",
        iconBtn("✕", "Rechengröße entfernen", () => removeCalc(ci))));
    });
    if (c) sub.append(calcForm(d, c));
    card.append(sub);
    box.append(card);
  });
}

function calcForm(d, c) {
  const wrap = el("div");
  const toggle = el("button", { class: "icon" }, "+ Rechengröße");
  const qs = Object.keys(c.ch).map((k) => ({ value: k, label: k }));
  const ops = Object.entries(OP_SIGNS).map(([v, l]) => ({ value: v, label: l }));
  const st = { a: qs[0].value, op: "*", b: qs.length > 1 ? qs[1].value : "#", an: "", bn: "" };
  const form = el("div", { class: "calcform", hidden: true });
  const key = el("input", { type: "text", placeholder: "Name, z. B. P", "aria-label": "Name" });
  const unit = el("input", { type: "text", placeholder: "Einheit", "aria-label": "Einheit" });
  const label = el("input", { type: "text", placeholder: "Bezeichnung", "aria-label": "Bezeichnung", style: "width:110px" });
  function operand(side) {
    const num = el("input", { type: "text", placeholder: "Zahl", "aria-label": "Zahl", style: "width:60px", hidden: st[side] !== "#" });
    num.addEventListener("input", () => { st[side + "n"] = num.value.replace(",", "."); });
    const s = select(qs.concat([{ value: "#", label: "Zahl …" }]), st[side], (v) => { st[side] = v; num.hidden = v !== "#"; });
    return [s, num];
  }
  form.append(key, " = ", ...operand("a"), select(ops, st.op, (v) => { st.op = v; }), ...operand("b"), unit, label,
    el("button", { onclick: () => {
      const cc = { dev: d.alias, key: key.value.trim(), a: st.a === "#" ? st.an.trim() : st.a, op: st.op,
        b: st.b === "#" ? st.bn.trim() : st.b, unit: unit.value.trim(), label: label.value.trim() };
      const err = checkCalc(cc);
      if (err) { alert(err); return; }
      if (!cc.label) delete cc.label;
      L.calc.push(cc);
      changed(true);
    } }, "Hinzufügen"));
  toggle.addEventListener("click", () => { form.hidden = !form.hidden; });
  wrap.append(toggle, form);
  return wrap;
}
function checkCalc(cc) { // gleiche Pruefung wie im Generator, vorab mit Testlauf
  try { GEN.build(cat, Object.assign({}, L, { calc: L.calc.concat([cc]), tabs: [] })); return null; }
  catch (e) { return e.message; }
}

function renameDevice(i, nu, input) {
  const old = L.devices[i].alias;
  if (nu === old) return;
  if (!GEN.KEY.test(nu)) { alert("Alias: nur Buchstaben und Ziffern, vorne ein Buchstabe."); input.value = old; return; }
  if (L.devices.some((d) => d.alias === nu)) { alert(`Alias '${nu}' gibt es schon.`); input.value = old; return; }
  L.devices[i].alias = nu;
  const fix = (r) => (r && r.split(".")[0] === old ? nu + r.slice(old.length) : r);
  for (const c of L.calc) if (c.dev === old) c.dev = nu;
  for (const t of L.tabs) for (const it of t.items || []) { it.y = fix(it.y); if (it.x) it.x = fix(it.x); }
  changed(true);
}
function removeDevice(i) {
  const al = L.devices[i].alias;
  const n = L.tabs.reduce((s, t) => s + (t.items || []).filter((it) => refsDevice(it, al)).length, 0);
  if (n && !confirm(`${n} Element(e) nutzen '${al}' und werden mit entfernt. Fortfahren?`)) return;
  L.devices.splice(i, 1);
  L.calc = L.calc.filter((c) => c.dev !== al);
  for (const t of L.tabs) if (t.items) t.items = t.items.filter((it) => !refsDevice(it, al));
  changed(true);
}
function removeCalc(ci) {
  const r = `${L.calc[ci].dev}.${L.calc[ci].key}`;
  const uses = (it) => it.y === r || it.x === r;
  const n = L.tabs.reduce((s, t) => s + (t.items || []).filter(uses).length, 0);
  if (n && !confirm(`${n} Element(e) nutzen '${r}' und werden mit entfernt. Fortfahren?`)) return;
  L.calc.splice(ci, 1);
  for (const t of L.tabs) if (t.items) t.items = t.items.filter((it) => !uses(it));
  changed(true);
}
function addDevice(typ) {
  let alias = typ, i = 2;
  while (L.devices.some((d) => d.alias === alias)) alias = `${typ}${i++}`;
  L.devices.push({ alias, type: typ });
  changed(true);
}

// ---------- Tabs und Elemente ----------
function renderTabs() {
  const box = $("tabs");
  box.replaceChildren();
  if (!L.tabs.some((t) => !("auto" in t)))
    box.append(el("p", { class: "empty" }, "Noch keine eigenen Tabs: phyphox bekommt automatisch einen Tab pro Größe (Wert + Verlauf)."));
  L.tabs.forEach((t, ti) => {
    const up = iconBtn("↑", "nach oben", () => { if (ti > 0) { move(L.tabs, ti, ti - 1); changed(true); } });
    const down = iconBtn("↓", "nach unten", () => { if (ti < L.tabs.length - 1) { move(L.tabs, ti, ti + 1); changed(true); } });
    if ("auto" in t) {
      const card = el("div", { class: "card auto" });
      card.append(el("div", { class: "head" }, dragHandle(card, { kind: "tab", ti }),
        el("span", { class: "grow" }, "Automatische Tabs: Kalibrieren (falls nötig), Debug (falls eingeschaltet)"), up, down));
      dropTarget(card, (g) => g.kind === "tab", (g) => move(L.tabs, g.ti, ti));
      box.append(card);
      return;
    }
    const card = el("div", { class: "card" });
    const label = el("input", { type: "text", value: t.label || "", class: "grow", placeholder: "Name des Tabs", "aria-label": "Name des Tabs" });
    label.addEventListener("input", () => { t.label = label.value; changed(false); });
    const btns = el("label", { class: "type", title: "Tarieren/Nullen der genutzten Geräte in diesem Tab anzeigen" },
      el("input", { type: "checkbox", checked: t.buttons !== false, onchange: (ev) => { setOpt(t, "buttons", ev.target.checked ? null : false); changed(false); } }),
      " Befehls-Buttons");
    card.append(el("div", { class: "head" }, dragHandle(card, { kind: "tab", ti }), label, btns, up, down,
      iconBtn("✕", "Tab löschen", () => { if (!t.items.length || confirm(`Tab „${t.label}“ löschen?`)) { L.tabs.splice(ti, 1); changed(true); } })));
    dropTarget(card, (g) => g.kind === "tab" || g.kind === "item", (g) => {
      if (g.kind === "tab") move(L.tabs, g.ti, ti);
      else { const [it] = L.tabs[g.ti].items.splice(g.ii, 1); t.items.push(it); }
    });

    const items = el("div", { class: "items" });
    t.items.forEach((it, ii) => items.append(renderItem(t, ti, it, ii)));
    if (!t.items.length) items.append(el("p", { class: "empty" }, "Leer – Element hinzufügen oder hierher ziehen."));
    card.append(items);

    const first = quantities()[0];
    const add = (o) => () => { if (!first) { alert("Zuerst ein Gerät hinzufügen."); return; } t.items.push(o()); changed(true); };
    card.append(el("div", { class: "tabadd" },
      el("button", { onclick: add(() => ({ type: "value", y: first.ref })) }, "+ Wert"),
      el("button", { onclick: add(() => ({ type: "graph", y: first.ref, x: "t" })) }, "+ Diagramm"),
      el("button", { onclick: add(() => ({ type: "manual", y: first.ref, x: "" })) }, "+ Manuelle Aufnahme")));
    box.append(card);
  });
}

function colorField(it) {
  const sw = el("span", { class: "swatch" });
  const paint = () => { sw.style.background = "#" + (it.color || defaultColor(it.y)); };
  paint();
  const opts = [{ value: "", label: "Automatisch" }].concat(GEN.COLORS.map((c, i) => ({ value: c, label: COLOR_NAMES[i] })));
  return el("span", { class: "inline" }, select(opts, it.color || "", (v) => { setOpt(it, "color", v); paint(); changed(false); }), sw);
}
function textField(it, key, placeholder) {
  const i = el("input", { type: "text", value: it[key] || "", placeholder });
  i.addEventListener("input", () => { setOpt(it, key, i.value); changed(false); });
  return i;
}

function renderItem(t, ti, it, ii) {
  const names = { value: "Wert", graph: "Diagramm", manual: "Manuelle Aufnahme" };
  const card = el("div", { class: `card item ${it.type}` });
  card.append(el("div", { class: "head" }, dragHandle(card, { kind: "item", ti, ii }),
    el("b", { class: "grow" }, names[it.type] || it.type),
    iconBtn("↑", "nach oben", () => { if (ii > 0) { move(t.items, ii, ii - 1); changed(true); } }),
    iconBtn("↓", "nach unten", () => { if (ii < t.items.length - 1) { move(t.items, ii, ii + 1); changed(true); } }),
    iconBtn("✕", "Element entfernen", () => { t.items.splice(ii, 1); changed(true); })));
  dropTarget(card, (g) => g.kind === "item", (g) => {
    // an die Stelle des Ziels (von oben gezogen: dahinter, von unten oder anderem Tab: davor)
    const [x] = L.tabs[g.ti].items.splice(g.ii, 1);
    t.items.splice(Math.min(ii, t.items.length), 0, x);
  });

  const f = el("div", { class: "fields" });
  const row = (label, node) => f.append(el("label", {}, label), node);
  const ySel = (onchange) => select(quantityOptions(), it.y, (v) => { it.y = v; changed(true); if (onchange) onchange(); });
  const yk = keyOf(it.y);

  if (it.type === "value") {
    row("Größe", ySel());
    const p = el("input", { type: "number", min: 0, max: 6, value: it.precision == null ? 2 : it.precision, style: "width:70px" });
    p.addEventListener("input", () => { const v = parseInt(p.value, 10); setOpt(it, "precision", isNaN(v) || v === 2 ? null : v); changed(false); });
    row("Nachkommastellen", p);
    row("Beschriftung", textField(it, "label", yk));
    row("Farbe", colorField(it));
  } else if (it.type === "graph") {
    row("y-Achse", ySel());
    const x = it.x || "t";
    row("x-Achse", select(quantityOptions([{ value: "t", label: "Zeit der Box (t)" }, { value: "th", label: "Handy-Zeit (t_Handy)" }]),
      x, (v) => { it.x = v; changed(true); }));
    const xl = x === "t" ? "t" : x === "th" ? "t_Handy" : keyOf(x);
    const isQ = x !== "t" && x !== "th";
    row("Darstellung", select([{ value: "", label: `Automatisch (${isQ ? "Punkte" : "Linie"})` }, { value: "lines", label: "Linie" }, { value: "dots", label: "Punkte" }],
      it.style || "", (v) => { setOpt(it, "style", v); changed(false); }));
    row("Titel", textField(it, "label", `${yk}(${xl})${L.devices.length > 1 ? ` (${(it.y || "").split(".")[0]})` : ""}`));
    row("Beschriftung x", textField(it, "labelX", xl));
    row("Beschriftung y", textField(it, "labelY", yk));
    const log = (k, text) => el("label", {}, el("input", { type: "checkbox", checked: !!it[k], onchange: (ev) => { setOpt(it, k, ev.target.checked); changed(false); } }), " ", text);
    row("Achsen", el("span", { class: "inline" }, log("logX", "x logarithmisch"), log("logY", "y logarithmisch")));
    row("Farbe", colorField(it));
    if (isQ && x.split(".")[0] !== (it.y || "").split(".")[0])
      f.append(el("span"), el("span", { class: "hint" }, "Zwei Boxen: phyphox paart die Werte nach Reihenfolge, nicht nach Zeit. Passt nur für langsame Größen."));
  } else if (it.type === "manual") {
    row("Größe (y)", ySel());
    row("gegen (x)", select(quantityOptions([{ value: "", label: "Nummer 1, 2, 3 …" }, { value: "t", label: "Zeit der Box (t)" }]),
      it.x || "", (v) => { it.x = v; changed(true); }));
    f.append(el("span"), el("span", { class: "hint" }, "Button „Aufnehmen“ speichert die aktuellen Werte als Punkt."));
  }
  card.append(f);
  return card;
}

function defaultTabs() {
  if (L.tabs.some((t) => !("auto" in t)) && !confirm("Alle eigenen Tabs ersetzen durch einen Tab pro Größe?")) return;
  const auto = L.tabs.filter((t) => "auto" in t);
  L.tabs = quantities().map((q) => ({ label: q.label, items: [{ type: "value", y: q.ref }, { type: "graph", y: q.ref, x: "t" }] })).concat(auto);
  changed(true);
}

// ---------- Ergebnis ----------
function fileBase() {
  const t = (L.title || "").trim();
  if (!t) return L.devices.map((d) => d.alias).join("_") || "experiment";
  return t.toLowerCase().replace(/ä/g, "ae").replace(/ö/g, "oe").replace(/ü/g, "ue").replace(/ß/g, "ss")
    .replace(/[^a-z0-9]+/g, "_").replace(/^_+|_+$/g, "") || "experiment";
}
function updateStatus() {
  const st = $("status"), pv = $("preview");
  st.replaceChildren(); pv.replaceChildren();
  lastXml = null;
  try {
    const r = GEN.build(cat, L);
    lastXml = r.xml;
    for (const w of r.warn) st.append(el("div", { class: "msg warn" }, w));
    const doc = new DOMParser().parseFromString(r.xml, "application/xml");
    const views = [...doc.getElementsByTagName("view")];
    for (const v of views) pv.append(el("span", { title: `${v.children.length} Element(e)` }, v.getAttribute("label") || "(ohne Name)"));
    st.append(el("div", { class: "msg ok" }, `Bereit: ${views.length} Tab(s), ${(r.xml.length / 1024).toFixed(1)} kB.`));
  } catch (e) {
    st.append(el("div", { class: "msg err" }, e instanceof GEN.GenError ? e.message : `Interner Fehler: ${e.message}`));
  }
  $("btn-download").disabled = !lastXml;
  const b = fileBase();
  $("cmd").textContent = `python3 tools/gen.py --layout ${b}.json -o ${b}.phyphox`;
}
function render() {
  $("title").value = L.title || "";
  $("debug").checked = !!L.debug;
  renderDevices();
  renderTabs();
  updateStatus();
}

function download(name, text, type) {
  const a = el("a", { href: URL.createObjectURL(new Blob([text], { type })), download: name });
  document.body.append(a); a.click(); a.remove();
  setTimeout(() => URL.revokeObjectURL(a.href), 1000);
}

// ---------- Start ----------
async function init() {
  try {
    const res = await fetch("../sensors.json", { cache: "no-cache" });
    if (!res.ok) throw new Error(res.status);
    cat = GEN.load(await res.json());
  } catch (e) {
    document.querySelector("main").replaceChildren(el("div", { class: "card" },
      el("b", {}, "sensors.json konnte nicht geladen werden. "),
      "Die Seite muss über einen Webserver laufen, z. B. im Repo-Root ", el("code", {}, "python3 -m http.server"),
      " und dann ", el("code", {}, "http://localhost:8000/generator/"), " öffnen."));
    return;
  }
  try { L = normalize(JSON.parse(localStorage.getItem(STORE))); } catch (e) { L = normalize(null); }

  $("dev-type").replaceChildren(...Object.entries(cat).map(([k, c]) => el("option", { value: k }, `${c.name} (${k})`)));
  $("btn-add-dev").onclick = () => addDevice($("dev-type").value);
  $("btn-add-tab").onclick = () => { L.tabs.splice(L.tabs.findIndex((t) => "auto" in t), 0, { label: `Tab ${L.tabs.length}`, items: [] }); changed(true); };
  $("btn-default-tabs").onclick = defaultTabs;
  $("title").addEventListener("input", (ev) => { L.title = ev.target.value; changed(false); });
  $("debug").onchange = (ev) => { L.debug = ev.target.checked; changed(false); };
  $("btn-download").onclick = () => { if (lastXml) download(fileBase() + ".phyphox", lastXml, "application/octet-stream"); };
  $("btn-save").onclick = () => download(fileBase() + ".json", JSON.stringify(L, null, 2) + "\n", "application/json");
  $("btn-new").onclick = () => { if (confirm("Alles verwerfen und neu beginnen?")) { L = normalize(null); changed(true); } };
  $("file-open").onchange = async (ev) => {
    const f = ev.target.files[0];
    ev.target.value = "";
    if (!f) return;
    try {
      const text = await f.text();
      L = normalize(text.includes("<phyphox") ? GEN.layoutFromPhyphox(text) : JSON.parse(text));
      changed(true);
    } catch (e) { alert(`Konnte „${f.name}“ nicht öffnen: ${e.message}`); }
  };
  render();
}
init();
