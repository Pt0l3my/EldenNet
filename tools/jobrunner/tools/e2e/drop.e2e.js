// LLM Jobrunner 1.6 in Chromium: jobpacks from a folder and from archives, on the real page, against stand-in servers.
// tools/e2e/serve.py sets the stage up (the tool on a folder of its own, stand-in llama-servers, a folder of invented
// jobs and archives to drop); this drives the page: Choose folder with a folder of jobs (subfolders, a zip inside, a
// broken file, hidden and system files), a zip and a 7z dropped (a drop event carrying Files), a RAR refused, a single
// job file as 1.5.1 took it, the notices and the queued cards, with no error in the page. Screenshots go to SHOTS, at
// deviceScaleFactor 1; with --samples, samples/jobrunner-jobs.png is made again from a stage of its own (at 2).
// Not part of a release. Needs Node and Playwright (require("playwright")), and Python 3.10 or newer on PATH.
//   node tools/e2e/drop.e2e.js SHOTS [--samples]
"use strict";
const { chromium } = require("playwright");
const { spawn } = require("child_process");
const fs = require("fs"), os = require("os"), path = require("path");

const ROOT = path.resolve(__dirname, "..", "..");
const SHOTS = path.resolve(process.argv[2] || fs.mkdtempSync(path.join(os.tmpdir(), "jr-shots-")));
const SAMPLES = process.argv.includes("--samples");
let passed = 0, failed = 0;
function check(what, ok, more) {
  if (ok) passed++; else failed++;
  console.log((ok ? "ok   " : "FAIL ") + what + (ok || more === undefined ? "" : " - " + more));
}

function stage() {
  // the tool and its stand-in servers on a fresh folder of their own: {url, drop, proc, home}
  const home = fs.mkdtempSync(path.join(os.tmpdir(), "jr-e2e-"));
  const proc = spawn("python3", ["-I", path.join(__dirname, "serve.py"), home], { stdio: ["ignore", "pipe", "inherit"] });
  return new Promise((ok, no) => {
    let buf = "";
    proc.stdout.on("data", (d) => {
      buf += d;
      const line = buf.split("\n").find((l) => l.startsWith("STAGE "));
      if (line) ok(Object.assign(JSON.parse(line.slice(6)), { proc, home }));
    });
    proc.on("exit", (c) => no(new Error("serve.py stopped: " + c)));
  });
}

async function open(browser, st, scale, height) {
  const ctx = await browser.newContext({ viewport: { width: 1440, height: height || 900 }, deviceScaleFactor: scale });
  const page = await ctx.newPage();
  const errors = [];
  page.on("pageerror", (e) => errors.push(String(e)));
  page.on("console", (m) => { if (m.type() === "error") errors.push(m.text()); });
  errors.refusals = () => errors.filter((e) => /status of 400 \(Bad Request\)/.test(e)).length;   // a refusal's answer
  errors.others = () => errors.filter((e) => !/status of 400 \(Bad Request\)/.test(e));
  await page.goto(st.url);
  await page.waitForFunction(() => ST && ST.servers && ST.servers.filter((s) => s.up).length >= 4, null, { timeout: 15000 });
  return { ctx, page, errors };
}

async function dropFiles(page, paths) {
  // a drop event carrying Files, as a drag from the desktop gives them
  const list = paths.map((p) => ({ name: path.basename(p), b64: fs.readFileSync(p).toString("base64") }));
  await page.evaluate((files) => {
    const dt = new DataTransfer();
    for (const f of files) {
      const bin = atob(f.b64), u = new Uint8Array(bin.length);
      for (let i = 0; i < bin.length; i++) u[i] = bin.charCodeAt(i);
      dt.items.add(new File([u], f.name));
    }
    const z = document.getElementById("drop");
    z.dispatchEvent(new DragEvent("dragover", { dataTransfer: dt, bubbles: true, cancelable: true }));
    z.dispatchEvent(new DragEvent("drop", { dataTransfer: dt, bubbles: true, cancelable: true }));
  }, list);
}

async function nextNote(page, before) {
  // the newest notice, once one more than before has come
  await page.waitForFunction((n) => document.querySelectorAll("#msgs .msg").length > n, before, { timeout: 20000 });
  return page.$eval("#msgs .msg", (m) => ({ text: m.querySelector("div").textContent, ok: m.classList.contains("ok") }));
}
const notes = (page) => page.$$eval("#msgs .msg", (m) => m.length);
const cards = (page) => page.$$eval("#jobs .card.job .file", (f) => f.map((x) => x.textContent));

async function quit(st, page) {
  await page.evaluate(() => api("/api/quit", {})).catch(() => {});
  await new Promise((ok) => { st.proc.on("exit", ok); setTimeout(ok, 8000); });
  if (st.proc.exitCode === null) st.proc.kill();
  fs.rmSync(st.home, { recursive: true, force: true });
}

async function drops(browser) {
  const st = await stage();
  const { ctx, page, errors } = await open(browser, st, 1);
  const zone = await page.$eval("#drop", (d) => d.textContent.replace(/\s+/g, " "));
  check("the drop zone says what it takes", zone.includes("Drop jobpack files, a folder or an archive here")
    && zone.includes(".json or .jsonl files, a folder, or a zip, 7z or tar archive holding them")
    && zone.includes("nothing runs until you press Start"), zone);
  check("Choose files and Choose folder", (await page.$$("#pick, #pickDir")).length === 2);
  await page.screenshot({ path: path.join(SHOTS, "1-drop-zone.png") });

  // a folder chosen with the new button
  let n = await notes(page);
  await page.setInputFiles("#dir", path.join(st.drop, "lantern-jobs"));
  let t = await nextNote(page, n);
  check("a folder: its job files and its zip's queued, in one notice", t.text.startsWith("lantern-jobs: 5 jobpacks checked and queued. Press Start to run them."), t.text);
  check("a folder: the broken file refused with its reason", /Refused: broken\.json: the file is not JSON/.test(t.text), t.text);
  check("a folder: hidden, system and other files skipped, a hidden folder not looked in", t.text.includes("3 other files skipped."), t.text);
  await page.waitForFunction(() => document.querySelectorAll("#jobs .card.job").length >= 5);
  let c = await cards(page);
  check("a folder: five cards, each by its own file's name", ["lanterns.jobpack.json", "ferries.jsonl", "mill-40.json", "mill-41.json", "mill-42.json"].every((x) => c.includes(x)) && c.length === 5, c.join(", "));
  check("a folder: nothing hidden queued", !c.includes("config.json") && !c.includes(".hidden.json") && !c.includes("mill-43.json"));
  await page.screenshot({ path: path.join(SHOTS, "2-folder.png"), fullPage: true });

  // a zip dropped: Windows separators, an archive inside not opened, a note skipped
  n = await notes(page);
  await dropFiles(page, [path.join(st.drop, "more.zip")]);
  t = await nextNote(page, n);
  check("a zip dropped: its jobs queued", t.text.startsWith("more.zip: 2 jobpacks checked and queued."), t.text);
  check("a zip dropped: the archive inside named, not opened", t.text.includes("Not opened, being an archive inside an archive: inner.zip."), t.text);
  check("a zip dropped: its other file skipped", t.text.includes("1 other file skipped."), t.text);
  await page.waitForFunction(() => document.querySelectorAll("#jobs .card.job").length >= 7);
  c = await cards(page);
  check("a zip dropped: mill-31 and mill-32 (one named with \\), and no mill-33", c.includes("mill-31.json") && c.includes("mill-32.json") && !c.includes("mill-33.json"), c.join(", "));

  // a 7z dropped: thirty files in one solid block
  n = await notes(page);
  await dropFiles(page, [path.join(st.drop, "mills.7z")]);
  t = await nextNote(page, n);
  check("a 7z dropped: 30 jobpacks queued, the notice green", t.text === "mills.7z: 30 jobpacks checked and queued. Press Start to run them." && t.ok, t.text);
  await page.waitForFunction(() => document.querySelectorAll("#jobs .card.job").length >= 37);
  await page.screenshot({ path: path.join(SHOTS, "3-archives.png") });

  // a RAR refused whole, naming what is taken
  n = await notes(page);
  await dropFiles(page, [path.join(st.drop, "old.rar")]);
  t = await nextNote(page, n);
  check("a RAR refused whole, naming the formats taken", t.text.startsWith("old.rar: it is a RAR archive, which LLM Jobrunner does not read. It takes a zip, 7z or tar archive") && !t.ok, t.text);

  // one job file as 1.5.1 took it, then it and the 7z again: seen before
  n = await notes(page);
  await dropFiles(page, [path.join(st.drop, "sample.jobpack.json")]);
  t = await nextNote(page, n);
  check("one job file: 1.5.1's own words", t.text === "sample.jobpack.json: checked and queued. Press Start to run it." && t.ok, t.text);
  n = await notes(page);
  await dropFiles(page, [path.join(st.drop, "sample.jobpack.json"), path.join(st.drop, "mills.7z")]);
  t = await nextNote(page, n);
  check("two at once, both seen before: one notice", t.text === "sample.jobpack.json, mills.7z: 31 seen before: they carry on where they left off.", t.text);
  c = await cards(page);
  check("38 cards, none twice", c.length === 38, String(c.length));

  // a job from the folder runs
  await page.click('#jobs .card.job:has(.file:text-is("lanterns.jobpack.json")) [data-act="start"]');
  await page.waitForFunction(() => ST.jobs.some((j) => j.file === "lanterns.jobpack.json" && j.state === "done"), null, { timeout: 30000 });
  check("a job from the folder runs to its end", true);
  await page.screenshot({ path: path.join(SHOTS, "4-run.png") });
  check("no error in the page; two refusals answered 400 (the broken file, the RAR)", errors.others().length === 0
    && errors.refusals() === 2, errors.join(" | "));
  await quit(st, page);
  await ctx.close();
}

async function sample(browser) {
  // samples/jobrunner-jobs.png, 2880 by 3280 as before: the Jobs tab after a folder was chosen and one of its jobs and
  // the sample ran, the cards folded
  const st = await stage();
  const { ctx, page, errors } = await open(browser, st, 2, 1640);
  const n = await notes(page);
  await page.setInputFiles("#dir", path.join(st.drop, "lantern-jobs"));
  await nextNote(page, n);
  await dropFiles(page, [path.join(st.drop, "sample.jobpack.json")]);
  await page.waitForFunction(() => ST.jobs.length >= 6);
  for (const f of ["lanterns.jobpack.json", "sample.jobpack.json"]) {
    await page.click('#jobs .card.job:has(.file:text-is("' + f + '")) [data-act="start"]');
    await page.waitForFunction((x) => ST.jobs.some((j) => j.file === x && j.state === "done"), f, { timeout: 30000 });
  }
  await page.waitForTimeout(7000);                    // the green notice of the sample goes; the folder's stays
  await page.click("#foldAll");
  await page.waitForTimeout(500);
  await page.evaluate(() => window.scrollTo(0, 0));
  await page.screenshot({ path: path.join(ROOT, "samples", "jobrunner-jobs.png") });
  check("samples/jobrunner-jobs.png made, with no error in the page", errors.others().length === 0, errors.join(" | "));
  await quit(st, page);
  await ctx.close();
}

(async () => {
  fs.mkdirSync(SHOTS, { recursive: true });
  const browser = await chromium.launch();
  try {
    await drops(browser);
    if (SAMPLES) await sample(browser);
  } catch (e) {
    check("the run itself", false, e.stack || String(e));
  } finally {
    await browser.close();
  }
  console.log(passed + " passed, " + failed + " failed; screenshots in " + SHOTS);
  process.exit(failed ? 1 : 0);
})();
