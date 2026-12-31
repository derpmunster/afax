// Makes an A4 PDF of each HTML file that build_manual.py wrote, with Playwright's Chromium. From ÄfÄX's tools/manual/pdf.js.
// Usage: node pdf.js <folder>
const fs = require('fs');
const path = require('path');
const { chromium } = require('playwright');

(async () => {
  const dir = path.resolve(process.argv[2]);
  const names = fs.readdirSync(dir).filter((n) => n.endsWith('.html')).sort();
  if (names.length !== 3) throw new Error(`Three HTML files belong in ${dir}, there are ${names.length}`);
  const browser = await chromium.launch();
  const page = await browser.newPage();
  for (const name of names) {
    await page.goto('file://' + path.join(dir, name));
    await page.emulateMedia({ media: 'print' });
    await page.evaluate(() => document.fonts.ready);
    const title = await page.title();
    await page.pdf({
      path: path.join(dir, name.replace(/html$/, 'pdf')),
      printBackground: true, preferCSSPageSize: true, outline: true, tagged: true,
      displayHeaderFooter: true, headerTemplate: '<span></span>',
      footerTemplate: `<div style="font:7px sans-serif;width:100%;margin:0 16mm;display:flex;justify-content:space-between;color:#75604f"><span>${title}</span><span class="pageNumber"></span></div>`,
    });
    console.log('Wrote ' + name.replace(/html$/, 'pdf'));
  }
  await browser.close();
})().catch((e) => { console.error(e); process.exit(1); });
