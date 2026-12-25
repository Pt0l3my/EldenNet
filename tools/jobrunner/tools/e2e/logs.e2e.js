// LLM Jobrunner 1.10 in Chromium: Download logs, and one column a server in a job's Tasks. On the real page, against
// tools/e2e/serve.py's stand-in servers: a jobpack is dropped and run, the button pressed, and the .7z it gives kept in
// SHOTS beside a screenshot. Not part of a release. Needs Node and Playwright (require("playwright")), and Python 3.10
// or newer on PATH.
//   node tools/e2e/logs.e2e.js SHOTS
"use strict";
const { chromium } = require("playwright");
const { spawn } = require("child_process");
const fs = require("fs"), os = require("os"), path = require("path");

const SHOTS = path.resolve(process.argv[2] || fs.mkdtempSync(path.join(os.tmpdir(), "jr-shots-")));
let passed = 0, failed = 0;
function check(what, ok, more) {
  if (ok) passed++; else failed++;
  console.log((ok ? "ok   " : "FAIL ") + what + (ok || more === undefined ? "" : " - " + more));
}

(async () => {
  fs.mkdirSync(SHOTS, { recursive: true });
  const home = fs.mkdtempSync(path.join(os.tmpdir(), "jr-e2e-"));
  const proc = spawn("python3", ["-I", path.join(__dirname, "serve.py"), home], { stdio: ["ignore", "pipe", "inherit"] });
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
    const page = await (await browser.newContext({ viewport: { width: 1440, height: 1500 }, acceptDownloads: true })).newPage();
    const errors = [];
    page.on("pageerror", (e) => errors.push(String(e)));
    page.on("console", (m) => { if (m.type() === "error") errors.push(m.text()); });
    page.on("dialog", (d) => d.accept());
    await page.goto(st.url);
    await page.waitForFunction(() => ST && ST.servers && ST.servers.filter((s) => s.up).length >= 4, null, { timeout: 15000 });
    await page.evaluate((text) => {
      const dt = new DataTransfer();
      dt.items.add(new File([text], "lamps.json"));
      document.getElementById("drop").dispatchEvent(new DragEvent("drop", { dataTransfer: dt, bubbles: true, cancelable: true }));
    }, JSON.stringify({ format: "jobpack/1", name: "lamps", server: "*", items: Array.from({ length: 6 },
      (_, i) => ({ id: "lamp-" + (i + 1), prompt: "Name lantern number " + (i + 1) + ".", repeat: 2 })) }));
    await page.waitForFunction(() => ST.jobs.length === 1, null, { timeout: 8000 });
    await page.getByRole("button", { name: "Start", exact: true }).click();
    await page.waitForFunction(() => ST.jobs[0].state === "done", null, { timeout: 30000 });
    await page.evaluate(() => { const b = document.querySelector('[data-act="tasks"][aria-expanded="false"]'); if (b) b.click(); });
    await page.waitForTimeout(1500);
    const cols = await page.evaluate(() => Array.from(document.querySelectorAll(".tblwrap.grid th")).slice(3).map((x) => x.textContent));
    check("a column for each server, none twice", cols.length > 0 && new Set(cols).size === cols.length && !cols.some((c) => /^server/.test(c)), cols.join(" | "));
    const wait = page.waitForEvent("download", { timeout: 15000 });
    await page.getByRole("button", { name: "Download logs", exact: true }).click();
    const dl = await wait;
    check("the file's name", /^jobrunner-logs_\d{4}-\d\d-\d\d_\d{4}\.7z$/.test(dl.suggestedFilename()), dl.suggestedFilename());
    const to = path.join(SHOTS, "jobrunner-logs.7z");
    await dl.saveAs(to);
    check("a 7z", fs.readFileSync(to).subarray(0, 6).toString("hex") === "377abcaf271c");
    await page.waitForFunction(() => document.getElementById("getLogs").textContent === "Download logs");
    await page.screenshot({ path: path.join(SHOTS, "logs.png") });
    check("no error on the page", errors.length === 0, errors.join(" | "));
  } catch (e) {
    failed++;
    console.log("FAIL " + e);
  } finally {
    await browser.close();
    proc.kill();
    fs.rmSync(home, { recursive: true, force: true });
  }
  console.log(passed + " passed, " + failed + " failed");
  process.exit(failed ? 1 : 0);
})();
