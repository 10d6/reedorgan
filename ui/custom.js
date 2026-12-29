// Reed Organ's own controls (synthkit API.md §9): the drawknobs and the fan.
export function register(sk) {
  const TRAVEL = 26;   // px a knob slides from in to out

  // A stop: click to draw it fully or push it in, drag to leave it part way.
  sk.widget("drawknob", (el, ctx) => {
    const id = ctx.spec.params[0], name = ctx.param(id).name;
    const foot = name.match(/^(.*?)\s*(\d+')$/), words = foot ? foot[1] : name;
    el.classList.add("drawknob");
    const knob = document.createElement("div"), stem = document.createElement("i"), face = document.createElement("b"), label = document.createElement("span");
    knob.className = "dk"; knob.tabIndex = 0; knob.setAttribute("role", "slider"); knob.setAttribute("aria-label", name);
    knob.setAttribute("aria-valuemin", "0"); knob.setAttribute("aria-valuemax", "100");
    label.textContent = words; face.append(label);
    if (foot) { const f = document.createElement("small"); f.textContent = foot[2]; face.append(f); }
    const state = document.createElement("div"); state.className = "dk-state"; state.setAttribute("aria-hidden", "true");
    knob.append(stem, face); el.append(knob, state);

    let value = 0, from = null;
    const said = (v) => (v < 0.02 ? "In" : v > 0.98 ? "Drawn" : Math.round(v * 100) + "%");
    ctx.onParam(id, (v) => {
      value = v; knob.style.setProperty("--out", v); knob.classList.toggle("out", v >= 0.02);
      knob.setAttribute("aria-valuenow", Math.round(v * 100)); knob.setAttribute("aria-valuetext", said(v)); state.textContent = said(v);
    });
    const set = (v) => ctx.set(id, Math.min(1, Math.max(0, v)));
    const toggle = () => set(value > 0.5 ? 0 : 1);
    const gesture = (on) => { const f = ctx.gesture || sk.gesture; if (f) f(id, on); };
    knob.addEventListener("pointerdown", (e) => {
      if (e.button !== 0) return;
      knob.setPointerCapture(e.pointerId); from = { y: e.clientY, v: value, moved: false };
    });
    knob.addEventListener("pointermove", (e) => {
      if (!from) return;
      const d = e.clientY - from.y;
      if (!from.moved && Math.abs(d) < 4) return;
      if (!from.moved) { from.moved = true; gesture(true); knob.classList.add("dragging"); }
      let v = from.v + d / 70; if (v < 0.06) v = 0; if (v > 0.94) v = 1;   // it seats at both ends
      set(v);
    });
    const end = (e) => {
      if (!from) return;
      const moved = from.moved; from = null; knob.classList.remove("dragging");
      if (moved) gesture(false); else if (e.type === "pointerup") toggle();
    };
    knob.addEventListener("pointerup", end); knob.addEventListener("pointercancel", end);
    knob.addEventListener("keydown", (e) => {
      const k = e.key, step = e.shiftKey ? 0.01 : 0.1;
      if (k === "Enter" || k === " ") toggle();
      else if (k === "ArrowUp" || k === "ArrowRight") set(value + step);
      else if (k === "ArrowDown" || k === "ArrowLeft") set(value - step);
      else if (k === "Home") set(0); else if (k === "End") set(1); else return;
      e.preventDefault(); e.stopPropagation();
    });
    knob.style.setProperty("--travel", TRAVEL + "px");
  });

  // The paddle, turning at the speed the engine says.
  sk.widget("fanView", (el, ctx) => {
    el.classList.add("fan-view"); el.setAttribute("role", "img"); el.setAttribute("aria-label", "The tremolo fan");
    const slot = document.createElement("div"), card = document.createElement("i"), text = document.createElement("div");
    slot.className = "fan-slot"; text.className = "dk-state"; slot.append(card); el.append(slot, text);
    let beats = 0, angle = Math.PI / 2, last = 0, running = false;
    const calm = matchMedia("(prefers-reduced-motion: reduce)");
    // Seen from the front: the card's height is how much of the opening it covers.
    const draw = () => { const c = Math.cos(angle); card.style.transform = `scaleY(${Math.max(0.06, Math.abs(c)).toFixed(3)})`; card.style.filter = `brightness(${(0.8 + 0.25 * c).toFixed(3)})`; };
    const frame = (t) => {
      const dt = last ? Math.min(0.1, (t - last) / 1000) : 0; last = t; angle += Math.PI * beats * dt;
      if (beats === 0) { angle = Math.PI / 2; running = false; last = 0; draw(); return; }
      draw(); requestAnimationFrame(frame);
    };
    ctx.onMessage("fan.speed", (b) => {
      beats = b; text.textContent = b > 0 ? b.toFixed(1) + " a second" : "Still";
      if (b > 0 && !running && !calm.matches) { running = true; requestAnimationFrame(frame); }
    });
    text.textContent = "Still"; draw();
  });

  // The wind gauge, in inches of water as an organ builder reads it.
  sk.widget("windGauge", (el, ctx) => {
    const FULL = 4;   // inches
    el.classList.add("wind-gauge"); el.setAttribute("role", "meter"); el.setAttribute("aria-label", "Wind"); el.setAttribute("aria-valuemin", "0"); el.setAttribute("aria-valuemax", String(FULL));
    let marks = "";
    for (let i = 0; i <= 8; i++) {
      const a = (-60 + i * 15) * Math.PI / 180, big = i % 2 === 0, s = Math.sin(a), c = -Math.cos(a), r0 = big ? 44 : 48;
      marks += `<line x1="${60 + r0 * s}" y1="${66 + r0 * c}" x2="${60 + 53 * s}" y2="${66 + 53 * c}"/>`;
      if (big) marks += `<text x="${60 + 35 * s}" y="${69 + 35 * c}">${i / 2}</text>`;
    }
    el.innerHTML = `<svg viewBox="0 0 120 84" aria-hidden="true"><path class="wg-face" d="M4 70A56 56 0 0 1 116 70L116 80L4 80Z"/><g class="wg-marks">${marks}</g><line class="wg-needle" x1="60" y1="66" x2="60" y2="18"/><circle cx="60" cy="66" r="5"/></svg><div class="dk-state"></div>`;
    const needle = el.querySelector(".wg-needle"), text = el.querySelector(".dk-state"); let shown = -1;
    ctx.onMeter("wind.now", (v) => {
      if (!Number.isFinite(v)) return;
      const inches = v * 1000 / 249, at = Math.round(inches * 50) / 50; if (at === shown) return; shown = at;
      needle.setAttribute("transform", `rotate(${(-60 + Math.min(1, at / FULL) * 120).toFixed(1)} 60 66)`);
      text.textContent = at.toFixed(1) + " in. of water"; el.setAttribute("aria-valuenow", at.toFixed(1));
    });
  });

  // The treadles. Hold one to tread; they also show the automatic player's feet.
  sk.widget("treadles", (el, ctx) => {
    el.classList.add("treadles");
    const row = document.createElement("div"), text = document.createElement("div"); row.className = "td-row"; text.className = "dk-state"; el.append(row, text);
    const held = new Set(), boards = {};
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
      ctx.onMeter("foot." + foot, (v) => { if (Number.isFinite(v)) b.style.setProperty("--down", v.toFixed(2)); });
    }
    const KEY = { ArrowLeft: "left", ArrowRight: "right" };
    // The arrow keys tread too, except while they're moving a control or a caret.
    document.addEventListener("keydown", (e) => {
      const foot = KEY[e.key]; if (!foot || e.defaultPrevented || e.ctrlKey || e.metaKey || e.altKey) return;
      if (e.target.closest && e.target.closest("input, select, textarea, [contenteditable], [role=slider], [role=menu], [role=tablist], [role=radiogroup], [role=dialog]")) return;
      e.preventDefault(); if (!e.repeat) press(foot, true);
    });
    document.addEventListener("keyup", (e) => { if (KEY[e.key]) press(KEY[e.key], false); });
    window.addEventListener("blur", () => { for (const f of [...held]) press(f, false); });
    ctx.onParam("wind.auto", (on) => { text.textContent = on ? "Pumped for you" : "Hold to tread"; });
  });
}
