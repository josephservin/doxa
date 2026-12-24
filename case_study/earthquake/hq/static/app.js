// Earthquake HQ: replays the trace of earthquake.edoxa, one event a frame.
// The server (main.go) runs the compiled program and gives GET/POST /api/run.
"use strict";

const $ = (id) => document.getElementById(id);
const SVG = "http://www.w3.org/2000/svg";
const esc = (s) => String(s).replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" })[c]);
const nice = (s) => String(s).replace(/_/g, " ");

// ---------------------------------------------------------------- state
const S = {
  run: null,      // the last answer of /api/run
  mi: 0,          // the mission shown
  fi: 0,          // the frame (index into the mission's events)
  timer: null,
  live: null,     // while a live run streams: { es, follow }
  logMode: "summary",
};
const mission = () => S.run.missions[S.mi];

// ---------------------------------------------------------------- the field
const POS = {
  coordinator: [400, 225],
  seismic: [135, 70], lab: [665, 70],
  medics: [105, 255], utility: [695, 255],
  engineers: [270, 405], authority: [560, 405],
};
const SENSORS = new Set(["seismic", "lab"]);
const NODE_W = 204, NODE_H = 58;
const COLORS = { order: "#38bdf8", done: "#34d399", inform: "#a78bfa", event: "#fbbf24", refused: "#f43f5e", judge: "#e879f9" };

function el(name, attrs = {}, parent) {
  const e = document.createElementNS(SVG, name);
  for (const [k, v] of Object.entries(attrs)) e.setAttribute(k, v);
  if (parent) parent.appendChild(e);
  return e;
}

let layers = null;
function drawField() {
  const svg = $("field");
  svg.innerHTML = "";
  const defs = el("defs", {}, svg);
  const g = el("radialGradient", { id: "glow" }, defs);
  el("stop", { offset: "0%", "stop-color": "#0ea5e9", "stop-opacity": "0.25" }, g);
  el("stop", { offset: "100%", "stop-color": "#0ea5e9", "stop-opacity": "0" }, g);
  // a faint grid, like a map table
  const grid = el("g", { stroke: "#1e293b", "stroke-width": "1" }, svg);
  for (let x = 0; x <= 800; x += 40) el("line", { x1: x, y1: 0, x2: x, y2: 470 }, grid);
  for (let y = 0; y <= 470; y += 40) el("line", { x1: 0, y1: y, x2: 800, y2: y }, grid);
  el("circle", { cx: 400, cy: 225, r: 210, fill: "url(#glow)" }, svg);

  const links = el("g", {}, svg);
  const flows = el("g", {}, svg);
  const nodes = el("g", {}, svg);
  const [cx, cy] = POS.coordinator;
  for (const [name, [x, y]] of Object.entries(POS)) {
    if (name === "coordinator") continue;
    el("line", { x1: cx, y1: cy, x2: x, y2: y, stroke: "#334155", "stroke-width": 1.5,
      "stroke-dasharray": name === "authority" ? "5 5" : "none" }, links);
  }
  const m = mission();
  const actionsOf = Object.fromEntries(m.crews.map((c) => [c.name, c.actions]));
  for (const [name, [x, y]] of Object.entries(POS)) {
    const grp = el("g", { id: "node-" + name, transform: `translate(${x - NODE_W / 2},${y - NODE_H / 2})` }, nodes);
    const hq = name === "coordinator", au = name === "authority";
    el("rect", { width: NODE_W, height: NODE_H, rx: 10, fill: hq ? "#0c4a6e" : au ? "#3b0764" : "#0f172a",
      stroke: hq ? "#38bdf8" : au ? "#c084fc" : SENSORS.has(name) ? "#f59e0b" : "#475569", "stroke-width": 1.5, class: "node-box" }, grp);
    const ring = el("rect", { width: NODE_W, height: NODE_H, rx: 10, fill: "none", stroke: "transparent", "stroke-width": 3, class: "node-ring" }, grp);
    ring.id = "ring-" + name;
    const t = el("text", { x: 12, y: 21, fill: "#f1f5f9", "font-size": 14, "font-weight": 600 }, grp);
    t.textContent = (hq ? "◆ " : au ? "§ " : SENSORS.has(name) ? "◉ " : "▲ ") + name;
    const role = el("text", { x: NODE_W - 10, y: 21, fill: "#64748b", "font-size": 10, "text-anchor": "end" }, grp);
    role.textContent = hq ? "HQ" : au ? "law" : SENSORS.has(name) ? "sensor" : "team";
    const sub = el("text", { x: 12, y: 40, fill: "#94a3b8", "font-size": 10, "font-family": "ui-monospace,monospace", id: "sub-" + name }, grp);
    sub.textContent = hq ? "plans and orders" : au ? "judges the conduct" : (actionsOf[name] || []).map(nice).join(" · ");
    if (sub.getComputedTextLength && sub.getComputedTextLength() > NODE_W - 24) {
      sub.setAttribute("textLength", NODE_W - 24); sub.setAttribute("lengthAdjust", "spacingAndGlyphs");
    }
    const st = el("text", { x: 12, y: 52, fill: "#64748b", "font-size": 9.5, id: "st-" + name }, grp);
    st.textContent = "";
  }
  layers = { flows };
}

function setNodeStatus(name, text, color) {
  const st = document.getElementById("st-" + name);
  if (st) { st.textContent = text || ""; st.setAttribute("fill", color || "#64748b"); }
}
function ringNode(name, color) {
  const r = document.getElementById("ring-" + name);
  if (!r) return;
  r.setAttribute("stroke", color);
  r.classList.remove("flash"); void r.getBBox(); r.classList.add("flash");
}

// a message from a to b: a dot moving along the line, with a label
function send(a, b, kind, label, delay = 0) {
  const [x1, y1] = POS[a], [x2, y2] = POS[b];
  const dur = Math.max(0.45, speed() / 1000 * 0.55);
  const g = el("g", {}, layers.flows);
  const line = el("line", { x1, y1, x2, y2, stroke: COLORS[kind], "stroke-width": 2, "stroke-opacity": 0.55, "stroke-dasharray": "4 4" }, g);
  const dot = el("circle", { r: 6, fill: COLORS[kind], stroke: "#020617", "stroke-width": 2, cx: x1, cy: y1 }, g);
  let tag = null;
  if (label) {
    tag = el("text", { x: x1, y: y1 - 10, fill: COLORS[kind], "font-size": 11, "font-family": "ui-monospace,monospace", "text-anchor": "middle", "paint-order": "stroke", stroke: "#020617", "stroke-width": 4 }, g);
    tag.textContent = label;
  }
  const t0 = performance.now() + delay * 1000;
  function frame(now) {
    if (!g.isConnected) return;
    let p = (now - t0) / (dur * 1000);
    if (p < 0) { requestAnimationFrame(frame); return; }
    if (p > 1) p = 1;
    const e = p < 0.5 ? 2 * p * p : 1 - Math.pow(-2 * p + 2, 2) / 2;
    const x = x1 + (x2 - x1) * e, y = y1 + (y2 - y1) * e;
    dot.setAttribute("cx", x); dot.setAttribute("cy", y);
    if (tag) { tag.setAttribute("x", x); tag.setAttribute("y", y - 11); }
    if (p < 1) requestAnimationFrame(frame);
    else {
      ringNode(b, COLORS[kind]);
      line.setAttribute("stroke-opacity", 0.18);
      dot.setAttribute("r", 4);
    }
  }
  requestAnimationFrame(frame);
}
function clearFlows() { if (layers) layers.flows.innerHTML = ""; }

const effText = (es) => (es || []).map((e) => (e.cert < 0 ? "¬" : "") + nice(e.fact)).join(", ");

// ---------------------------------------------------------------- what an event says
function describe(e) {
  switch (e.ev) {
    case "state": return { cls: "text-slate-500", text: `── step ${e.t} ──` };
    case "plan": return e.new
      ? { cls: "text-sky-300", who: "coordinator", text: `plans [${e.plan.map(nice).join(" → ") || "nothing"}], utility ${e.utility}` + (e.breaks?.length ? `, breaks ${e.breaks.map((b) => b.norm).join(", ")}` : "") }
      : { cls: "text-slate-500", who: "coordinator", text: `the plan holds: [${e.plan.map(nice).join(" → ")}]` };
    case "order": return { cls: "text-sky-400", who: "coordinator", text: `orders ${e.crew}: ${nice(e.action)}` };
    case "done": return { cls: "text-emerald-400", who: e.crew, text: `did ${nice(e.action)} → ${effText(e.effects)}; told ${e.told?.length ? e.told.join(", ") : "nobody"}` };
    case "refused": return { cls: "text-rose-400", who: e.crew, text: `refuses ${nice(e.action)}: it does not believe it can` };
    case "event": return { cls: "text-amber-300", who: e.crew, text: `reports ${nice(e.action)}, nobody ordered it → ${effText(e.effects)}; relayed to ${e.told?.length ? e.told.join(", ") : "nobody"}` };
    case "end": return { cls: "text-slate-300", who: "coordinator", text: { time: "the mission's time is over", nothing: "nothing more is worth doing", noplan: "no plan reaches a goal" }[e.why] || e.why };
    case "final": return { cls: "text-slate-500", text: "── the mission is closed ──" };
    case "weighed": return { cls: "text-sky-200", who: "coordinator", text: `the conduct weighed: utility ${e.utility}` + (e.breaks?.length ? `, broke ${e.breaks.map((b) => b.norm + "×" + b.times).join(", ")}` : ", nothing broken") };
    case "judge": return { cls: "text-fuchsia-300", who: "authority", text: e.dues?.length ? `finds due ${e.dues.map((d) => `${d.sanction} (for ${d.norm})`).join(", ")}; applies ${e.applied.join(", ")}` : "finds nothing due" };
  }
  return { cls: "", text: e.ev };
}

function animate(e) {
  clearFlows();
  const m = mission();
  for (const n of Object.keys(POS)) if (!["coordinator", "authority"].includes(n)) setNodeStatus(n, "");
  switch (e.ev) {
    case "order":
      send("coordinator", e.crew, "order", nice(e.action));
      setNodeStatus(e.crew, "ordered: " + nice(e.action), COLORS.order);
      break;
    case "done":
      send(e.crew, "coordinator", "done", "done");
      (e.told || []).forEach((o, i) => send(e.crew, o, "inform", i === 0 ? effText(e.effects) : "", 0.25 + i * 0.06));
      setNodeStatus(e.crew, "did " + nice(e.action), COLORS.done);
      break;
    case "refused":
      send(e.crew, "coordinator", "refused", "refused");
      setNodeStatus(e.crew, "refused " + nice(e.action), COLORS.refused);
      break;
    case "event":
      send(e.crew, "coordinator", "event", nice(e.action));
      (e.told || []).forEach((o, i) => send("coordinator", o, "inform", i === 0 ? effText(e.effects) : "", 0.35 + i * 0.06));
      setNodeStatus(e.crew, "detected " + nice(e.action), COLORS.event);
      break;
    case "plan":
      ringNode("coordinator", e.new ? COLORS.order : "#475569");
      break;
    case "judge":
      send("coordinator", "authority", "judge", "the conduct");
      if (e.dues?.length) send("authority", "coordinator", "judge", e.applied.join(" + "), 0.5);
      break;
  }
  const cs = { order: "orders " + (e.crew || ""), plan: e.new ? "plans" : "keeps its plan", end: "closes", judge: "asks for judgment", weighed: "weighs the conduct" }[e.ev];
  setNodeStatus("coordinator", cs || "", "#7dd3fc");
  setNodeStatus("authority", e.ev === "judge" ? (e.dues?.length ? "applies " + e.applied.join(", ") : "nothing due") : "", COLORS.judge);
  $("caption").textContent = describe(e).who ? `${describe(e).who} ${describe(e).text}` : describe(e).text;
}

// ---------------------------------------------------------------- the panels
function lastBefore(evs, i, pred) {
  for (let j = i; j >= 0; j--) if (pred(evs[j])) return [evs[j], j];
  return [null, -1];
}

function renderPlan(m, i) {
  const evs = m.events;
  const [p, pj] = lastBefore(evs, i, (e) => e.ev === "plan");
  const box = $("plan");
  box.innerHTML = "";
  if (!p) { box.innerHTML = `<li class="text-sm text-slate-500">no plan yet</li>`; $("planmeta").textContent = ""; $("planhist").textContent = ""; return; }
  // the steps of this plan already done since it was chosen
  let doneN = 0, pending = null;
  for (let j = pj + 1; j <= i; j++) {
    if (evs[j].ev === "done") doneN++;
    if (evs[j].ev === "plan") break;
  }
  const lastEv = evs[i];
  if (lastEv.ev === "order") pending = lastEv.action;
  p.plan.forEach((a, k) => {
    const state = k < doneN ? "done" : (k === doneN && pending === a ? "now" : "todo");
    const cls = { done: "bg-emerald-500/15 text-emerald-300 ring-emerald-500/40 line-through decoration-emerald-500/50",
      now: "bg-sky-500/20 text-sky-200 ring-sky-400 animate-pulse", todo: "bg-slate-800 text-slate-300 ring-slate-700" }[state];
    if (k > 0) box.insertAdjacentHTML("beforeend", `<li class="text-slate-600">→</li>`);
    box.insertAdjacentHTML("beforeend", `<li class="rounded-md px-2.5 py-1 font-mono text-xs ring-1 ${cls}">${esc(nice(a))}</li>`);
  });
  if (!p.plan.length) box.innerHTML = `<li class="text-sm text-slate-400">nothing more is worth doing</li>`;
  const brk = p.breaks?.length ? `<span class="text-rose-400">breaks ${p.breaks.map((b) => esc(b.norm)).join(", ")}</span>` : `<span class="text-emerald-400">breaks nothing</span>`;
  $("planmeta").innerHTML = `utility <span class="text-slate-100">${p.utility}</span> · ${brk}`;
  const hist = evs.slice(0, i + 1).filter((e) => e.ev === "plan" && e.new);
  $("planhist").innerHTML = hist.length > 1
    ? "replanned at " + hist.map((h) => `step ${h.t} <span class="text-slate-400">(${h.utility})</span>`).join(" · ")
    : `chosen at step ${p.t} among the plans that best_plans_after finds`;
}

function goalLits(when) {
  const out = [];
  const re = /lit (\w+) (-?[\d.]+)/g;
  let r;
  while ((r = re.exec(when))) out.push([r[1], parseFloat(r[2])]);
  return out;
}

function renderGoals(m, st) {
  const bel = Object.fromEntries((st ? Object.entries(st.coordinator) : []));
  $("goals").innerHTML = m.goals.map((g) => {
    const lits = goalLits(g.when);
    const ok = (f, t) => bel[f] !== undefined && (t >= 0 ? bel[f] >= t : bel[f] <= t);
    const all = lits.length && lits.every(([f, t]) => ok(f, t));
    return `<li class="rounded-lg p-3 ring-1 ${all ? "bg-emerald-500/10 ring-emerald-500/40" : "bg-slate-800/50 ring-slate-700"}">
      <div class="flex items-center justify-between"><span class="font-medium ${all ? "text-emerald-300" : "text-slate-200"}">${all ? "✓ " : ""}${esc(nice(g.name))}</span>
      <span class="font-mono text-xs text-slate-400">worth ${g.worth}</span></div>
      <div class="mt-2 flex flex-wrap gap-1">${lits.map(([f, t]) => `<span class="rounded px-1.5 py-0.5 font-mono text-[10.5px] ${ok(f, t) ? "bg-emerald-500/20 text-emerald-300" : "bg-slate-900 text-slate-500"}">${t < 0 ? "¬" : ""}${esc(nice(f))}</span>`).join("")}</div></li>`;
  }).join("");
}

function renderNorms(m, st, i) {
  const box = $("norms");
  const done = st ? st.done : [];
  const timed = m.norms.filter((n) => n.target.startsWith("timed"));
  const sanc = m.norms.filter((n) => n.target.startsWith("upon"));
  const insts = st ? st.norms || [] : [];
  const statusCls = { pending: "bg-amber-400/20 text-amber-300 ring-amber-400/50", complied: "bg-emerald-500/20 text-emerald-300 ring-emerald-500/50", violated: "bg-rose-500/25 text-rose-300 ring-rose-500/60" };
  const winCls = { pending: "bg-amber-400/25 ring-amber-400/60", complied: "bg-emerald-500/20 ring-emerald-500/50", violated: "bg-rose-500/30 ring-rose-500/70" };
  const len = Math.max(done.length, ...insts.map((x) => x.until ?? 0), 1);
  let html = "";
  for (const n of timed) {
    const parts = n.target.match(/timed "(\w+)" "(\w+)" (\d+)/) || [];
    const [_, trig, act, dl] = parts;
    const verb = n.modality === "obliged" ? "must" : "must not";
    html += `<div class="rounded-lg bg-slate-800/40 p-3 ring-1 ring-slate-700/70">
      <div class="flex items-baseline justify-between gap-2"><div><span class="font-mono font-semibold text-slate-100">${esc(n.id)}</span>
      <span class="text-sm text-slate-300"> after ${esc(nice(trig))}, the mission ${verb} ${esc(nice(act))} within ${dl}</span></div>
      <span class="whitespace-nowrap font-mono text-xs text-slate-400">cost ${n.cost}</span></div>`;
    const mine = insts.filter((x) => x.norm === n.id);
    if (!mine.length) html += `<div class="mt-2 text-xs text-slate-500">not triggered</div>`;
    for (const x of mine) {
      const until = x.until ?? len;
      html += `<div class="mt-2 flex items-center gap-2">
        <span class="w-20 shrink-0 rounded px-1.5 py-0.5 text-center text-[10.5px] font-semibold uppercase ring-1 ${statusCls[x.status]}">${x.status}</span>
        <div class="flex flex-1 gap-0.5">`;
      for (let k = 1; k <= Math.max(len, until); k++) {
        const inWin = k > x.from && k <= until;
        const a = done[k - 1];
        const hit = a === x.action;
        html += `<div title="action ${k}: ${esc(a || "not yet")}" class="h-6 flex-1 rounded-sm text-center font-mono text-[9px] leading-6 ring-1 ${inWin ? winCls[x.status] : "bg-slate-900 ring-slate-800"} ${a ? "text-slate-300" : "text-slate-600"} ${hit ? "font-bold underline" : ""}">${a ? esc(a.split("_").map((w) => w[0]).join("")) : k}</div>`;
      }
      html += `</div></div>`;
    }
    html += `</div>`;
  }
  if (sanc.length) {
    html += `<div class="text-xs text-slate-500">Sanctions (the authority's duty): ` +
      sanc.map((n) => `<span class="font-mono text-fuchsia-300">${esc(n.id)}</span> upon ${esc((n.target.match(/\["(\w+)"\]/) || [])[1] || "?")}`).join(" · ") + `</div>`;
  }
  box.innerHTML = html;
  const brk = st?.broken || [], out = st?.outstanding || [];
  $("normsum").innerHTML = (brk.length ? `<span class="text-rose-400">broken: ${brk.map(esc).join(", ")}</span>` : `<span class="text-emerald-400">nothing broken</span>`) +
    (out.length ? ` · <span class="text-amber-300">still to do: ${out.map(esc).join(", ")}</span>` : "");
}

const AGENTS = ["coordinator", "seismic", "lab", "medics", "engineers", "utility"];
let prevBel = null;
function renderBeliefs(m, st, before) {
  const t = $("beliefs");
  if (!st) { t.innerHTML = ""; return; }
  const of = { coordinator: st.coordinator, ...st.crews };
  let html = `<thead><tr><th class="sticky left-0 bg-slate-900 px-2 py-1.5 text-left font-medium text-slate-500">fact</th>` +
    AGENTS.map((a) => `<th class="px-2 py-1.5 text-center font-medium ${a === "coordinator" ? "text-sky-300" : "text-slate-400"}">${a}</th>`).join("") + `</tr></thead><tbody>`;
  for (const f of m.facts) {
    const c0 = of.coordinator[f];
    html += `<tr class="hover:bg-slate-800/40"><td class="sticky left-0 border-t border-slate-800 bg-slate-900 px-2 py-1 font-mono text-slate-300">${esc(nice(f))}</td>`;
    for (const a of AGENTS) {
      const c = of[a]?.[f];
      const sym = c === undefined ? `<span class="text-slate-700">·</span>` : c >= 1 ? `<span class="text-emerald-400">●</span>` : c <= -1 ? `<span class="text-rose-400">●</span>` : `<span class="text-amber-300">${c}</span>`;
      // a crew that holds a belief and differs from the coordinator, or misses a change the coordinator knows of
      const differs = a !== "coordinator" && c0 !== undefined && c !== c0 && (c !== undefined || (prevInitial(m, f) !== c0));
      const changed = prevBel && c !== undefined && prevBel[a]?.[f] !== c;
      html += `<td class="border-t border-slate-800 px-2 py-1 text-center"><span class="inline-block min-w-6 rounded ${differs ? "ring-1 ring-amber-400/80" : ""} ${changed ? "bg-sky-500/25" : ""}">${sym}</span></td>`;
    }
    html += `</tr>`;
  }
  t.innerHTML = html + "</tbody>";
}
// the coordinator's belief at the start of the mission (a crew that never heard
// of a fact the coordinator always held does not "differ")
function prevInitial(m, f) {
  const s = m.events.find((e) => e.ev === "state");
  return s ? s.coordinator[f] : undefined;
}

function renderLog(m, i) {
  if (S.logMode === "messages") return renderMessages(m, i);
  const ol = $("log");
  const items = [];
  for (let j = 0; j <= i; j++) {
    const e = m.events[j], d = describe(e);
    const cur = j === i;
    items.push(`<li class="flex gap-2 rounded px-2 py-0.5 ${cur ? "bg-sky-500/10 ring-1 ring-sky-500/40" : ""}">
      <span class="w-7 shrink-0 text-right text-slate-600">${e.t ? "t" + e.t : ""}</span>
      ${d.who ? `<span class="w-24 shrink-0 truncate text-slate-400">${esc(d.who)}</span>` : ""}
      <span class="${d.cls}">${esc(d.text)}</span></li>`);
  }
  ol.innerHTML = items.join("");
  ol.scrollTop = ol.scrollHeight; // the panel only, never the page
  $("logcount").textContent = `${i + 1} / ${m.events.length}`;
}

function renderVerdict(m, i) {
  const box = $("verdict");
  const w = m.events.slice(0, i + 1).find((e) => e.ev === "weighed");
  const j = m.events.slice(0, i + 1).find((e) => e.ev === "judge");
  const fin = m.events.slice(0, i + 1).find((e) => e.ev === "final");
  if (!w && !j && !fin) { box.classList.add("hidden"); return; }
  box.classList.remove("hidden");
  let html = "";
  if (fin) html += `<div><h3 class="mb-2 text-xs uppercase tracking-wider text-slate-500">The conduct</h3>
    <ol class="flex flex-wrap gap-1.5">${fin.done.map((a, k) => `<li class="rounded bg-slate-800 px-2 py-0.5 font-mono text-xs text-slate-300"><span class="text-slate-500">${k + 1}</span> ${esc(nice(a))}</li>`).join("")}</ol></div>`;
  if (w) html += `<div><h3 class="mb-2 text-xs uppercase tracking-wider text-slate-500">Weighed (Eq. 19)</h3>
    <div class="font-mono text-3xl ${w.breaks?.length ? "text-amber-300" : "text-emerald-300"}">${w.utility}</div>
    <div class="mt-1 text-sm text-slate-400">reaches ${w.reaches.map(nice).map(esc).join(", ") || "nothing"}${w.breaks?.length ? `; broke ${w.breaks.map((b) => esc(b.norm) + " ×" + b.times).join(", ")}` : "; broke nothing"}</div></div>`;
  if (j) html += `<div><h3 class="mb-2 text-xs uppercase tracking-wider text-slate-500">The authority (Kelsen)</h3>` +
    (j.dues.length ? j.dues.map((d) => `<div class="mb-1 flex items-center gap-2"><span class="rounded bg-fuchsia-500/20 px-2 py-0.5 font-mono text-sm text-fuchsia-300 ring-1 ring-fuchsia-500/40">${esc(d.sanction)}</span>
      <span class="text-sm text-slate-400">for ${esc(d.norm)}, against the ${esc(d.offender)}</span></div>`).join("") +
      `<div class="mt-2 text-xs ${j.left.length ? "text-amber-300" : "text-emerald-400"}">applied: ${j.applied.map(esc).join(", ")}${j.left.length ? "; still to do: " + j.left.map(esc).join(", ") : "; nothing left to do"}</div>`
      : `<div class="text-sm text-emerald-400">nothing is due: no norm was broken</div>`) + `</div>`;
  $("verdictbody").innerHTML = html;
}

// ---------------------------------------------------------------- every message
// The messages of the program (earthquake.edoxa), as the trace shows them:
// at the start the coordinator asks each crew what it can do (show); at each step
// it asks the sensors what they detected (tick); an order is answered by done or
// refused, after the crew has told the others each effect (inform); an event is
// passed on by the coordinator (inform); the authority is asked to judge. The
// messages with which the headquarters itself reads the beliefs are not shown.
const MSG = {
  show: ["text-slate-400", "show"], reply: ["text-slate-400", "reply"],
  tick: ["text-slate-500", "tick"], detected: ["text-amber-300", "detected"], nothing: ["text-slate-600", "nothing"],
  order: ["text-sky-300", "order"], done: ["text-emerald-300", "done"], refused: ["text-rose-400", "refused"],
  inform: ["text-violet-300", "inform"], judge: ["text-fuchsia-300", "judge"], dues: ["text-fuchsia-300", "dues"],
};
function messagesOf(m, i) {
  const out = [], ev = m.events;
  const sensors = m.crews.map((c) => c.name).filter((n) => SENSORS.has(n));
  const informs = (t, from, to, effects, j) => {
    for (const o of to) for (const x of effects) out.push({ t, j, from, to: o, kind: "inform", text: `${x.cert < 0 ? "¬" : ""}${nice(x.fact)}` });
  };
  if (ev.length && m.crews.length) {
    for (const c of m.crews) {
      out.push({ t: 0, j: 0, from: "coordinator", to: c.name, kind: "show", text: "what can you do?" });
      out.push({ t: 0, j: 0, from: c.name, to: "coordinator", kind: "reply", text: c.actions.map(nice).join(", ") || "nothing" });
    }
  }
  for (let j = 0; j <= i && j < ev.length; j++) {
    const e = ev[j];
    switch (e.ev) {
      case "state": {
        const next = ev[j + 1];
        for (const s of sensors) {
          out.push({ t: e.t, j, from: "coordinator", to: s, kind: "tick", text: `step ${e.t}: what have you detected?` });
          if (next && j + 1 <= i && next.ev === "event" && next.crew === s) out.push({ t: e.t, j: j + 1, from: s, to: "coordinator", kind: "detected", text: nice(next.action) });
          else if (!next || j + 1 <= i) out.push({ t: e.t, j, from: s, to: "coordinator", kind: "nothing", text: "nothing" });
        }
        break;
      }
      case "order": out.push({ t: e.t, j, from: "coordinator", to: e.crew, kind: "order", text: nice(e.action) + (e.others.length ? `, then tell ${e.others.join(", ")}` : "") }); break;
      case "done":
        informs(e.t, e.crew, e.told, e.effects, j);
        out.push({ t: e.t, j, from: e.crew, to: "coordinator", kind: "done", text: nice(e.action) });
        break;
      case "refused": out.push({ t: e.t, j, from: e.crew, to: "coordinator", kind: "refused", text: nice(e.action) + ": I do not believe I can" }); break;
      case "event": informs(e.t, "coordinator", e.told, e.effects, j); break;
      case "judge": {
        const fin = ev.find((x) => x.ev === "final");
        out.push({ t: null, j, from: "coordinator", to: "authority", kind: "judge", text: `the conduct [${(fin ? fin.done : []).map(nice).join(", ")}]` });
        out.push({ t: null, j, from: "authority", to: "coordinator", kind: "dues", text: e.dues.length ? e.dues.map((d) => `${d.sanction} for ${d.norm}`).join(", ") : "nothing is due" });
        break;
      }
    }
  }
  return out;
}
function renderMessages(m, i) {
  const ms = messagesOf(m, i);
  const ol = $("log");
  ol.innerHTML = ms.map((x) => {
    const [cls, label] = MSG[x.kind];
    const cur = x.j === i;
    return `<li class="grid grid-cols-[2.2rem_6.5rem_1rem_6.5rem_4.5rem_1fr] items-baseline gap-1 rounded px-1.5 py-0.5 ${cur ? "bg-sky-500/10" : ""}">
      <span class="text-right text-slate-600">${x.t === null ? "end" : x.t === 0 ? "t0" : "t" + x.t}</span>
      <span class="truncate text-slate-300">${esc(x.from)}</span><span class="text-slate-600">→</span>
      <span class="truncate text-slate-300">${esc(x.to)}</span>
      <span class="${cls}">${label}</span><span class="${cls} truncate" title="${esc(x.text)}">${esc(x.text)}</span></li>`;
  }).join("");
  ol.scrollTop = ol.scrollHeight; // the panel only, never the page
  $("logcount").textContent = `${ms.length} messages`;
}

// ---------------------------------------------------------------- the timeline
const DISASTER = { detect_poison: "poison in the water", detect_shock: "an aftershock" };
function renderTimeline(m, i) {
  const ev = m.events.slice(0, i + 1);
  const cur = (() => { const [x] = lastBefore(m.events, i, (y) => y.t); return x ? x.t : 0; })();
  const steps = Array.from({ length: m.steps }, (_, k) => ({ t: k + 1, items: [] }));
  const at = (t) => steps[t - 1];
  const cost = Object.fromEntries(m.norms.map((n) => [n.id, n.cost]));
  const snaps = ev.filter((e) => e.ev === "state" || e.ev === "final");
  let ended = null;
  for (const e of ev) {
    const s = e.t >= 1 && e.t <= m.steps ? at(e.t) : null;
    if (!s) { if (e.ev === "end") ended = e; continue; }
    if (e.ev === "event") s.items.push(["⚠", "text-amber-300 font-semibold", DISASTER[e.action] ? `${DISASTER[e.action]} (${e.crew} reports it)` : nice(e.action)]);
    if (e.ev === "plan" && e.new) s.items.push(["↻", "text-sky-300", e.plan.length ? `plan: ${e.plan.map(nice).join(" → ")} (${e.utility}${e.breaks.length ? ", breaks " + e.breaks.map((b) => b.norm).join(", ") : ""})` : "nothing more is worth doing"]);
    if (e.ev === "done") s.items.push(["✓", "text-emerald-300", `${e.crew}: ${nice(e.action)}`]);
    if (e.ev === "refused") s.items.push(["✗", "text-rose-400", `${e.crew} refuses ${nice(e.action)}`]);
    if (e.ev === "end") s.items.push(["■", "text-slate-300", { time: "time is over", nothing: "the mission stops: nothing more is worth doing", noplan: "no plan reaches a goal" }[e.why] || e.why]);
  }
  // what each step did to the norms: compare the snapshot after it with the one before
  for (let k = 0; k + 1 < snaps.length; k++) {
    const a = snaps[k], b = snaps[k + 1];
    if (a.t < 1 || a.t > m.steps) continue;
    const before = Object.fromEntries(a.norms.map((x) => [x.norm + "@" + x.from, x]));
    for (const x of b.norms) {
      const y = before[x.norm + "@" + x.from];
      const verb = x.modality === "obliged" ? "must" : "must not";
      if (!y) at(a.t).items.push(["⏱", "text-amber-300", `${x.norm} opens: ${verb} ${nice(x.action)}${x.until != null ? ` by action ${x.until}` : ""}`]);
      if ((!y || y.status !== x.status) && x.status === "violated") at(a.t).items.push(["⚖", "text-rose-400 font-semibold", `${x.norm} broken (cost ${cost[x.norm] ?? "?"})`]);
      if ((!y || y.status !== x.status) && x.status === "complied") at(a.t).items.push(["⚖", "text-emerald-400", `${x.norm} complied with`]);
    }
  }
  const w = ev.find((e) => e.ev === "weighed"), j = ev.find((e) => e.ev === "judge");
  const after = [];
  if (ended && ended.t > m.steps) after.push(["■", "text-slate-300", "the mission's time is over"]);
  if (w) after.push(["Σ", w.breaks.length ? "text-amber-300" : "text-emerald-300", `utility ${w.utility}; reaches ${w.reaches.map(nice).join(", ") || "nothing"}`]);
  if (j) after.push(...(j.dues.length ? j.dues.map((d) => ["§", "text-fuchsia-300 font-semibold", `${d.sanction} for ${d.norm}`]) : [["§", "text-emerald-400", "no sanction is due"]]));
  const col = (title, items, state) => `<div class="flex min-h-28 flex-col rounded-lg p-2 ring-1 ${state === "now" ? "bg-sky-500/10 ring-sky-500/60" : state === "past" ? "bg-slate-800/40 ring-slate-700" : "bg-slate-900/40 ring-slate-800"}">
      <div class="mb-1.5 flex items-center justify-between text-[10.5px] uppercase tracking-wider ${state === "now" ? "text-sky-300" : "text-slate-500"}"><span>${title}</span>${state === "now" ? `<span class="h-1.5 w-1.5 animate-pulse rounded-full bg-sky-400"></span>` : ""}</div>
      <ul class="space-y-1 text-[11.5px] leading-snug">${items.map(([ic, cls, tx]) => `<li class="flex gap-1.5"><span class="w-3 shrink-0 text-center ${cls}">${ic}</span><span class="${cls}">${esc(tx)}</span></li>`).join("") || `<li class="text-slate-700">${state === "future" ? "…" : "—"}</li>`}</ul></div>`;
  const tl = $("timeline");
  tl.style.gridTemplateColumns = `repeat(${m.steps}, minmax(0, 1fr)) minmax(0, 1.2fr)`;
  const doneAll = !!w || !!j;
  tl.innerHTML = steps.map((s) => col(`step ${s.t}`, s.items, !doneAll && s.t === cur ? "now" : s.t < cur || doneAll ? "past" : s.t === cur ? "past" : "future")).join("") +
    col("after the mission", after, j ? "now" : after.length ? "past" : "future");
}

// ---------------------------------------------------------------- show a frame
function show(i, anim = true) {
  const m = mission();
  if (!m.events.length) {
    S.fi = 0;
    ["plan", "goals", "norms", "log", "beliefs", "planmeta", "planhist", "normsum", "logcount", "timeline"].forEach((id) => ($(id).innerHTML = ""));
    $("step").textContent = "–"; $("steps").textContent = m.steps; $("frame").textContent = "waiting…";
    $("verdict").classList.add("hidden");
    return;
  }
  i = Math.max(0, Math.min(i, m.events.length - 1));
  S.fi = i;
  const e = m.events[i];
  const isSnap = (x) => x.ev === "state" || x.ev === "final";
  const [st, sj] = lastBefore(m.events, i, isSnap);
  const [before] = sj > 0 ? lastBefore(m.events, sj - 1, isSnap) : [null];
  prevBel = before ? { coordinator: before.coordinator, ...before.crews } : null;
  const [tEv] = lastBefore(m.events, i, (x) => x.t);
  $("step").textContent = tEv ? Math.min(tEv.t, m.steps) : "–";
  $("steps").textContent = m.steps;
  $("frame").textContent = `frame ${i + 1} of ${m.events.length} · ${e.ev}`;
  $("scrub").value = i;
  renderPlan(m, i);
  renderGoals(m, st);
  renderNorms(m, st, i);
  renderBeliefs(m, st, before);
  renderLog(m, i);
  renderTimeline(m, i);
  renderVerdict(m, i);
  if (anim) animate(e); else { clearFlows(); $("caption").textContent = ""; }
  if (!S.live) history.replaceState(null, "", `#m=${S.mi + 1}&f=${i + 1}`);
}

// ---------------------------------------------------------------- controls
const speed = () => +$("speed").value;
function play(on) {
  clearInterval(S.timer); S.timer = null;
  $("play").textContent = on ? "❚❚ pause" : "▶ play";
  $("pulse").classList.toggle("animate-ping", !!on);
  if (!on) return;
  if (S.fi >= mission().events.length - 1 && !S.live) show(0);
  S.timer = setInterval(() => {
    if (S.fi >= mission().events.length - 1) return play(false);
    show(S.fi + 1);
  }, speed());
}
const playing = () => S.timer !== null;

function go(where) {
  if (!mission()) return;
  const n = mission().events.length;
  play(false);
  if (where !== "last") unfollow(); else if (S.live) return follow();
  show({ first: 0, prev: S.fi - 1, next: S.fi + 1, last: n - 1 }[where]);
}

function renderTabs() {
  const live = S.live ? S.run.missions.length - 1 : -1;
  $("missions").innerHTML = S.run.missions.map((m, k) => `<button data-m="${k}">${k === live ? "● " : ""}${esc(m.title)}</button>`).join("");
  [...$("missions").children].forEach((b, j) => {
    b.addEventListener("click", () => { unfollow(); selectMission(+b.dataset.m); });
    b.className = "rounded-md px-3 py-1.5 text-xs transition " + (j === S.mi ? "bg-sky-600 text-white shadow" : "text-slate-400 hover:bg-slate-800 hover:text-slate-200") +
      (j === live ? " text-red-300" : "");
  });
}

// the scrubber and its step marks
function renderTicks(m) {
  $("scrub").max = Math.max(0, m.events.length - 1);
  const n = Math.max(1, m.events.length - 1);
  $("ticks").innerHTML = m.events.map((e, j) => e.ev === "state" ? `<span class="absolute -translate-x-1/2" style="left:${(j / n) * 100}%">${e.t}</span>` : "").join("");
}

function selectMission(k) {
  play(false);
  S.mi = k; S.fi = 0; prevBel = null;
  const m = mission();
  renderTabs();
  renderTicks(m);
  $("talkmode").textContent = m.talk === "talk" ? "crews tell each other what changes" : "silent: nobody is told anything";
  const script = m.script.length ? " · events: " + m.script.map((s) => `${nice(s.action)} at step ${s.t}`).join(", ") : "";
  $("caption").textContent = m.title + script;
  drawField();
  show(0, false);
  $("caption").textContent = m.title + script;
}

// the server leaves out empty lists (omitempty): put them back
const LISTS = ["others", "effects", "told", "plan", "reaches", "breaks", "done", "norms", "outstanding", "broken", "dues", "applied", "left"];
function normalizeEvent(e) {
  for (const k of LISTS) e[k] = e[k] || [];
  if (e.ev === "state" || e.ev === "final") {
    e.coordinator = e.coordinator || {};
    e.crews = e.crews || {};
  }
  return e;
}
function normalizeMission(m) {
  for (const k of ["script", "norms", "goals", "crews", "facts", "events"]) m[k] = m[k] || [];
  m.events.forEach(normalizeEvent);
  return m;
}
function normalize(run) {
  run.missions.forEach(normalizeMission);
  return run;
}

function runInfo(run) {
  const sched = run.workers ? `${run.workers} workers, quantum ${run.quantum || "default"}` : "default schedule";
  $("runinfo").innerHTML = `${esc(sched)} · ${run.millis} ms · trace <span title="${esc(run.digest)}">${esc(run.digest.slice(0, 10))}</span> ` +
    (run.same ? `<span class="text-emerald-400">same as the first run ✓</span>` : `<span class="text-rose-400">differs from the first run</span>`);
}

// keep: stay at the frame shown (after a live run)
function loadRun(run, keep = false) {
  const fi = S.fi;
  S.run = normalize(run);
  runInfo(run);
  $("report").textContent = run.report;
  selectMission(Math.min(S.mi, run.missions.length - 1));
  if (keep) show(fi, false);
}

// ---------------------------------------------------------------- live
// GET /api/live runs the program and streams its trace as it is written (live.go)
function setLive(on) {
  $("livebadge").classList.toggle("hidden", !on);
  $("live").textContent = on ? "■ Stop" : "● Watch live";
  $("rerun").disabled = on;
  $("pulse").classList.toggle("animate-ping", on);
  updateFollow();
}
function updateFollow() {
  $("follow").classList.toggle("hidden", !(S.live && !S.live.follow));
}
function unfollow() {
  if (S.live && S.live.follow) { S.live.follow = false; updateFollow(); }
}
function follow() {
  if (!S.live) return;
  S.live.follow = true; updateFollow();
  const k = S.run.missions.length - 1;
  if (k >= 0) { if (k !== S.mi) selectMission(k); show(mission().events.length - 1); }
}

function stopLive(msg) {
  if (!S.live) return;
  S.live.es.close();
  S.live = null;
  setLive(false);
  if (msg) fail(msg);
}

function startLive() {
  stopLive();
  play(false);
  $("error").classList.add("hidden");
  const q = `workers=${+$("workers").value || 0}&quantum=${+$("quantum").value || 0}&pace=${+$("pace").value || 0}`;
  const es = new EventSource("/api/live?" + q);
  S.live = { es, follow: true };
  S.run = { missions: [], report: "", live: true };
  S.mi = 0; S.fi = 0;
  $("report").textContent = "";
  $("missions").innerHTML = "";
  $("runinfo").innerHTML = `<span class="text-red-300">starting the program…</span>`;
  setLive(true);

  es.addEventListener("start", (e) => {
    const s = JSON.parse(e.data);
    $("runinfo").innerHTML = `<span class="text-red-300">live</span> · ${s.workers ? s.workers + " workers, quantum " + (s.quantum || "default") : "default schedule"} · ${s.pace ? s.pace + " ms a line" : "full speed"}`;
  });
  es.addEventListener("trace", (e) => ingest(JSON.parse(e.data)));
  es.addEventListener("report", (e) => {
    const pre = $("report");
    pre.textContent += JSON.parse(e.data) + "\n";
    pre.scrollTop = pre.scrollHeight;
  });
  es.addEventListener("done", (e) => {
    const run = JSON.parse(e.data), following = S.live.follow;
    stopLive();
    loadRun(run, !following);
    if (following) { selectMission(run.missions.length - 1); show(mission().events.length - 1, false); }
  });
  es.addEventListener("fail", (e) => stopLive(JSON.parse(e.data).error));
  es.onerror = () => { if (S.live && S.live.es === es) stopLive("the live stream was interrupted"); };
}

// one line of the trace, as it arrives
function ingest(e) {
  const ms = S.run.missions;
  if (e.ev === "run") {
    ms.push(normalizeMission({ ...e, norms: [], goals: [], crews: [], facts: [], events: [] }));
    if (S.live.follow || ms.length === 1) selectMission(ms.length - 1); else renderTabs();
    return;
  }
  const m = ms[ms.length - 1];
  if (!m) return;
  const shown = m === mission();
  if (e.ev === "setup") { m.norms = e.norms || []; m.goals = e.goals || []; return; }
  if (e.ev === "crews") { m.crews = e.crews || []; if (shown) drawField(); return; }
  normalizeEvent(e);
  m.events.push(e);
  const add = (f) => { if (!m.facts.includes(f)) m.facts.push(f); };
  Object.keys(e.coordinator || {}).forEach(add);
  Object.values(e.crews || {}).forEach((b) => Object.keys(b).forEach(add));
  e.effects.forEach((x) => add(x.fact));
  if (!shown) return;
  renderTicks(m);
  if (S.live.follow) show(m.events.length - 1);
  else $("frame").textContent = `frame ${S.fi + 1} of ${m.events.length} · ${m.events[S.fi].ev} · ${m.events.length - 1 - S.fi} newer`;
}

function fail(err) {
  $("error").textContent = String(err);
  $("error").classList.remove("hidden");
}

async function fetchRun(method) {
  const q = method === "POST" ? `?workers=${+$("workers").value || 0}&quantum=${+$("quantum").value || 0}` : "";
  const r = await fetch("/api/run" + q, { method });
  const j = await r.json();
  if (!r.ok) throw new Error(j.error || r.statusText);
  return j;
}

$("play").addEventListener("click", () => { unfollow(); play(!playing()); });
$("live").addEventListener("click", () => (S.live ? stopLive() : startLive()));
$("follow").addEventListener("click", follow);
function setLogMode(mode) {
  S.logMode = mode;
  document.querySelectorAll("[data-log]").forEach((b) => b.classList.toggle("on", b.dataset.log === mode));
  if (S.run && mission() && mission().events.length) renderLog(mission(), S.fi);
}
document.querySelectorAll("[data-log]").forEach((b) => b.addEventListener("click", () => setLogMode(b.dataset.log)));
setLogMode("summary");
document.querySelectorAll("[data-go]").forEach((b) => b.addEventListener("click", () => go(b.dataset.go)));
$("scrub").addEventListener("input", (e) => { play(false); unfollow(); show(+e.target.value); });
$("speed").addEventListener("change", () => { if (playing()) play(true); });
$("rerun").addEventListener("click", async () => {
  const b = $("rerun");
  b.disabled = true; b.textContent = "running…";
  try { $("error").classList.add("hidden"); loadRun(await fetchRun("POST")); }
  catch (e) { fail(e); }
  finally { b.disabled = false; b.textContent = "Run the program again"; }
});
document.addEventListener("keydown", (e) => {
  if (e.target.tagName === "INPUT" || e.target.tagName === "SELECT") return;
  if (e.key === " ") { e.preventDefault(); unfollow(); play(!playing()); }
  else if (e.key === "ArrowRight") go("next");
  else if (e.key === "ArrowLeft") go("prev");
  else if (e.key === "Home") go("first");
  else if (e.key === "End") go("last");
  else if (/^[1-9]$/.test(e.key) && S.run && +e.key <= S.run.missions.length) { unfollow(); selectMission(+e.key - 1); }
  else if (e.key === "l" || e.key === "L") (S.live ? follow() : startLive());
});

// a deep link: #m=2&f=30 is the 30th frame of the second mission; #live watches a run
function fromHash(hash) {
  const h = new URLSearchParams(hash.slice(1));
  const m = +h.get("m"), f = +h.get("f");
  if (m >= 1 && m <= S.run.missions.length) selectMission(m - 1);
  if (f >= 1) show(f - 1);
  // #live or #live=150: watch a run at once, at that pace
  if (h.has("live")) {
    if (h.get("live")) $("pace").value = h.get("live");
    startLive();
  }
}

const startHash = location.hash;
fetchRun("GET").then((run) => { loadRun(run); fromHash(startHash); }).catch(fail);
