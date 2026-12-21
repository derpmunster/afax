// Renders the manual's HTML files to A4 PDFs with Playwright's Chromium.
// Usage: node pdf.js <dir> <version>
const path = require('path');
const { chromium } = require('playwright');

(async () => {
  const [, , dir, version] = process.argv;
  const docs = [
    ['AFAX_Manual', `ÄfÄX User Manual v${version}`],
    ['AFAX_Preset_Reference', `ÄfÄX Factory Preset Reference v${version}`],
    ['AFAX_QuickStart', ''], // one page, no footer
  ];
  const browser = await chromium.launch();
  const page = await browser.newPage();
  for (const [name, label] of docs) {
    await page.goto('file://' + path.resolve(dir, name + '.html'));
    await page.pdf({
      path: path.resolve(dir, name + '.pdf'),
      printBackground: true,
      preferCSSPageSize: true,
      displayHeaderFooter: !!label,
      headerTemplate: '<span></span>',
      footerTemplate: `<div style="font-size:7px;width:100%;text-align:center;color:#888;font-family:sans-serif">${label} · <span class="pageNumber"></span>/<span class="totalPages"></span></div>`,
    });
    console.log('Wrote ' + name + '.pdf');
  }
  await browser.close();
})();
