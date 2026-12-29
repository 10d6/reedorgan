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
}
