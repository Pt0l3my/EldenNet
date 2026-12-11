// Renders the deciding box's frames: one row whose dots count up in place, then the listener's name.
const { chromium } = require("playwright");
const path = require("path");
(async () => {
  const dir = __dirname;
  const browser = await chromium.launch();
  const page = await browser.newPage({ viewport: { width: 1920, height: 1080 }, deviceScaleFactor: 1 });
  const frames = [["dots=0", 0], ["dots=1", 1], ["dots=2", 2], ["dots=3", 3], ["dots=4", 4], ["pick=Mirel the Weaver", 5]];
  for (const [q, n] of frames) {
    await page.goto("file://" + path.join(dir, "mock", "mock.html") + "?v=deciding&" + q);
    await page.evaluate(() => document.fonts.ready);
    await page.waitForTimeout(150);
    await page.screenshot({ path: path.join(dir, "out", `anim-${n}.png`), clip: { x: 470, y: 760, width: 980, height: 320 } });
  }
  await browser.close();
})();
