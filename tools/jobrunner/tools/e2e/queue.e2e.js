// LLM Jobrunner in Chromium: the queue (1.9.2), each server going through it on its own (1.13), and the cards' border
// colours (1.11). On the real page, against tools/e2e/serve.py's stand-in servers: jobpacks dropped, Start pressed on
// each, the queue's chips, lines and buttons read, a server done with its part starting on the next job while the others
// still work, the queue holding with a paused job, Start now and Leave the queue. Screenshots go to SHOTS.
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
// n items for each of two servers, and "more" besides for the writer: it has the longer part
const pack = (name, n, more) => JSON.stringify({ format: "jobpack/1", name: name, description: "Invented: " + name + ".",
  items: Array.from({ length: 2 * n + (more || 0) }, (_, i) => ({ id: name + "-" + (i + 1), prompt: "Name lantern number " + (i + 1) + ".",
    server: i % 2 || i >= 2 * n ? "writer" : "scribe" })) });

(async () => {
  fs.mkdirSync(SHOTS, { recursive: true });
  const home = fs.mkdtempSync(path.join(os.tmpdir(), "jr-e2e-"));
  const proc = spawn("python3", ["-I", path.join(__dirname, "serve.py"), home, "0.02"], { stdio: ["ignore", "pipe", "inherit"] });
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
    for (const [name, n, more] of [["lamps", 60, 160], ["mills", 50, 0], ["ferries", 30, 0], ["boats", 2, 0]]) {
      await page.evaluate(([f, text]) => {
        const dt = new DataTransfer();
        dt.items.add(new File([text], f));
        document.getElementById("drop").dispatchEvent(new DragEvent("drop", { dataTransfer: dt, bubbles: true, cancelable: true }));
      }, [name + ".json", pack(name, n, more)]);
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
    check("the next one says when it starts", /^Next: each server starts on it as soon as its part of \u201clamps.*\u201d is done\.$/.test(l1), l1);
    check("the one behind it says what it waits for", /^Number 2 in the queue: each server starts on it as soon as its part of the jobs before it is done\.$/.test(l2), l2);
    const b = await buttons("mills");
    check("a queued card has Leave the queue and no Start", b.includes("Leave the queue") && !b.includes("Start") && !b.includes("Start now"), b.join(" | "));
    check("a running one and a queued one are amber", await border("lamps") === TODO && await border("mills") === TODO);
    check("nothing of a queued job was sent", (await job("mills")).counts.queued === (await job("mills")).total);
    await page.screenshot({ path: path.join(SHOTS, "queue.png") });

    // the scribe has the shorter part of each: it goes on alone
    await until("mills", "running");
    const l = await job("lamps"), m1 = await job("mills");
    check("a server done with its part starts on the next job while the other still works", l.state === "running" && l.counts.queued > 50, JSON.stringify(l.counts));
    check("two cards say running, and the next one has moved up", await chip("lamps") === "running" && await chip("mills") === "running" && await chip("ferries") === "queued 1", await chip("ferries"));
    const l3 = await card("ferries").locator(".turn").innerText();
    check("behind two it names none", l3 === "Next: each server starts on it as soon as its part of the jobs before it is done.", l3);
    check("the card of a job that runs has Pause and Stop", (await buttons("mills")).includes("Pause") && (await buttons("mills")).includes("Stop"));
    await page.screenshot({ path: path.join(SHOTS, "queue-two.png") });

    await press("mills", "Pause"); await until("mills", "paused");
    await page.waitForTimeout(900);
    const held = await card("ferries").locator(".turn").innerText(), hb = await buttons("ferries");
    check("nothing new starts while one is paused, and the card says why", !!(await job("ferries")).queue && /^Number 1 in the queue, which waits: \u201cmills.* is paused\. Resume or Stop that one\.$/.test(held) && !hb.includes("Start now"), held + " " + hb.join(" | "));
    await page.screenshot({ path: path.join(SHOTS, "queue-paused.png") });
    await press("mills", "Resume"); await until("mills", "running");
    check("resumed, it goes on with its own turn", !(await job("mills")).queue && (await job("lamps")).state === "running");
    await press("ferries", "Leave the queue"); await until("ferries", "free");
    check("out of the queue, it is ready again", (await buttons("ferries")).includes("Start") && await chip("ferries") === "ready");

    await press("lamps", "Pause"); await until("lamps", "paused");
    await until("mills", "done");
    await press("ferries", "Start"); await until("ferries", "running");
    check("with nothing else running, Start goes ahead of a paused one", (await job("lamps")).state === "paused");
    await press("boats", "Start");
    await press("lamps", "Resume");
    await until("ferries", "done"); await until("boats", "done"); await until("lamps", "done");
    check("every run of all four went out once", (await page.evaluate(() => ST.jobs.every((j) => j.counts.done === j.total))));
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
