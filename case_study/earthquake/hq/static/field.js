// The missions on the data of 2017: runs field2017 or rumour2017 (GET /api/field) and shows
// its missions, by a clock.
"use strict";
const $ = (id) => document.getElementById(id);
const SVG = "http://www.w3.org/2000/svg";
const S = { map: null, run: null, mi: 0, t: 0, timer: null, asked: 0 };
const TEAM = { "team 1": "#38bdf8", "team 2": "#f472b6" };
const KINDS = [["assess", "#64748b"], ["rescue", "#f59e0b"], ["transfer", "#34d399"], ["drive", "#818cf8"]];
const VAIN = "#f43f5e";
const mission = () => S.run.missions[S.mi];
const clock = (m) => `${Math.floor(m / 60)}:${String(Math.floor(m % 60)).padStart(2, "0")}`;
const minutes = (s) => { const [h, m] = s.split(":").map(Number); return h * 60 + m; };
const cap = (s) => s[0].toUpperCase() + s.slice(1);
const colour = (a) => (KINDS.find(([k]) => a.startsWith(k)) || KINDS[0])[1];

function el(name, attrs, parent, text) {
  const e = document.createElementNS(SVG, name);
  for (const [k, v] of Object.entries(attrs)) e.setAttribute(k, v);
  if (text !== undefined) e.textContent = text;
  if (parent) parent.appendChild(e);
  return e;
}
function tag(name, cls, parent, text) {
  const e = document.createElement(name);
  if (cls) e.className = cls;
  if (text !== undefined) e.textContent = text;
  if (parent) parent.appendChild(e);
  return e;
}

// ---------------------------------------------------------------- places
const town = (id) => S.map.towns.find((p) => p.id === id);
const hospital = (name) => S.map.hospitals.find((p) => p.name === name);
let project = null;
function setProjection() {
  const ps = [...S.map.towns, ...S.map.quake, ...S.run.places.hospitals.map(hospital).filter(Boolean)];
  const k = Math.cos((18.8 * Math.PI) / 180);
  const xs = ps.map((p) => p.lon * k), ys = ps.map((p) => p.lat);
  const x0 = Math.min(...xs), x1 = Math.max(...xs), y0 = Math.min(...ys), y1 = Math.max(...ys);
  const z = Math.min(640 / (x1 - x0), 360 / (y1 - y0));
  const dx = (800 - z * (x1 - x0)) / 2, dy = (460 - z * (y1 - y0)) / 2;
  project = (p) => [dx + (p.lon * k - x0) * z, 460 - dy - (p.lat - y0) * z];
}

// parse(action): what it is, and between which places
function parse(a) {
  let m;
  if ((m = a.match(/^drive to (\S+) from (\S+)$/))) return { from: town(m[2]), to: town(m[1]), back: false };
  if ((m = a.match(/^transfer (\S+) to (.+)$/))) return { from: town(m[1]), to: hospital(m[2]), back: true };
  if ((m = a.match(/^\S+ (\S+)$/))) return { at: town(m[1]) };
  return {};
}
// where a team is at the time t; a trip in vain goes as far as it got, and back
function whereIs(team, t) {
  let at = town("jojutla");
  for (const j of mission().jobs.filter((x) => x.team === team).sort((a, b) => a.from - b.from)) {
    if (j.from > t) break;
    const p = parse(j.action);
    if (p.at) { at = p.at; continue; }
    if (!p.to) continue;
    if (t >= j.to) { at = p.back || j.vain ? p.from : p.to; continue; }
    const road = S.map.roads.find((r) => r.from === p.from.id && r.to === p.to.id);
    const whole = road ? road.seconds / 60 : j.to - j.from, gone = t - j.from;
    const f = Math.min(1, (p.back || j.vain ? Math.min(gone, j.to - t) : gone) / whole);
    return { lon: p.from.lon + f * (p.to.lon - p.from.lon), lat: p.from.lat + f * (p.to.lat - p.from.lat), job: j };
  }
  return at;
}

function drawMap() {
  const svg = $("map"), m = mission();
  svg.innerHTML = "";
  const closed = m.truth.filter((x) => x.t <= S.t).map((x) => x.what);
  const shut = (a, b) => closed.includes(`the road from ${a} to ${b} is closed`);
  for (const [a, b] of S.run.places.roads.filter(([a, b]) => a < b)) {
    const [x1, y1] = project(town(a)), [x2, y2] = project(town(b)), no = shut(a, b);
    el("line", { x1, y1, x2, y2, stroke: no ? VAIN : "#475569", "stroke-width": 2, "stroke-dasharray": no ? "4 6" : "none" }, svg);
    if (no) el("text", { x: (x1 + x2) / 2, y: (y1 + y2) / 2 - 6, fill: VAIN, "font-size": 12, "text-anchor": "middle" }, svg, "closed");
  }
  for (const q of S.map.quake) {
    const [x, y] = project(q);
    el("circle", { cx: x, cy: y, r: 9, fill: "none", stroke: "#fbbf24" }, svg);
    el("circle", { cx: x, cy: y, r: 3, fill: "#fbbf24" }, svg);
    el("text", { x, y: y + 24, fill: "#fbbf24", "font-size": 11, "text-anchor": "middle" }, svg, `M${q.name}`);
  }
  for (const n of S.run.places.hospitals) {
    const h = hospital(n);
    if (!h) continue;
    const [x, y] = project(h), no = closed.includes(`the hospital is evacuated: ${n}`);
    el("path", { d: `M${x - 6} ${y}h12M${x} ${y - 6}v12`, stroke: no ? VAIN : "#34d399", "stroke-width": 4 }, svg);
    el("title", {}, svg.lastChild, n + (no ? " (evacuated)" : ""));
  }
  for (const p of S.map.towns) {
    const [x, y] = project(p);
    const done = (k) => m.jobs.some((j) => !j.vain && j.to <= S.t && j.action.startsWith(`${k} ${p.id}`));
    const state = done("transfer") ? "in hospital" : done("rescue") ? "rescued" : done("assess") ? "assessed" : "waiting";
    const fill = { "in hospital": "#34d399", rescued: "#f59e0b", assessed: "#94a3b8", waiting: "#0f172a" }[state];
    el("circle", { cx: x, cy: y, r: 9, fill, stroke: "#e2e8f0", "stroke-width": 2 }, svg);
    el("text", { x, y: y - 30, fill: "#e2e8f0", "font-size": 14, "font-weight": 600, "text-anchor": "middle", stroke: "#0b1120", "stroke-width": 4, "paint-order": "stroke" }, svg, p.name);
    el("text", { x, y: y - 16, fill: "#94a3b8", "font-size": 11, "text-anchor": "middle", stroke: "#0b1120", "stroke-width": 4, "paint-order": "stroke" }, svg, state);
  }
  Object.keys(TEAM).forEach((team, i) => {
    const [x, y] = project(whereIs(team, S.t)), dx = i ? 16 : -16;
    el("circle", { cx: x + dx, cy: y + 12, r: 10, fill: TEAM[team], stroke: "#020617", "stroke-width": 2 }, svg);
    el("text", { x: x + dx, y: y + 16, fill: "#020617", "font-size": 12, "font-weight": 700, "text-anchor": "middle" }, svg, team.slice(5));
  });
}

// ---------------------------------------------------------------- the jobs over time
const span = () => Math.ceil(Math.max(60, ...S.run.missions.map((m) => m.ends)) / 60) * 60;
function drawGantt() {
  const svg = $("gantt"), m = mission(), W = Math.max(320, svg.clientWidth || 1200), L = 56, R = 24, end = span();
  const x = (t) => L + (t / end) * (W - L - R);
  svg.setAttribute("viewBox", `0 0 ${W} 150`);
  svg.innerHTML = "";
  const every = (W - L - R) / (end / 60) < 34 ? 3 : 1;
  for (let h = 0; h * 60 <= end; h++) {
    el("line", { x1: x(h * 60), x2: x(h * 60), y1: 14, y2: 122, stroke: "#1e293b" }, svg);
    if (h % every === 0) el("text", { x: x(h * 60), y: 138, fill: "#64748b", "font-size": 11, "text-anchor": "middle" }, svg, clock(h * 60));
  }
  Object.keys(TEAM).forEach((team, i) => {
    const y = 26 + i * 48;
    el("text", { x: 4, y: y + 21, fill: TEAM[team], "font-size": 12, "font-weight": 600 }, svg, team);
    for (const j of m.jobs.filter((q) => q.team === team)) {
      const w = Math.max(3, x(j.to) - x(j.from) - 1.5);
      const g = el("g", {}, svg);
      el("title", {}, g, `${clock(j.from)}–${clock(j.to)} ${j.action}${j.vain ? " (in vain)" : ""}`);
      el("rect", { x: x(j.from), y, width: w, height: 34, rx: 4, fill: j.vain ? VAIN : colour(j.action) }, g);
      const words = j.vain ? "in vain" : j.action.replace(/^drive to (\S+).*/, "→ $1").replace(/^transfer (\S+).*/, "hospital");
      if (w > words.length * 6.5 + 8) el("text", { x: x(j.from) + 6, y: y + 21, fill: "#020617", "font-size": 11, "font-weight": 600 }, g, words);
    }
  });
  const seen = new Set();
  for (const e of m.truth) if (!seen.has(e.t)) {
    seen.add(e.t);
    el("line", { x1: x(e.t), x2: x(e.t), y1: 12, y2: 122, stroke: "#fbbf24", "stroke-width": 2, "stroke-dasharray": "3 3" }, svg);
    el("text", { x: x(e.t), y: 10, fill: "#fbbf24", "font-size": 10, "text-anchor": "middle" }, svg, "closes");
  }
  el("line", { id: "now", y1: 14, y2: 122, stroke: "#f8fafc", "stroke-width": 1.5 }, svg);
  S.x = x;
}

function drawLog() {
  const ol = $("log"), m = mission();
  ol.innerHTML = "";
  const lines = [...m.truth.map((x) => ({ ...x, who: "", world: true })), ...m.notes].map((n, i) => ({ ...n, i }));
  lines.sort((a, b) => a.t - b.t || a.i - b.i);
  S.lines = lines.map((n) => {
    const li = tag("li", "grid grid-cols-[3rem_3.5rem_1fr] gap-2 rounded px-2 py-1", ol);
    tag("span", "font-mono text-slate-500", li, clock(n.t));
    const who = tag("span", "font-semibold", li, n.world ? "" : n.who);
    who.style.color = TEAM[n.who] || "#cbd5e1";
    const what = tag("span", "", li, (n.world ? "⚠ " : "") + n.what);
    if (n.world) what.style.color = "#fbbf24";
    if (/^(breaks off|finds out)/.test(n.what)) what.style.color = VAIN;
    return { t: n.t, li };
  });
}

function drawRuns() {
  const box = $("runs");
  box.innerHTML = "";
  const table = tag("table", "w-full text-left text-xs", box), head = tag("tr", "text-slate-500", tag("thead", "", table)), body = tag("tbody", "", table);
  for (const h of ["Run", "Worth", "Ends", "Trips in vain", "Towns helped", "Norms broken"]) tag("th", "px-3 py-1.5 font-medium", head, h);
  S.run.missions.forEach((m, i) => {
    const tr = tag("tr", i === S.mi ? "bg-slate-800 text-slate-100" : "text-slate-300", body);
    const b = tag("button", "text-left font-medium text-sky-300", tag("td", "px-3 py-1.5", tr), m.title.replace(/^\d+\. /, ""));
    b.setAttribute("aria-pressed", i === S.mi);
    b.onclick = () => { S.mi = i; show(); };
    for (const v of [(m.worth / 100).toFixed(2), clock(m.ends), m.jobs.filter((j) => j.vain).length, m.completes.map(cap).join(", ") || "none", m.breaks.join(", ") || "none"])
      tag("td", "px-3 py-1.5 font-mono", tr, v);
  });
}

// ---------------------------------------------------------------- the clock
function at(t) {
  S.t = Math.max(0, Math.min(t, span()));
  $("scrub").value = S.t;
  $("clock").textContent = clock(S.t);
  const now = document.getElementById("now");
  now.setAttribute("x1", S.x(S.t)); now.setAttribute("x2", S.x(S.t));
  let last = null;
  for (const l of S.lines) {
    l.li.style.opacity = l.t <= S.t ? 1 : 0.5;
    if (l.t <= S.t) last = l.li;
  }
  if (last) $("log").scrollTop = last.offsetTop - $("log").offsetTop - $("log").clientHeight + 48;
  drawMap();
}
function pause() { clearInterval(S.timer); S.timer = null; $("play").textContent = "▶ play"; }
$("play").onclick = () => {
  if (!S.run) return;
  if (S.timer) return pause();
  if (S.t >= span()) at(0);
  $("play").textContent = "❚❚ pause";
  S.timer = setInterval(() => { at(S.t + 5); if (S.t >= span()) pause(); }, 90);
};
$("scrub").oninput = (e) => { pause(); if (S.run) at(+e.target.value); };
addEventListener("resize", () => { if (S.run) { drawGantt(); at(S.t); } });

function show() {
  $("scrub").max = span();
  drawRuns(); drawGantt(); drawLog(); at(S.t);
}

// ---------------------------------------------------------------- to ask for a run
const form = $("ask");
function fitForm() {
  const p = form.program.value;
  for (const l of form.querySelectorAll("[data-for]")) {
    const on = l.dataset.for === p;
    l.classList.toggle("hidden", !on); l.classList.toggle("flex", on);
    l.querySelector("input").disabled = !on;
  }
  const both = form.what.querySelector("[data-many]");
  if (both) { both.hidden = both.disabled = p === "rumour"; if (p === "rumour" && both.selected) form.what.selectedIndex = 0; }
}
form.program.onchange = fitForm;
function fillWhat() {
  if (form.what.options.length) return;
  const add = (value, text) => { const o = tag("option", "", form.what, text); o.value = value; return o; };
  for (const [a, b] of S.run.places.roads.filter(([a, b]) => a < b)) add(`${a}-${b}`, `road ${cap(a)} – ${cap(b)}`);
  add("jojutla-atzala,jojutla-cholula", "both roads out of Jojutla").dataset.many = "";
  for (const h of S.run.places.hospitals) add(h, h);
  form.what.value = "cholula-jojutla";
  fitForm();
}
async function getJSON(url) {
  const r = await fetch(url), v = await r.json();
  if (!r.ok) throw new Error(v.error || r.statusText);
  return v;
}
async function ask() {
  const q = new URLSearchParams({ program: form.program.value, what: form.what.value || "", minute: minutes(form.minute.value) });
  if (form.program.value === "field") { q.set("late", form.late.value); q.set("back", minutes(form.back.value)); }
  else q.set("percent", form.percent.value);
  const me = ++S.asked;
  pause(); $("go").disabled = true; $("error").classList.add("hidden");
  $("runinfo").textContent = form.program.value === "field" ? "running… about 10 seconds" : "running… about 25 seconds";
  try {
    const run = await getJSON(`/api/field?${q}`);
    if (me !== S.asked) return;
    S.map ||= await getJSON("/api/places");
    S.run = run; S.mi = Math.min(1, run.missions.length - 1); S.t = 0;
    if (run.program === "rumour2017") S.mi = 0;
    $("program").textContent = `${run.program}.edoxa`;
    $("report").textContent = run.report;
    $("runinfo").textContent = `computed in ${(run.millis / 1000).toFixed(1)} s`;
    setProjection(); fillWhat(); show();
  } catch (e) {
    $("error").textContent = e.message; $("error").classList.remove("hidden"); $("runinfo").textContent = "";
  } finally { $("go").disabled = false; }
}
form.onsubmit = (e) => { e.preventDefault(); ask(); };

for (const [name, c] of [...KINDS, ["in vain", VAIN]]) {
  const s = tag("span", "flex items-center gap-1", $("legend"));
  tag("span", "inline-block h-2.5 w-2.5 rounded-sm", s).style.background = c;
  s.append(name);
}
fitForm(); ask();
