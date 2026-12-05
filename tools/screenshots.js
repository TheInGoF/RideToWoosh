#!/usr/bin/env node
// Takes screenshots of the web UI in several widths, using the test server.
//
//   python3 tools/dev_server.py 8080 &
//   node tools/screenshots.js <output folder> [base url]
//
// Needs Playwright (npm i playwright). File names: <shot>-<width>.png
const { chromium } = require("playwright");
const fs = require("fs");

const out = process.argv[2] || "screenshots";
const base = process.argv[3] || "http://localhost:8080";
const WIDTHS = { phone: [390, 844], small: [320, 640], tablet: [820, 1180], desktop: [1280, 800] };

// [name, scene, hash, language, steps on the page]
const SHOTS = [
  ["home", "riding", "home", "en", async (page, api) => { await api("/__press?on=SHFT_UP_R_BTN"); await api("/__press?on="); await api("/__press?on=A_BTN"); await api("/__press?on="); await api("/__press?on=SHFT_UP_L_BTN"); }],
  ["home-waiting", "wififail", "home", "de", null],
  ["keys", "riding", "keys", "en", async (page, api) => api("/__press?on=SHFT_DN_L_BTN")],
  ["picker", "riding", "keys", "en", async page => page.click('.maprow[data-btn="A_BTN"] .cap')],
  ["settings", "update", "settings", "en", null],
  ["settings-de", "riding", "settings", "de", null],
  ["wizard-welcome", "fresh", "home", "de", null],
  ["wizard-networks", "fresh", "home", "de", async page => { await page.click("#wzBody .btn.primary"); await page.waitForSelector(".nets"); }],
  ["wizard-password", "fresh", "home", "de", async page => { await page.click("#wzBody .btn.primary"); await page.click(".nets button"); }],
  ["wizard-done", "fresh", "home", "de", async page => { await page.click("#wzBody .btn.primary"); await page.click(".nets button"); await page.fill("#wzPass", "geheim123"); await page.click("#wzBody .btn.primary"); await page.waitForSelector(".resulticon"); }],
  ["confirm", "update", "settings", "de", async page => page.click("#updInstall")],
];

(async () => {
  fs.mkdirSync(out, { recursive: true });
  const only = process.env.ONLY ? process.env.ONLY.split(",") : null;
  const browser = await chromium.launch();
  const errors = [];
  for (const [size, [width, height]] of Object.entries(WIDTHS)) {
    if (process.env.SIZES && !process.env.SIZES.split(",").includes(size)) continue;
    for (const [name, scene, hash, lang, steps] of SHOTS) {
      if (only && !only.includes(name)) continue;
      const context = await browser.newContext({ viewport: { width, height }, deviceScaleFactor: Number(process.env.SCALE || 1) });
      const page = await context.newPage();
      page.on("pageerror", e => errors.push(`${name}-${size}: ${e.message}`));
      page.on("console", m => { if (m.type() === "error") errors.push(`${name}-${size}: ${m.text()}`); });
      const api = path => page.request.get(base + path);
      await api("/__scene?name=" + scene);
      await page.addInitScript(l => localStorage.setItem("lang", l), lang);
      await page.goto(`${base}/#${hash}`);
      await page.waitForFunction(() => document.querySelector("#rideState").textContent !== "");
      if (steps) await steps(page, api);
      await page.waitForTimeout(350);
      // No element may stick out of the page sideways.
      const overflow = await page.evaluate(() => document.documentElement.scrollWidth - window.innerWidth);
      if (overflow > 0) errors.push(`${name}-${size}: page is ${overflow}px wider than the screen`);
      await page.screenshot({ path: `${out}/${name}-${size}.png`, fullPage: process.env.FULL !== "0" && !name.startsWith("wizard") && name !== "picker" && name !== "confirm" });
      await context.close();
    }
  }
  await browser.close();
  if (errors.length) { console.error(errors.join("\n")); process.exit(1); }
  console.log("screenshots written to " + out);
})();
