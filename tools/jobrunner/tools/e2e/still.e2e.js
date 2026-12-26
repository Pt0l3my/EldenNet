// LLM Jobrunner in Chromium: the page stays where it is while jobs run (1.12.1). With Running now full, each new run
// drops the oldest; the browser took that for a change above what is read and moved the page up. On the real page,
// against tools/e2e/serve.py's stand-in servers: Running now filled, then the page looked at over some seconds with the
// log's box half out of sight, wholly in sight and out of sight, following and scrolled up; and the server cards' names
// watched, whose height a request once changed.
// Not part of a release. Needs Node and Playwright (require("playwright")), and Python 3.10 or newer on PATH.
//   node tools/e2e/still.e2e.js
"use strict";
const { chromium } = require("playwright");
const { spawn } = require("child_process");
const fs = require("fs"), os = require("os"), path = require("path");

const T0 = Date.now();
let passed = 0, failed = 0;
function check(what, ok, more) {
  if (ok) passed++; else failed++;
  console.log(((Date.now() - T0) / 1000).toFixed(1).padStart(5) + " s  " + (ok ? "ok   " : "FAIL ") + what + (ok || more === undefined ? "" : " - " + more));
}
const pack = (name, n) => JSON.stringify({ format: "jobpack/1", name: name, server: "*", description: "Invented: " + name + ".",
  items: Array.from({ length: n }, (_, i) => ({ id: name + "-" + (i + 1), prompt: "Name lantern number " + (i + 1) + "." })) });

(async () => {
  const home = fs.mkdtempSync(path.join(os.tmpdir(), "jr-still-"));
  const proc = spawn("python3", ["-I", path.join(__dirname, "serve.py"), home, "0.01"], { stdio: ["ignore", "pipe", "inherit"] });
  const st = await new Promise((ok, no) => {
    let buf = "";
    proc.stdout.on("data", (d) => {
      buf += d;
      const line = buf.split("\n").find((l) => l.startsWith("STAGE "));
      if (line) ok(JSON.parse(line.slice(6)));
    });
    proc.on("exit", (c) => no(new Error("serve.py stopped: " + c)));
  });
  const browser = await chromium.launch();
  try {
    const page = await (await browser.newContext({ viewport: { width: 1440, height: 1000 } })).newPage();
    const errors = [];
    page.on("pageerror", (e) => errors.push(String(e)));
    page.on("console", (m) => { if (m.type() === "error") errors.push(m.text()); });
    await page.goto(st.url);
    await page.waitForFunction(() => ST && ST.servers && ST.servers.filter((s) => s.up).length >= 4, null, { timeout: 15000 });
    await page.evaluate(([f, text]) => {
      const dt = new DataTransfer();
      dt.items.add(new File([text], f));
      document.getElementById("drop").dispatchEvent(new DragEvent("drop", { dataTransfer: dt, bubbles: true, cancelable: true }));
    }, ["lamps.json", pack("lamps", 1000)]);
    await page.waitForFunction(() => ST.jobs.length === 1, null, { timeout: 8000 });
    await page.locator(".card.job").first().getByRole("button", { name: "Start", exact: true }).click();
    await page.waitForFunction(() => ST.jobs[0].counts.done > 40, null, { timeout: 30000 });
    const names = await page.evaluate(() => ["idle", "running a job"].map((w) => {   // each card's name row with either word
      document.querySelectorAll(".srv .nm .st").forEach((e) => { e.textContent = w; });
      return [...document.querySelectorAll(".srv .nm")].map((e) => Math.round(e.getBoundingClientRect().height)).join(" ");
    }));
    check("a server card is as high idle as at work", names[0] === names[1], names.join(" / "));
    await page.waitForFunction(() => document.querySelectorAll("#live .en").length >= 2000, null, { timeout: 110000 });
    const look = () => page.evaluate(() => {
      const e = document.getElementById("live"), all = [...e.querySelectorAll(".en")], top = e.getBoundingClientRect().top;
      const first = all.find((x) => x.getBoundingClientRect().bottom > top + 1);
      return { page: Math.round(scrollY), log: Math.round(top), first: first.innerText.slice(0, 60), n: all.length, done: ST.jobs[0].counts.done, state: ST.jobs[0].state, count: document.getElementById("liveCount").textContent };
    });
    const still = async (what, dy) => {                       // dy: how far the log's top lies above the window's
      await page.evaluate((d) => { const r = document.getElementById("live").getBoundingClientRect(); scrollTo(0, scrollY + (d === null ? r.bottom + 60 : r.top + d)); }, dy);
      await page.waitForTimeout(200);
      const out = [await look()];
      for (let i = 0; i < 8; i++) { await page.waitForTimeout(280); out.push(await look()); }
      const a = out[0], z = out[out.length - 1];
      check("the page stays: " + what, z.state === "running" && z.done > a.done + 20 && out.every((o) => Math.abs(o.log - a.log) < 2), JSON.stringify(out.map((o) => [o.page, o.log])));
      return [a, z];
    };
    await still("following, the log half out of sight", 230);
    await still("following, the log wholly in sight", -40);
    await still("following, the log out of sight", null);
    await page.evaluate(() => { document.getElementById("live").scrollTop -= 9000; });
    await page.waitForTimeout(300);
    let [a, z] = await still("reading further up, the log half out of sight", 230);
    check("what is read stays in its place", a.first === z.first && z.n > a.n, JSON.stringify([a, z]));
    await page.evaluate(() => { document.getElementById("live").scrollTop = 0; });
    [a, z] = await still("reading at the log's very top", -40);
    check("the oldest ones in sight stay too", a.first === z.first && z.n > a.n, JSON.stringify([a, z]));
    check("the line under it says so", /^2,\d{3} runs \(the last 2,000 are kept.*older ones stay here until you jump/.test(z.count), z.count);
    await page.locator("#live .en").first().locator(".jb button").click();
    await page.waitForFunction(() => /no longer among the last 2,000/.test(document.body.innerText), null, { timeout: 5000 });
    check("a click on one the tool no longer keeps says where it is", true);
    await page.locator("#liveFollow button").click();
    await page.waitForTimeout(1300);
    z = await look();
    check("Jump to newest lets the older ones go", z.n === 2000, JSON.stringify(z));
    check("no error in the page", errors.filter((e) => !/status of 4/.test(e)).length === 0, errors.join(" / "));
  } finally {
    await browser.close();
    proc.kill();
    fs.rmSync(home, { recursive: true, force: true });
  }
  console.log(passed + " passed, " + failed + " failed");
  process.exit(failed ? 1 : 0);
})().catch((e) => { console.error(e); process.exit(1); });
