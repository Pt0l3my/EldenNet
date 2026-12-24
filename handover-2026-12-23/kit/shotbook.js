// Pictures of the Encyclopedia in the browser view. Usage: shotbook.js PORT OUTDIR [SUBJECT]
const { chromium } = require('playwright');
(async () => {
  const [port, out, subject = 'Radahn'] = process.argv.slice(2);
  const b = await chromium.launch();
  const p = await b.newPage({ viewport: { width: 1440, height: 900 }, deviceScaleFactor: 2 });
  p.setDefaultTimeout(6000);
  const say = (n, e) => console.log(n, e.message.slice(0, 160));
  await p.goto(`http://127.0.0.1:${port}/`);
  await p.waitForTimeout(3000);
  await p.getByText('Encyclopedia', { exact: true }).first().click().catch(e => say('nav', e));
  await p.waitForTimeout(2000);
  await p.getByPlaceholder('Find a subject').fill(subject).catch(e => say('find', e));
  await p.waitForTimeout(800);
  await p.getByText(subject, { exact: true }).first().click().catch(e => say('row', e));
  await p.waitForTimeout(1500);
  await p.screenshot({ path: `${out}/open.png` });
  await p.getByPlaceholder('Find a subject').fill('').catch(e => say('clear', e));
  await p.getByText('Show the whole book', { exact: true }).first().click().catch(e => say('switch', e));
  await p.waitForTimeout(1000);
  await p.screenshot({ path: `${out}/asked.png` });
  await p.setViewportSize({ width: 390, height: 844 });
  await p.waitForTimeout(1000);
  await p.screenshot({ path: `${out}/phone.png` });
  await b.close();
})();
