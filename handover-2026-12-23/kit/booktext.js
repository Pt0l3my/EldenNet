const { chromium } = require('playwright');
(async () => {
  const [port, ...subjects] = process.argv.slice(2);
  const b = await chromium.launch();
  const p = await b.newPage({ viewport: { width: 1440, height: 900 } });
  p.setDefaultTimeout(5000);
  await p.goto(`http://127.0.0.1:${port}/`);
  await p.waitForTimeout(2000);
  await p.getByText('Encyclopedia', { exact: true }).first().click();
  await p.waitForTimeout(1500);
  for (const s of subjects) {
    await p.getByPlaceholder('Find a subject').fill(s);
    await p.waitForTimeout(400);
    await p.getByText(s, { exact: true }).first().click().catch(e => console.log(s, 'not listed'));
    await p.waitForTimeout(900);
    const links = await p.locator('main a').allInnerTexts();
    console.log(s, '|', links.join('; '));
  }
  await b.close();
})();
