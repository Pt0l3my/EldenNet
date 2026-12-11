// Renders the ten mock-ups of mock/mock.html at 1920 x 1080 into out/, and a 1:1 crop of each box.
const { chromium } = require("playwright");
const path = require("path");

(async () => {
  const dir = __dirname;
  const browser = await chromium.launch();
  const page = await browser.newPage({ viewport: { width: 1920, height: 1080 }, deviceScaleFactor: 1 });
  for (const v of ["open", "complete", "scrolled", "reply", "settings", "drag", "reset", "deciding", "near", "steps"]) {
    await page.goto("file://" + path.join(dir, "mock", "mock.html") + "?v=" + v);
    await page.evaluate(() => document.fonts.ready);
    await page.waitForTimeout(200);
    await page.screenshot({ path: path.join(dir, "out", `mock-${v}.png`) });
    await page.screenshot({ path: path.join(dir, "out", `mock-${v}-crop.png`),
                            clip: v === "steps" ? { x: 470, y: 330, width: 980, height: 300 } : v === "drag" ? { x: 0, y: 420, width: 980, height: 540 } : v === "reset" ? { x: 940, y: 300, width: 980, height: 540 } : { x: 470, y: 540, width: 980, height: 540 } });
    console.log("rendered", v);
  }
  await browser.close();
})();
