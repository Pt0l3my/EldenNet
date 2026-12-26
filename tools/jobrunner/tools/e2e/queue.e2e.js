// LLM Jobrunner in Chromium: one jobpack at a time (1.9.2), and the cards' border colours (1.11). On the real page, against tools/e2e/serve.py's stand-in
// servers: three jobpacks dropped, Start pressed on each, the queue's chips, lines and buttons read, the queue holding
// with a paused job, Start now, Leave the queue, and the next one starting by itself. Screenshots go to SHOTS.
// Not part of a release. Needs Node and Playwright (require("playwright")), and Python 3.10 or newer on PATH.
//   node tools/e2e/queue.e2e.js SHOTS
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
const pack = (name, n) => JSON.stringify({ format: "jobpack/1", name: name, server: "*", description: "Invented: " + name + ".",
  items: Array.from({ length: n }, (_, i) => ({ id: name + "-" + (i + 1), prompt: "Name lantern number " + (i + 1) + "." })) });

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
    const page = await (await browser.newContext({ viewport: { width: 1440, height: 1500 }, deviceScaleFactor: 1 })).newPage();
    const errors = [];
    page.on("pageerror", (e) => errors.push(String(e)));
    page.on("console", (m) => { if (m.type() === "error") errors.push(m.text()); });
    page.on("dialog", (d) => d.accept());
    await page.goto(st.url);
    await page.waitForFunction(() => ST && ST.servers && ST.servers.filter((s) => s.up).length >= 4, null, { timeout: 15000 });
    for (const [name, n] of [["lamps", 120], ["ferries", 160], ["mills", 3]]) {
      await page.evaluate(([f, text]) => {
        const dt = new DataTransfer();
        dt.items.add(new File([text], f));
        document.getElementById("drop").dispatchEvent(new DragEvent("drop", { dataTransfer: dt, bubbles: true, cancelable: true }));
      }, [name + ".json", pack(name, n)]);
      await page.waitForFunction((f) => ST.jobs.some((j) => j.file === f), name + ".json", { timeout: 8000 });
    }
    const card = (name) => page.locator(".card.job", { has: page.locator(".file", { hasText: name + ".json" }) });
    const press = async (name, label) => { await card(name).getByRole("button", { name: label, exact: true }).click(); };
    const job = (name) => page.evaluate((f) => ST.jobs.find((j) => j.file === f), name + ".json");
    const until = (name, what) => page.waitForFunction(([f, w]) => { const j = ST.jobs.find((x) => x.file === f); return w === "queued" ? !!j.queue : w === "free" ? !j.queue : j.state === w; }, [name + ".json", what], { timeout: 30000 });
    const chip = (name) => card(name).locator(".hd .chip").first().innerText();
    const border = (name) => card(name).evaluate((e) => getComputedStyle(e).borderTopColor + " " + getComputedStyle(e).borderTopWidth);
    const TODO = "rgb(242, 184, 75) 2px", FIN = "rgb(79, 209, 139) 2px", SAVED = "rgb(89, 168, 255) 2px";
    const buttons = (name) => card(name).locator(".acts button").allInnerTexts();

    check("a jobpack not started is amber", await border("mills") === TODO, await border("mills"));
    await press("lamps", "Start"); await until("lamps", "running");
    await press("mills", "Start"); await until("mills", "queued");
    await press("ferries", "Start"); await until("ferries", "queued");
    await page.waitForTimeout(300);
    check("the queue goes by the order pressed", await chip("mills") === "queued 1" && await chip("ferries") === "queued 2", await chip("mills") + ", " + await chip("ferries"));
    const l1 = await card("mills").locator(".turn").innerText(), l2 = await card("ferries").locator(".turn").innerText();
    check("the next one says when it starts", /^Next: it starts by itself as soon as \u201clamps/.test(l1), l1);
    check("the one behind it says what runs now", /^Number 2 in the queue: \u201clamps.* runs now\.$/.test(l2), l2);
    const b = await buttons("mills");
    check("a queued card has Leave the queue and no Start", b.includes("Leave the queue") && !b.includes("Start") && !b.includes("Start now"), b.join(" | "));
    check("a running one and a queued one are amber", await border("lamps") === TODO && await border("mills") === TODO);
    check("nothing of a queued job was sent", (await job("mills")).counts.queued === (await job("mills")).total);
    await page.screenshot({ path: path.join(SHOTS, "queue.png") });

    await press("lamps", "Pause"); await until("lamps", "paused");
    await page.waitForTimeout(700);
    check("the queue holds with the paused one", !!(await job("mills")).queue && /which waits: \u201clamps.* is paused/.test(await card("mills").locator(".turn").innerText()));
    await page.screenshot({ path: path.join(SHOTS, "queue-paused.png") });
    await press("ferries", "Start now"); await until("ferries", "running");
    check("Start now goes ahead of the paused one", (await job("lamps")).state === "paused");
    await press("mills", "Leave the queue"); await until("mills", "free");
    check("out of the queue, it is ready again", (await buttons("mills")).includes("Start") && await chip("mills") === "ready");
    await press("mills", "Start"); await until("mills", "queued");
    await press("lamps", "Resume"); await until("lamps", "queued");
    await until("ferries", "done"); await until("mills", "done");
    const f = await job("ferries"), m = await job("mills");
    check("the next one started by itself as the one before it finished", m.started >= f.ended && m.started - f.ended < 0.5, String(m.started - f.ended));
    await until("lamps", "done");
    check("and the last one after it", (await job("lamps")).ended >= m.ended);
    await page.waitForTimeout(700);
    check("a done one is green", await border("mills") === FIN && await border("lamps") === FIN, await border("mills"));
    const got = page.waitForEvent("download");
    await press("mills", "Download zip"); await got;
    await page.waitForFunction(() => ST.jobs.find((j) => j.file === "mills.json").zipped, null, { timeout: 8000 });
    await page.waitForTimeout(300);
    check("a downloaded one is blue, and says so", await border("mills") === SAVED && (await card("mills").locator(".hd").innerText()).includes("downloaded"), await border("mills"));
    check("its neighbours stay green", await border("lamps") === FIN && await border("ferries") === FIN);
    check("the line above says what the colours mean", (await page.locator("#jobKeys").innerText()).replace(/\s+/g, " ").trim() === "not done yet done done and downloaded", await page.locator("#jobKeys").innerText());
    await page.screenshot({ path: path.join(SHOTS, "borders.png") });
    check("no error in the page", errors.length === 0, errors.join(" / "));
  } finally {
    await browser.close();
    proc.kill();
    fs.rmSync(home, { recursive: true, force: true });
  }
  console.log(passed + " passed, " + failed + " failed; screenshots in " + SHOTS);
  process.exit(failed ? 1 : 0);
})().catch((e) => { console.error(e); process.exit(1); });
