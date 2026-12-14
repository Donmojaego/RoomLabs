"use strict";
// =============================================================================
// Room Labs Audio — interface édition 2 (kit VST FX Full HD)
// Trois vues, toujours dans cet ordre : Signature (finition propre au plugin) → Studio noir → Pocket blanc → Signature.
// Fond opaque 1920 x 1080 couvrant toute la fenêtre (4 coins droits) ; tailles logiques 960 x 540 (Full) et 680 x 383 (Pocket).
// Molette = ombre de contact + graduations + corps (fixes) + repère qui tourne autour du pivot central (−135° à +135°).
// Boutons et interrupteurs : images off / hover / on séparées ; textes, valeurs, écrans et vumètres dessinés en code.
// La vue choisie est un état d'interface (projet), jamais un paramètre audio : le son, l'automation et le bypass ne bougent pas.
// =============================================================================
const RL2 = (() => {
  const NATIVE = !!(window.__JUCE__ && window.__JUCE__.backend);
  const $ = s => document.querySelector(s);
  const el = (t, c, h) => { const e = document.createElement(t); if (c) e.className = c; if (h != null) e.innerHTML = h; return e; };
  const call = NATIVE ? (() => { let n = 0; const pend = new Map();
    window.__JUCE__.backend.addEventListener("__juce__complete", ({ promiseId, result }) => { const f = pend.get(promiseId); if (f) { pend.delete(promiseId); f(result); } });
    return (name, ...params) => new Promise(res => { const id = n++; pend.set(id, res); window.__JUCE__.backend.emitEvent("__juce__invoke", { name, params, resultId: id }); });
  })() : null;
  const init0 = k => NATIVE ? ((window.__JUCE__.initialisationData[k] || [])[0]) : undefined;
  const SIZE = { full: [960, 540], pocket: [680, 383] };
  const st = { params: {}, ranges: {}, view: "signature", layout: null, mock: null, watchers: {}, parts: [], screens: [], last: null };
  const watch = (id, f) => { (st.watchers[id] = st.watchers[id] || []).push(f); };
  const P = id => st.params[id] ?? 0;
  const api = (name, ...a) => NATIVE ? call(name, ...a) : (st.mock ? st.mock(name, ...a) : Promise.resolve(null));
  function set(id, v, fromHost) { st.params[id] = v; (st.watchers[id] || []).forEach(f => f(v)); if (!fromHost) api("setParam", id, v); }
  const gesture = (id, b) => NATIVE && call("gesture", id, b);
  const R = id => st.ranges[id] || [0, 1, 0, 1];
  const toN = (id, v) => { const [a, b, , sk] = R(id); const x = Math.min(1, Math.max(0, (v - a) / (b - a))); return sk && sk !== 1 ? Math.pow(x, sk) : x; };
  const fromN = (id, n) => { const [a, b, , sk] = R(id); n = Math.min(1, Math.max(0, n)); return a + (b - a) * (sk && sk !== 1 ? Math.pow(n, 1 / sk) : n); };
  const A = name => (window.RL_ASSETS && window.RL_ASSETS[name]) || name;
  const VIEWS = () => st.layout.views || [["signature", st.layout.signature, "full", "Signature"], ["studio", "studio_noir", "full", "Studio noir"], ["pocket", "pocket_blanc", "pocket", "Pocket blanc"]];
  const cur = () => VIEWS().find(v => v[0] === st.view) || VIEWS()[0];
  const img = (part) => A(`k2_${cur()[1]}_${part}.webp`);
  let scale = 1;

  const CSS = `
:root{--ui:"Segoe UI",system-ui,-apple-system,"Helvetica Neue",Arial,sans-serif;--mono:"Cascadia Mono","SF Mono",Consolas,monospace}
[data-fin=vert]{--ink:#eef8f2;--ink2:#a9d6c0;--acc:#3ff0a6;--glow:rgba(63,240,166,.55);--scr:#03100c;--scrInk:#47f2ad;--grid:rgba(71,242,173,.12);--menu:#0c1c16;--line:#2b6b53}
[data-fin=studio_noir]{--ink:#eef1f5;--ink2:#a3adb8;--acc:#7fd8ff;--glow:rgba(127,216,255,.5);--scr:#07090c;--scrInk:#d9eefc;--grid:rgba(200,230,255,.10);--menu:#15181c;--line:#4b5560}
[data-fin=pocket_blanc]{--ink:#202326;--ink2:#5b6167;--acc:#16a36a;--glow:rgba(22,163,106,.4);--scr:#0b0e10;--scrInk:#58f0b0;--grid:rgba(88,240,176,.12);--menu:#f3f1ec;--line:#9a968e}
[data-fin=verre_bleu]{--ink:#eef6ff;--ink2:#9fc0e6;--acc:#59c7ff;--glow:rgba(89,199,255,.55);--scr:#040a14;--scrInk:#7fd6ff;--grid:rgba(127,214,255,.12);--menu:#0c1626;--line:#2f5f8f}
[data-fin=bois]{--ink:#fbf1e2;--ink2:#d8c2a2;--acc:#ffb35c;--glow:rgba(255,179,92,.5);--scr:#0d0905;--scrInk:#ffc98a;--grid:rgba(255,201,138,.12);--menu:#20160e;--line:#7a5a3a}
[data-fin=rack_graphite]{--ink:#eef0f2;--ink2:#a7adb3;--acc:#ff9f43;--glow:rgba(255,159,67,.5);--scr:#08090b;--scrInk:#ffc68a;--grid:rgba(255,198,138,.10);--menu:#16181b;--line:#565c63}
*{box-sizing:border-box;-webkit-user-select:none;user-select:none}
html,body{margin:0;width:100%;height:100%;overflow:hidden;background:#111 center/cover no-repeat;font-family:var(--ui)}
#stage{position:absolute;left:0;top:0;transform-origin:0 0;overflow:hidden}
#fond{position:absolute;inset:0;width:100%;height:100%;pointer-events:none}
.p{position:absolute}
.brand{font:700 11px var(--ui);letter-spacing:5px;color:var(--ink);opacity:.72;white-space:nowrap;text-shadow:0 1px 2px rgba(0,0,0,.4)}
[data-fin=pocket_blanc] .brand{text-shadow:none}
.title{font:800 30px var(--ui);color:var(--ink);letter-spacing:.5px;white-space:nowrap;text-shadow:0 1px 2px rgba(0,0,0,.35)}
[data-fin=pocket_blanc] .title{text-shadow:none}
.tb{display:flex;gap:6px;align-items:center}
.vbtn{height:26px;border-radius:13px;padding:0 12px;border:1px solid var(--line);background:rgba(0,0,0,.25);color:var(--ink);font:800 12px var(--ui);letter-spacing:1px;cursor:pointer;display:flex;align-items:center;gap:7px;white-space:nowrap}
[data-fin=pocket_blanc] .vbtn{background:rgba(255,255,255,.55)}
.vbtn i{width:9px;height:9px;border-radius:50%;background:var(--acc);box-shadow:0 0 6px var(--glow)}
.vbtn:hover{border-color:var(--acc);box-shadow:0 0 10px var(--glow)}
.vbtn.ic{width:26px;padding:0;justify-content:center}
.kn{cursor:ns-resize;touch-action:none}
.kn img{position:absolute;inset:0;width:100%;height:100%;pointer-events:none}
.kn .rep{will-change:transform}
.kn:hover .body{filter:brightness(1.07)}
.kn .lbl,.kn .val{position:absolute;left:-30px;right:-30px;text-align:center;white-space:nowrap}
.kn .lbl{font:800 13px var(--ui);letter-spacing:1.2px;color:var(--ink);text-transform:uppercase}
.kn .val{font:500 12px var(--mono);color:var(--ink2);font-variant-numeric:tabular-nums}
.bt{cursor:pointer}
.bt img{position:absolute;inset:0;width:100%;height:100%;pointer-events:none;opacity:0;transition:opacity .12s}
.bt img.off{opacity:1}.bt:hover img.hov{opacity:1}.bt.on img.on{opacity:1}.bt.on img.off,.bt.on img.hov{opacity:0}
.bt span{position:absolute;inset:0;display:flex;align-items:center;justify-content:center;font:800 12px var(--ui);letter-spacing:1.2px;color:var(--ink2);text-transform:uppercase;white-space:nowrap;padding-bottom:2px}
.bt.on span{color:var(--ink);text-shadow:0 0 8px var(--glow)}
.bt span::before{content:"";width:0;height:7px;border-radius:50%;background:var(--acc);box-shadow:0 0 8px var(--glow);opacity:0;transition:width .15s,margin .15s,opacity .15s;flex:none}
.bt.on span::before{width:7px;margin-right:7px;opacity:1}
[data-fin=pocket_blanc] .bt span{color:#4c5258}[data-fin=pocket_blanc] .bt.on span{color:#111;text-shadow:none}
.bt:focus-visible,.kn:focus-visible{outline:2px solid var(--acc);outline-offset:3px;border-radius:8px}
.scr canvas,.vu canvas{position:absolute}
.scr img,.vu img{position:absolute;inset:0;width:100%;height:100%;pointer-events:none}
.pop{position:absolute;z-index:20;background:var(--menu);color:var(--ink);border-radius:10px;padding:6px;box-shadow:0 0 0 1px var(--line),0 10px 30px rgba(0,0,0,.5);font:600 13px var(--ui);display:none}
.pop.on{display:block}
#menu{max-height:470px;overflow:auto}
.pop .it{padding:6px 12px;border-radius:6px;cursor:pointer;white-space:nowrap}
.pop .it:hover{background:rgba(128,128,128,.2)}.pop .it.on{background:var(--acc);color:#111;font-weight:800}
.pop h4{margin:4px 8px 6px;font-size:12px;letter-spacing:1.5px;color:var(--acc)}
#about{width:440px;padding:16px 18px;line-height:1.45}
#about p{font-size:13px;margin:0 0 10px}
#tip{position:absolute;z-index:30;background:#111;color:#eee;font:12px var(--ui);padding:6px 9px;border-radius:7px;max-width:280px;pointer-events:none;opacity:0;transition:opacity .15s}
#tip.on{opacity:.95}
#toast{position:absolute;left:50%;bottom:14px;transform:translateX(-50%);background:rgba(10,12,12,.92);color:#eee;font:13px var(--ui);padding:8px 14px;border-radius:9px;opacity:0;transition:opacity .2s;pointer-events:none;z-index:40;white-space:nowrap}
#toast.on{opacity:1}`;

  function fit() {
    const [w, h] = SIZE[cur()[2]];
    scale = Math.min(innerWidth / w, innerHeight / h);
    const s = $("#stage"); s.style.width = w + "px"; s.style.height = h + "px"; s.style.transform = `scale(${scale})`;
    s.style.left = Math.max(0, (innerWidth - w * scale) / 2) + "px"; s.style.top = Math.max(0, (innerHeight - h * scale) / 2) + "px";
    st.screens.forEach(sc => sc.resize());
  }
  addEventListener("resize", fit);
  let tT = 0;
  function toast(m, ms = 2000) { const t = $("#toast"); if (!t) return; t.textContent = m; t.classList.add("on"); clearTimeout(tT); tT = setTimeout(() => t.classList.remove("on"), ms); }
  let tipT = 0;
  document.addEventListener("pointerover", e => {
    const t = e.target.closest && e.target.closest("[data-tip]"), tip = $("#tip"); if (!tip) return; clearTimeout(tipT);
    if (!t) { tip.classList.remove("on"); return; }
    tipT = setTimeout(() => { const r = t.getBoundingClientRect(), sr = $("#stage").getBoundingClientRect(), [w, h] = SIZE[cur()[2]];
      tip.textContent = t.dataset.tip; tip.style.left = Math.min(w - 290, Math.max(4, (r.left - sr.left) / scale)) + "px";
      tip.style.top = Math.min(h - 50, (r.bottom - sr.top) / scale + 6) + "px"; tip.classList.add("on"); }, 650);
  });
  document.addEventListener("pointerdown", e => { clearTimeout(tipT); const t = $("#tip"); if (t) t.classList.remove("on"); if (!e.target.closest(".pop,.vbtn,.bt")) document.querySelectorAll(".pop").forEach(p => p.classList.remove("on")); });
  function menu(anchor, items, curI, pick, title) {
    const m = $("#menu"); m.innerHTML = title ? `<h4>${title}</h4>` : "";
    items.forEach((it, i) => { const d = el("div", "it" + (i === curI ? " on" : ""), it); d.onclick = () => { m.classList.remove("on"); pick(i); }; m.appendChild(d); });
    const r = anchor.getBoundingClientRect(), sr = $("#stage").getBoundingClientRect(), [w, h] = SIZE[cur()[2]];
    m.classList.add("on");
    m.style.left = Math.max(4, Math.min(w - m.offsetWidth - 4, (r.left - sr.left) / scale)) + "px";
    const y = (r.bottom - sr.top) / scale + 4; m.style.top = (y + m.offsetHeight > h ? Math.max(4, (r.top - sr.top) / scale - m.offsetHeight - 4) : y) + "px";
  }
  const place = (e, x, y, w, h) => { e.style.left = x + "px"; e.style.top = y + "px"; if (w != null) e.style.width = w + "px"; if (h != null) e.style.height = h + "px"; $("#stage").appendChild(e); return e; };
  function fmt(id, v) { const f = (st.layout.formats || {})[id]; if (f) return f(v); const [a, b] = R(id); return Math.round((v - a) / (b - a) * 100) + " %"; }

  // ---- composants
  function knob(o) {   // {id, label, cx, cy, d, tip}
    const e = place(el("div", "p kn"), o.cx - o.d / 2, o.cy - o.d / 2, o.d, o.d); e.dataset.tip = o.tip || ""; e.tabIndex = 0;
    const body = el("div", "body"); body.style.cssText = "position:absolute;inset:0";
    const lay = ["ombre_contact", "graduations", "molette", "repere_rotatif"].map(n => { const i = el("img", n === "repere_rotatif" ? "rep" : ""); i.src = img(n); body.appendChild(i); return i; });
    const lbl = el("div", "lbl", o.label), val = el("div", "val");
    lbl.style.top = (o.d * .98) + "px"; val.style.top = (o.d * .98 + 17) + "px";
    e.append(body, lbl, val);
    const render = v => { const n = toN(o.id, v); lay[3].style.transform = `rotate(${(-135 + 270 * n).toFixed(2)}deg)`; val.textContent = fmt(o.id, v); };
    watch(o.id, render); render(P(o.id));
    let y0 = 0, n0 = 0;
    e.addEventListener("pointerdown", ev => { if (ev.button) return; ev.preventDefault(); e.setPointerCapture(ev.pointerId); y0 = ev.clientY; n0 = toN(o.id, P(o.id)); gesture(o.id, true);
      const mv = m => set(o.id, fromN(o.id, n0 + (y0 - m.clientY) * (m.shiftKey ? .001 : .005) / Math.max(.5, scale)));
      const up = () => { e.removeEventListener("pointermove", mv); e.removeEventListener("pointerup", up); gesture(o.id, false); };
      e.addEventListener("pointermove", mv); e.addEventListener("pointerup", up); });
    e.addEventListener("dblclick", () => set(o.id, R(o.id)[2]));
    e.addEventListener("wheel", ev => { ev.preventDefault(); set(o.id, fromN(o.id, toN(o.id, P(o.id)) - Math.sign(ev.deltaY) * (ev.shiftKey ? .004 : .02))); }, { passive: false });
    e.addEventListener("keydown", ev => { const d = { ArrowUp: .02, ArrowRight: .02, ArrowDown: -.02, ArrowLeft: -.02 }[ev.key]; if (d) { ev.preventDefault(); set(o.id, fromN(o.id, toN(o.id, P(o.id)) + d)); } });
    return e;
  }
  function button(o) {   // {id?, value?, label, x, y, w, h, choice?, onClick?, sprite: "bouton"|"interrupteur"}
    const sp = o.sprite || "bouton";
    const e = place(el("div", "p bt"), o.x, o.y, o.w, o.h); e.dataset.tip = o.tip || ""; e.tabIndex = 0;
    for (const [c, n] of [["off", "off"], ["hov", "hover"], ["on", "on"]]) { const i = el("img", c); i.src = img(`${sp}_${n}`); e.appendChild(i); }
    const s = el("span", "", o.label); e.appendChild(s);
    if (o.id && o.choice) {
      const names = () => R(o.id)[4] || [];
      const lab = o.names || names;
      watch(o.id, v => { s.textContent = (o.prefix || "") + (lab()[Math.round(v)] || ""); e.classList.toggle("on", o.litWhen ? o.litWhen(v) : true); });
      e.onclick = () => menu(e, lab(), Math.round(P(o.id)), i => set(o.id, i), o.menuTitle);
    } else if (o.id) {
      const val = o.value;
      watch(o.id, v => e.classList.toggle("on", val === undefined ? v > .5 : Math.round(v) === val));
      e.onclick = () => val === undefined ? set(o.id, P(o.id) > .5 ? 0 : 1) : set(o.id, val);
    }
    if (o.onClick) e.addEventListener("click", () => o.onClick(e));
    e.addEventListener("keydown", ev => { if (ev.key === "Enter" || ev.key === " ") { ev.preventDefault(); e.click(); } });
    if (o.id) (st.watchers[o.id] || []).slice(-1)[0](P(o.id));
    return e;
  }
  // écran : cadre (une image) + canvas clipsé dans l'ouverture (marges 7 % / 17 % / 18 % comme le guide)
  function screen(o) {   // {x, y, w, h, compact?, draw(c, w, h, fb)}
    const e = place(el("div", "p scr"), o.x, o.y, o.w, o.h);
    const cv = el("canvas"), fr = el("img"); fr.src = img(o.compact ? "ecran_compact" : "ecran_large");
    const ix = o.w * (o.inset ?? .07), iy = o.h * (o.inset ?? .17), iw = o.w - 2 * ix, ih = o.h - iy - o.h * (o.inset ?? .18);
    cv.style.left = ix + "px"; cv.style.top = iy + "px"; cv.style.width = iw + "px"; cv.style.height = ih + "px";
    e.append(fr, cv);                     // tracé par-dessus la vitre du cadre
    const sc = { resize() { const d = Math.min(3, (devicePixelRatio || 1) * scale); cv.width = Math.round(iw * d); cv.height = Math.round(ih * d); sc.d = d; sc.draw(st.last); },
      draw(f) { const c = cv.getContext("2d"); c.setTransform(sc.d || 1, 0, 0, sc.d || 1, 0, 0); c.clearRect(0, 0, iw, ih); o.draw(c, iw, ih, f || {}); } };
    st.screens.push(sc); return sc;
  }
  function vu(o) {   // {x, y, w, h, compact?, get: fb => [dB gauche, dB droite]}
    const e = place(el("div", "p vu"), o.x, o.y, o.w, o.h); if (o.tip) e.dataset.tip = o.tip;
    const cv = el("canvas"), fr = el("img"); fr.src = img(o.compact ? "vu_ecran_compact" : "vu_ecran");
    const ix = o.w * .2, iy = o.h * .1, iw = o.w - 2 * ix, ih = o.h - 2 * iy;
    cv.style.left = ix + "px"; cv.style.top = iy + "px"; cv.style.width = iw + "px"; cv.style.height = ih + "px";
    e.append(fr, cv);
    let hold = -60;
    const sc = { resize() { const d = Math.min(3, (devicePixelRatio || 1) * scale); cv.width = Math.round(iw * d); cv.height = Math.round(ih * d); sc.d = d; sc.draw(st.last); },
      draw(f) {
        const c = cv.getContext("2d"); c.setTransform(sc.d || 1, 0, 0, sc.d || 1, 0, 0); c.clearRect(0, 0, iw, ih);
        const v = f && o.get ? o.get(f) : null; const db = v ? Math.max(v[0], v[1]) : -60; hold = Math.max(db, hold - 1.2);
        const n = 12, gap = 3, sh = (ih - gap * (n - 1)) / n, lit = Math.round(n * Math.min(1, Math.max(0, (db + 60) / 60)));
        const ink = getComputedStyle($("#stage")).getPropertyValue("--scrInk").trim() || "#4f4";
        for (let k = 0; k < n; k++) { const yy = ih - (k + 1) * sh - k * gap; c.fillStyle = k >= n - 1 ? "#ff5a4a" : k >= n - 3 ? "#ffc14a" : ink; c.globalAlpha = k < lit ? 1 : .14; c.fillRect(0, yy, iw, sh); }
        c.globalAlpha = 1;
      } };
    st.screens.push(sc); return sc;
  }
  function text(o) { const e = place(el("div", "p " + (o.cls || "")), o.x, o.y, o.w, o.h); e.innerHTML = o.html; if (o.align) e.style.textAlign = o.align; return e; }

  // ---- vues
  function nextView() { const v = VIEWS(), i = v.findIndex(x => x[0] === st.view); setView(v[(i + 1) % v.length][0], true); }
  function setView(v, save) {
    st.view = v; const [, fin, kind, name] = cur();
    if (save) { api("setPref", "view", v); toast("Vue : " + name + " — le son et les réglages ne changent pas", 1600); }
    if (NATIVE) call("setFace", SIZE[kind][0], SIZE[kind][1]);
    render();
  }
  function render() {
    const [, fin, kind] = cur(), [w, h] = SIZE[kind];
    st.parts = []; st.screens = []; st.watchers = {};
    document.body.style.backgroundImage = `url(${img("fond_" + kind)})`;   // si l'hôte garde une autre taille : la matière couvre tout
    document.body.innerHTML = `<div id="stage" data-fin="${fin}"><img id="fond"></div>`;
    $("#fond").src = img("fond_" + kind);
    const L = st.layout, H = L[kind];
    // en-tête commun : marque, nom, sélecteur de vue (toujours présent, y compris en Pocket), aide
    if (H.brand) text({ x: H.brand[0], y: H.brand[1], html: "ROOM LABS AUDIO", cls: "brand" });
    text({ x: H.title[0], y: H.title[1], html: L.title, cls: "title" + (kind === "pocket" ? " sm" : "") }).style.fontSize = (H.titleSize || 30) + "px";
    const tb = place(el("div", "p tb"), H.tools[0], H.tools[1]);
    const vb = el("button", "vbtn", `<i></i>${cur()[3]}`); vb.dataset.tip = "Vue : " + VIEWS().map(v => v[3]).join(" → ") + " (le son ne change pas)"; vb.onclick = nextView;
    const ib = el("button", "vbtn ic", "i"); ib.dataset.tip = "Aide, licence et à propos"; ib.onclick = () => $("#about").classList.toggle("on");
    const zb = el("button", "vbtn ic", "⤢"); zb.dataset.tip = "Taille de la fenêtre";
    zb.onclick = () => menu(zb, ["80 %", "100 %", "125 %", "150 %", "200 %"], -1, i => api("setPref", "zoom", [80, 100, 125, 150, 200][i]), "TAILLE");
    tb.append(vb, ib, zb);
    H.build(api2);
    if (L.plateClass) $("#stage").classList.add(...L.plateClass.split(/\s+/));
    const s = $("#stage");
    s.appendChild(el("div", "pop", "")).id = "menu";
    const ab = el("div", "pop", `<h4>${L.title.toUpperCase()}</h4><p>${L.help || ""}</p><div class="lic"></div>`); ab.id = "about"; s.appendChild(ab);
    ab.style.left = "20px"; ab.style.top = "20px"; ab.style.maxHeight = (h - 40) + "px"; ab.style.overflow = "auto";
    if (window.RLLicenseUI) RLLicenseUI.mount(ab.querySelector(".lic"), { call: (...a) => NATIVE ? call(...a) : Promise.resolve(null), native: NATIVE, product: "Room Labs Audio · " + L.title, version: init0("version") || "" });
    s.appendChild(el("div", "", "")).id = "tip"; s.appendChild(el("div", "", "")).id = "toast";
    for (const k in st.watchers) st.watchers[k].forEach(f => f(P(k)));
    fit();
  }
  const api2 = { knob, button, screen, vu, text, P, set, menu, watch, rerender: () => render(), fin: () => cur()[1], img, css: n => getComputedStyle($("#stage")).getPropertyValue(n).trim(), view: () => st.view };

  async function start(layout) {
    st.layout = layout;
    const style = el("style", "", CSS); document.head.appendChild(style);
    const s = NATIVE ? await call("getState") : await layout.mockState();
    st.ranges = s.ranges || {}; Object.assign(st.params, s.params || {});
    if (!NATIVE) st.mock = layout.mock;
    const prefs = init0("prefs") || {};
    const q = new URLSearchParams(location.search).get("view");
    st.view = q || prefs.view || VIEWS()[0][0]; if (!VIEWS().some(v => v[0] === st.view)) st.view = VIEWS()[0][0];                 // nouvelle instance : Signature
    setView(st.view, false);
    const onFb = f => { st.last = f; st.screens.forEach(sc => sc.draw(f)); };
    if (NATIVE) {
      window.__JUCE__.backend.addEventListener("params", o => { for (const k in o) set(k, o[k], true); });
      window.__JUCE__.backend.addEventListener("fb", onFb);
    } else setInterval(() => onFb(layout.mockFb && layout.mockFb()), 33);
    window.RL2_TEST = { st, setView, P, set };
  }
  return { start, P, set, api, toast, NATIVE, range: id => R(id) };
})();
