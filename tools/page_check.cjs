// This synth's own page: tabs, stop knobs over their volumes, treadles from any tab, "Modulate…",
// and no sideways scrolling from phone to desktop. synthkit's browser-test.cjs covers the sound.
//   NODE_PATH=$(npm root -g) node tools/page_check.cjs build-web/web/reed_organ.html [folder for screenshots]
const { chromium } = require("playwright"), path = require("path");
(async () => {
  const [file, shots] = process.argv.slice(2), url = "file://" + path.resolve(file); let bad = 0;
  const check = (ok, what) => { console.log(ok ? "  ok  " : "  FAIL", what); if (!ok) ++bad; };
  const b = await chromium.launch();
  const open = async (width, height) => {
    const p = await b.newPage({ viewport: { width, height } }); p.setDefaultTimeout(8000);
    p.on("pageerror", (e) => check(false, "page error: " + e));
    await p.goto(url); await p.waitForTimeout(1500); return p;
  };
  const tab = (p) => p.evaluate(() => [...document.querySelectorAll('[role=tab][aria-selected=true]')].map((t) => t.textContent.trim())[0]);
  const TABS = ["Organ", "Arpeggiator and sequencer", "Modulation", "Expression"];
  for (const width of [390, 820, 1280]) {
    const p = await open(width, 1500);
    check(await tab(p) === "Organ", `${width}: opens on Organ`);
    for (const t of TABS) {
      await p.getByRole("tab", { name: t, exact: true }).click(); await p.waitForTimeout(250);
      check(!await p.evaluate(() => document.documentElement.scrollWidth > innerWidth), `${width}: ${t} fits the width`);
      if (shots) await p.screenshot({ path: path.join(shots, `${width}-${t.split(" ")[0].toLowerCase()}.png`), fullPage: true });
    }
    await p.getByRole("tab", { name: "Organ", exact: true }).click(); await p.waitForTimeout(250);
    if (width >= 800) check(await p.evaluate(() => [...document.querySelectorAll('[data-param^="volume."]')].every((v) => {
      const s = v.previousElementSibling; if (!s) return false;
      const a = s.getBoundingClientRect(), c = v.getBoundingClientRect(); return Math.abs(a.x + a.width / 2 - c.x - c.width / 2) <= 2 && c.y >= a.bottom - 1; })), `${width}: each volume sits under its stop`);
    await p.close();
  }
  const p = await open(1280, 1500), pressed = () => p.evaluate(() => [...document.querySelectorAll(".td")].map((x) => x.getAttribute("aria-pressed")).join());
  await p.getByRole("tab", { name: "Modulation", exact: true }).click(); await p.evaluate(() => document.activeElement.blur());
  await p.keyboard.down("ArrowLeft"); await p.waitForTimeout(300); check((await pressed()).includes("true"), "the left arrow treads from another tab");
  await p.keyboard.up("ArrowLeft"); await p.waitForTimeout(200); check(!(await pressed()).includes("true"), "and lets go");
  await p.getByRole("tab", { name: "Organ", exact: true }).click();
  const k = p.locator('[data-param="voice.bloom"]').first(); await k.evaluate((e) => e.scrollIntoView({ block: "center" })); await p.waitForTimeout(200);
  const r = await k.boundingBox(); await p.mouse.click(r.x + r.width / 2, r.y + 24, { button: "right" }); await p.getByText("Modulate…").first().click(); await p.waitForTimeout(400);
  check(await p.getByText("Modulate Bloom with").isVisible(), '"Modulate…" on a knob offers its sources');
  await b.close(); console.log(bad ? `${bad} failed` : "all passed"); process.exit(bad ? 1 : 0);
})();
