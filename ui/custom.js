// Reed Organ's own controls (synthkit API.md §9): drawknobs, gauges and treadles.
export function register(sk) {
  const TRAVEL = 26;   // px a knob slides from in to out

  // Clicking, dragging and keys for a part that slides between 0 and 1: click for all or
  // nothing, drag to leave it part way. along(dx, dy): how far a drag has moved it.
  const slides = (node, ctx, id, name, { along, said, onOff }, show) => {
    let value = 0, from = null;
    node.tabIndex = 0; node.setAttribute("role", onOff ? "switch" : "slider"); node.setAttribute("aria-label", name);
    if (!onOff) { node.setAttribute("aria-valuemin", "0"); node.setAttribute("aria-valuemax", "100"); }
    ctx.onParam(id, (v) => {
      value = +v; if (onOff) node.setAttribute("aria-checked", String(value > 0.5));
      else { node.setAttribute("aria-valuenow", Math.round(value * 100)); node.setAttribute("aria-valuetext", said(value)); }
      show(value);
    });
    const set = (v) => { v = Math.min(1, Math.max(0, v)); if (onOff) v = v > 0.5 ? 1 : 0; if (v !== value) ctx.set(id, v); };
    const toggle = () => set(value > 0.5 ? 0 : 1);
    const gesture = (on) => { const f = ctx.gesture || sk.gesture; if (f) f(id, on); };
    node.addEventListener("pointerdown", (e) => { if (e.button !== 0) return; node.setPointerCapture(e.pointerId); from = { x: e.clientX, y: e.clientY, v: value, moved: false }; });
    node.addEventListener("pointermove", (e) => {
      if (!from) return;
      const dx = e.clientX - from.x, dy = e.clientY - from.y;
      if (!from.moved && Math.hypot(dx, dy) < 4) return;
      if (!from.moved) { from.moved = true; gesture(true); node.classList.add("dragging"); }
      let v = from.v + along(dx, dy); if (v < 0.06) v = 0; if (v > 0.94) v = 1;   // it seats at both ends
      set(v);
    });
    const end = (e) => {
      if (!from) return;
      const moved = from.moved; from = null; node.classList.remove("dragging");
      if (moved) gesture(false); else if (e.type === "pointerup") toggle();
    };
    node.addEventListener("pointerup", end); node.addEventListener("pointercancel", end);
    node.addEventListener("keydown", (e) => {
      const k = e.key, step = onOff ? 1 : e.shiftKey ? 0.01 : 0.1;
      if (k === "Enter" || k === " ") toggle();
      else if (k === "ArrowUp" || k === "ArrowRight") set(value + step);
      else if (k === "ArrowDown" || k === "ArrowLeft") set(value - step);
      else if (k === "Home") set(0); else if (k === "End") set(1); else return;
      e.preventDefault(); e.stopPropagation();
    });
  };

  // A stop.
  sk.widget("drawknob", (el, ctx) => {
    const id = ctx.spec.params[0], name = ctx.param(id).name;
    const foot = name.match(/^(.*?)\s*(\d+')$/), words = foot ? foot[1] : name;
    el.classList.add("drawknob");
    const knob = document.createElement("div"), stem = document.createElement("i"), face = document.createElement("b"), label = document.createElement("span");
    knob.className = "dk"; label.textContent = words; face.append(label);
    if (foot) { const f = document.createElement("small"); f.textContent = foot[2]; face.append(f); }
    const state = document.createElement("div"); state.className = "dk-state"; state.setAttribute("aria-hidden", "true");
    knob.append(stem, face); el.append(knob, state); knob.style.setProperty("--travel", TRAVEL + "px");
    const said = (v) => (v < 0.02 ? "In" : v > 0.98 ? "Drawn" : Math.round(v * 100) + "%");
    slides(knob, ctx, id, name, { along: (dx, dy) => dy / 70, said, onOff: !!ctx.spec.onOff }, (v) => {
      knob.style.setProperty("--out", v); knob.classList.toggle("out", v >= 0.02); state.textContent = said(v);
    });
  });

  // A knee lever: hangs under the keys and swings to the right.
  sk.widget("kneeLever", (el, ctx) => {
    const id = ctx.spec.params[0], name = ctx.param(id).name;
    el.classList.add("knee");
    const box = document.createElement("div"), arm = document.createElement("i"), label = document.createElement("div"), state = document.createElement("div");
    box.className = "kl"; label.className = "kl-name"; label.textContent = name; state.className = "dk-state"; state.setAttribute("aria-hidden", "true");
    box.append(arm); el.append(box, label, state);
    const said = (v) => (v < 0.02 ? "Off" : v > 0.98 ? "Full" : Math.round(v * 100) + "%");
    slides(box, ctx, id, name, { along: (dx) => dx / 90, said }, (v) => { box.style.setProperty("--out", v); state.textContent = said(v); });
  });

  // A round-faced gauge on a live meter. o: source, full, step (between marks), per (units at 1), label, words(value).
  const gauge = (el, ctx, o) => {
    el.classList.add("gauge"); el.setAttribute("role", "meter"); el.setAttribute("aria-label", o.label); el.setAttribute("aria-valuemin", "0"); el.setAttribute("aria-valuemax", String(o.full));
    let marks = ""; const n = o.full / o.step * 2;
    for (let i = 0; i <= n; i++) {
      const a = (-60 + i * 120 / n) * Math.PI / 180, big = i % 2 === 0, s = Math.sin(a), c = -Math.cos(a), r0 = big ? 44 : 48;
      marks += `<line x1="${60 + r0 * s}" y1="${66 + r0 * c}" x2="${60 + 53 * s}" y2="${66 + 53 * c}"/>`;
      if (big) marks += `<text x="${60 + 35 * s}" y="${69 + 35 * c}">${i / 2 * o.step}</text>`;
    }
    el.innerHTML = `<svg viewBox="0 0 120 84" aria-hidden="true"><path class="g-face" d="M4 70A56 56 0 0 1 116 70L116 80L4 80Z"/><g class="g-marks">${marks}</g><line class="g-needle" x1="60" y1="66" x2="60" y2="18"/><circle cx="60" cy="66" r="5"/></svg><div class="dk-state"></div>`;
    const needle = el.querySelector(".g-needle"), text = el.querySelector(".dk-state"); let shown = -1;
    const show = (v) => {
      if (!Number.isFinite(v)) return;
      const at = Math.round(v * o.per * 50) / 50; if (at === shown) return; shown = at;
      needle.setAttribute("transform", `rotate(${(-60 + Math.min(1, at / o.full) * 120).toFixed(1)} 60 66)`);
      text.textContent = o.words(at); el.setAttribute("aria-valuenow", at.toFixed(1));
    };
    show(0); ctx.onMeter(o.source, show);
  };
  // In inches of water, as an organ builder reads it.
  sk.widget("windGauge", (el, ctx) => gauge(el, ctx, { source: "wind.now", label: "Wind", full: 4, step: 1, per: 1000 / 249, words: (v) => v.toFixed(1) + " in. of water" }));
  sk.widget("fanGauge", (el, ctx) => { el.classList.add("small"); gauge(el, ctx, { source: "fan.now", label: "Fan speed", full: 8, step: 2, per: 10, words: (v) => (v < 0.05 ? "Still" : v.toFixed(1) + " a second") }); });

  // The treadles. Hold one to tread; they also show the automatic player's feet.
  sk.widget("treadles", (el, ctx) => {
    el.classList.add("treadles");
    const row = document.createElement("div"), text = document.createElement("div"); row.className = "td-row"; text.className = "dk-state"; el.append(row, text);
    const held = new Set(), boards = {}, at = { left: 0, right: 0 }; let auto = true, watching = false;
    const draw = (foot) => boards[foot].style.setProperty("--down", (auto && !watching && !held.has(foot) ? 0 : at[foot]).toFixed(2));
    const press = (foot, down) => {
      if (held.has(foot) === down) return;
      if (down) held.add(foot); else held.delete(foot);
      boards[foot].setAttribute("aria-pressed", String(down)); ctx.send("treadle." + foot, down ? 1 : 0);
    };
    for (const foot of ["left", "right"]) {
      const b = document.createElement("button"); b.type = "button"; b.className = "td"; b.setAttribute("aria-label", foot === "left" ? "Left treadle" : "Right treadle"); b.setAttribute("aria-pressed", "false");
      b.append(document.createElement("i")); row.append(b); boards[foot] = b;
      b.addEventListener("pointerdown", (e) => { if (e.button !== 0) return; b.setPointerCapture(e.pointerId); press(foot, true); });
      for (const t of ["pointerup", "pointercancel", "lostpointercapture"]) b.addEventListener(t, () => press(foot, false));
      b.addEventListener("keydown", (e) => { if (e.key === " " || e.key === "Enter") { e.preventDefault(); e.stopPropagation(); if (!e.repeat) press(foot, true); } });
      b.addEventListener("keyup", (e) => { if (e.key === " " || e.key === "Enter") { e.preventDefault(); press(foot, false); } });
      b.addEventListener("blur", () => press(foot, false));
      ctx.onMeter("foot." + foot, (v) => { if (Number.isFinite(v)) { at[foot] = v; draw(foot); } });
    }
    // Watching the automatic player's feet is off unless asked for; your own always show.
    const watch = document.createElement("button"); watch.type = "button"; watch.className = "td-watch"; watch.textContent = "Show pumping";
    const setWatch = (on) => { watching = on; watch.setAttribute("aria-pressed", String(on)); draw("left"); draw("right"); };
    watch.addEventListener("click", () => { setWatch(!watching); try { localStorage.setItem("reed-organ.watch", watching ? "1" : "0"); } catch { /* not kept, then */ } });
    let kept = false; try { kept = localStorage.getItem("reed-organ.watch") === "1"; } catch { /* no storage here */ }
    setWatch(kept); el.append(watch);
    const KEY = { ArrowLeft: "left", ArrowRight: "right" };
    // The arrow keys tread too, except while they're moving a control or a caret.
    document.addEventListener("keydown", (e) => {
      const foot = KEY[e.key]; if (!foot || e.defaultPrevented || e.ctrlKey || e.metaKey || e.altKey) return;
      if (e.target.closest && e.target.closest("input, select, textarea, [contenteditable], [role=slider], [role=menu], [role=tablist], [role=radiogroup], [role=dialog]")) return;
      e.preventDefault(); if (!e.repeat) press(foot, true);
    });
    document.addEventListener("keyup", (e) => { if (KEY[e.key]) press(KEY[e.key], false); });
    window.addEventListener("blur", () => { for (const f of [...held]) press(f, false); });
    ctx.onParam("wind.auto", (on) => { auto = !!on; watch.hidden = !auto; draw("left"); draw("right"); text.textContent = on ? "Pumped for you" : "Hold to tread"; });
  });
}
