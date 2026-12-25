// LLM Jobrunner in Chromium: a running job's tables follow its newest done task, and Running now keeps the last 2,000
// runs, each with its reply under it (1.12). On the real page, against tools/e2e/serve.py's stand-in servers: a long
// jobpack started, its Tasks and Items tables watched, scrolled by hand and set to follow again; then Running now's
// boxes read, scrolled up, jumped back, and timed when full. Screenshots go to SHOTS.
// Not part of a release. Needs Node and Playwright (require("playwright")), and Python 3.10 or newer on PATH.
//   node tools/e2e/follow.e2e.js SHOTS
"use strict";
const { chromium } = require("playwright");
const { spawn } = require("child_process");
const fs = require("fs"), os = require("os"), path = require("path");

const SHOTS = path.resolve(process.argv[2] || fs.mkdtempSync(path.join(os.tmpdir(), "jr-shots-")));
const T0 = Date.now();
let passed = 0, failed = 0;
function check(what, ok, more) {
  if (ok) passed++; else failed++;
  console.log(((Date.now() - T0) / 1000).toFixed(1).padStart(5) + " s  " + (ok ? "ok   " : "FAIL ") + what + (ok || more === undefined ? "" : " - " + more));
}
const pack = (name, n) => JSON.stringify({ format: "jobpack/1", name: name, server: "*", description: "Invented: " + name + ".",
  items: Array.from({ length: n }, (_, i) => ({ id: name + "-" + (i + 1), prompt: "Name lantern number " + (i + 1) + "." })) });

(async () => {
  fs.mkdirSync(SHOTS, { recursive: true });
  const home = fs.mkdtempSync(path.join(os.tmpdir(), "jr-e2e-"));
  const proc = spawn("python3", ["-I", path.join(__dirname, "serve.py"), home, "0.03"], { stdio: ["ignore", "pipe", "inherit"] });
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
    const page = await (await browser.newContext({ viewport: { width: 1440, height: 1700 }, deviceScaleFactor: 1 })).newPage();
    const errors = [];
    page.on("pageerror", (e) => errors.push(String(e)));
    page.on("console", (m) => { if (m.type() === "error") errors.push(m.text()); });
    page.on("dialog", (d) => d.accept());
    await page.goto(st.url);
    await page.waitForFunction(() => ST && ST.servers && ST.servers.filter((s) => s.up).length >= 4, null, { timeout: 15000 });
    check("Running now says what it is for while nothing has run", /Nothing has run yet/.test(await page.locator("#live").innerText()));
    await page.evaluate(([f, text]) => {
      const dt = new DataTransfer();
      dt.items.add(new File([text], f));
      document.getElementById("drop").dispatchEvent(new DragEvent("drop", { dataTransfer: dt, bubbles: true, cancelable: true }));
    }, ["lamps.json", pack("lamps", 560)]);
    await page.waitForFunction(() => ST.jobs.length === 1, null, { timeout: 8000 });
    const card = page.locator(".card.job").first();
    await card.getByRole("button", { name: "Items", exact: true }).click();
    await card.getByRole("button", { name: "Start", exact: true }).click();
    const id = await page.evaluate(() => ST.jobs[0].id);
    const doneOver = (n) => page.waitForFunction((k) => ST.jobs[0].counts.done > k, n, { timeout: 60000 });
    // where a table stands: is its newest done row in sight, how many rows lie under it in sight, and what it says
    const look = (tid) => page.evaluate((t) => {
      const e = document.getElementById(t), row = e.querySelector("tr.newest"), f = document.getElementById("f-" + t);
      if (!row) return { top: e.scrollTop, row: null, says: f.innerText };
      const a = e.getBoundingClientRect(), b = row.getBoundingClientRect(), head = e.querySelector("th").getBoundingClientRect().height;
      return { top: e.scrollTop, seen: b.top >= a.top + head - 1 && b.bottom <= a.bottom + 1, under: Math.round((a.bottom - b.bottom) / b.height),
        n: +row.querySelector("td").textContent, says: f.hidden ? "" : f.innerText, state: ST.jobs[0].state };
    }, tid);
    // the card is drawn again each second, so the mouse goes to where a box stands, not to the element
    const wheel = async (tid, dy) => {
      const b = await page.evaluate((t) => { const e = document.getElementById(t); e.scrollIntoView({ block: "center" }); const r = e.getBoundingClientRect(); return [r.x + r.width / 2, r.y + r.height / 2]; }, tid);
      await page.mouse.move(b[0], b[1]);
      await page.mouse.wheel(0, dy);
    };
    const press = async (find, hold) => {                     // a press held for a while, by place too
      const b = await page.evaluate((q) => { const e = document.querySelector(q); e.scrollIntoView({ block: "center" }); const r = e.getBoundingClientRect(); return [r.x + r.width / 2, r.y + r.height / 2]; }, find);
      await page.mouse.move(b[0], b[1]);
      await page.mouse.down();
      await page.waitForTimeout(hold);
      await page.mouse.up();
    };
    await doneOver(160);
    for (const [what, tid] of [["the Tasks table", "grid-" + id], ["the Items table", "tbl-" + id]]) {
      const a = await look(tid);
      check(what + " follows the newest done task", a.state === "running" && a.top > 0 && a.seen && a.under === 3 && a.says === "following the newest done task", JSON.stringify(a));
      const n = await page.evaluate(() => ST.jobs[0].counts.done);
      await doneOver(n + 60);
      await page.waitForTimeout(1100);
      const b = await look(tid);
      check(what + " goes on with it", b.state === "running" && b.n > a.n && b.top > a.top && b.seen, JSON.stringify([a, b]));
      await wheel(tid, -900);
      await page.waitForFunction((t) => TFOL[t] === false, tid, { timeout: 5000 });
      await page.waitForTimeout(400);
      const c = await look(tid);
      await page.waitForTimeout(2300);
      const d = await look(tid);
      check(what + " stays where it was scrolled by hand", d.state === "running" && !c.seen && !d.seen && d.top === c.top && d.n > c.n && /^not following: you scrolled/.test(d.says), JSON.stringify([c, d]));
      await page.screenshot({ path: path.join(SHOTS, tid.startsWith("grid") ? "tasks-by-hand.png" : "items-by-hand.png") });
      await press("#f-" + tid + " button", 1300);           // longer than a card stands before it is drawn again
      await page.waitForTimeout(300);
      const e = await look(tid);
      check(what + " follows again at the button", e.state === "running" && e.seen && e.top > d.top && e.says === "following the newest done task", JSON.stringify(e));
    }
    await page.screenshot({ path: path.join(SHOTS, "following.png") });

    const boxes = () => page.evaluate(() => {
      const e = document.getElementById("live"), all = [...e.querySelectorAll(".en")];
      const last = all.filter((x) => x.classList.contains("o-done")).pop();
      return { n: all.length, atEnd: e.scrollHeight - e.scrollTop - e.clientHeight < 24, top: e.scrollTop, lines: last.querySelectorAll(".ln").length,
        first: last.querySelector(".ln").innerText, reply: last.querySelector(".tx").innerText, wrong: all.filter((x) => x.classList.contains("o-done") && (!x.querySelector(".tx").innerText || x.querySelector(".tx.off"))).length };
    });
    const r = await boxes();
    check("a run's box has its figures on one line and its reply under them", r.lines === 2 && /^\[\d\d:\d\d:\d\d\.\d\d\]\s*\u21c4.*\d+ \/ +\d+ tok.*\/ +[\d.-]+ tps.*[\d.]+ sec.*cache 0\/12 0%.*lamps-\d+/.test(r.first.replace(/\n/g, " ")) && r.reply.length > 10, JSON.stringify(r));
    check("every done one keeps its reply", r.n > 100 && r.wrong === 0, JSON.stringify(r));
    check("it follows the newest", r.atEnd);
    await wheel("live", -1500);
    await page.waitForTimeout(300);
    const u1 = await boxes();
    await page.waitForTimeout(1500);
    const u2 = await boxes();
    check("scrolled up, it stays there and says so", !u2.atEnd && Math.abs(u1.top - u2.top) < 2 && u2.n > u1.n && /not following/.test(await page.locator("#liveFollow").innerText()), JSON.stringify([u1, u2]));
    await press("#liveFollow button", 50);
    await page.waitForTimeout(300);
    check("Jump to newest follows again", (await boxes()).atEnd);
    await page.waitForFunction(() => ST.jobs[0].state === "done", null, { timeout: 90000 });
    await page.waitForTimeout(1300);
    const f = await boxes(), total = await page.evaluate(() => ST.jobs[0].total);
    check("the last 2,000 runs are kept", total === 2240 && f.n === 2000 && f.wrong === 0, total + ", " + JSON.stringify(f));
    check("the line under it counts them", /^2,000 runs \(the last 2,000 are kept/.test(await page.locator("#liveCount").innerText()), await page.locator("#liveCount").innerText());
    const cost = await page.evaluate(async () => {
      const t = [];
      for (let i = 0; i < 5; i++) { const a = performance.now(); paintLive({ log: [], first: +Object.keys(RLOG.box)[0], v: RLOG.v, live: {} }); t.push(performance.now() - a); }
      return Math.max.apply(null, t.slice(1));
    });
    check("a full one costs the page little at each look (" + cost.toFixed(1) + " ms)", cost < 40);
    await page.locator("#live .en").last().locator(".jb button").click();
    await page.waitForFunction(() => /lamps/.test(document.getElementById("payTitle").textContent) && document.getElementById("payRes").textContent.includes('"reply"'), null, { timeout: 5000 });
    check("its name opens the run's payloads", (await page.locator("#payReq").innerText()).includes("lantern number"));
    await page.screenshot({ path: path.join(SHOTS, "payload.png") });
    await page.keyboard.press("Escape");
    await page.evaluate(() => document.getElementById("payShade").classList.remove("on"));
    await page.reload();
    await page.waitForFunction(() => document.querySelectorAll("#live .en").length === 2000, null, { timeout: 15000 });
    check("a page opened again shows them all", (await boxes()).atEnd);
    await page.locator("#live").screenshot({ path: path.join(SHOTS, "running-now.png") });
    check("no error in the page", errors.length === 0, errors.join(" / "));
  } finally {
    await browser.close();
    proc.kill();
    fs.rmSync(home, { recursive: true, force: true });
  }
  console.log(passed + " passed, " + failed + " failed; screenshots in " + SHOTS);
  process.exit(failed ? 1 : 0);
})().catch((e) => { console.error(e); process.exit(1); });
