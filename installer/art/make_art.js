// Draws the icon and the installers' pictures from the plugin's own colours and typeface.
// Usage: node make_art.js   (needs Playwright; then: python3 make_icons.py)
// Writes PNG files into ./out. The committed copies are the ones the build uses.
const fs = require('fs');
const path = require('path');
const { chromium } = require('playwright');

const root = path.resolve(__dirname, '../..');
const out = path.join(__dirname, 'out');
fs.mkdirSync(out, { recursive: true });
const font = fs.readFileSync(path.join(root, 'assets/fonts/IBMPlexSansCondensed-SemiBold.ttf')).toString('base64');

// Plate, header and signal colour of each effect, straight from the registry.
const registry = fs.readFileSync(path.join(root, 'src/effects/EffectRegistry.cpp'), 'utf8');
const effects = [...registry.matchAll(/^\s*\{ EffectId::\w+,.*\{ (0xff[^}]*) \} \},?$/gm)].map(m => {
  const c = m[1].split(',').map(x => '#' + x.trim().slice(4));
  return { plate: c[0], header: c[1], signal: c[4] };
});
if (effects.length < 23) throw new Error('found only ' + effects.length + ' effects in the registry');

const plate = '#392a52', dark = '#110b1a', ink = '#f5f0e6', signal = '#ffb84d'; // Peikko's plate
const style = `<style>@font-face{font-family:Plex;src:url(data:font/ttf;base64,${font})}*{margin:0}body{background:transparent}text{font-family:Plex}</style>`;

// The letter Ä as a face on the plate: the dots are lamps in the signal colour.
const mark = (x, y, s) => `<g transform="translate(${x} ${y}) scale(${s / 100})">
  <text x="50" y="86" font-size="86" text-anchor="middle" fill="${ink}">A</text>
  <circle cx="36" cy="16.5" r="7.6" fill="${signal}"/><circle cx="64" cy="16.5" r="7.6" fill="${signal}"/></g>`;

const icon = (size, inset, radius) => {
  const s = 100 - 2 * inset;
  return `<svg xmlns="http://www.w3.org/2000/svg" width="${size}" height="${size}" viewBox="0 0 100 100">
    <rect x="${inset}" y="${inset}" width="${s}" height="${s}" rx="${radius}" fill="${plate}"/>
    ${mark(inset + s * 0.03, inset + s * 0.02, s * 0.94)}</svg>`;
};

// Twenty-three faceplates in a rack: header strip, plate, one lamp each.
const rack = (x, y, w, h) => {
  const gap = h * 0.007, unit = (h - gap * (effects.length - 1)) / effects.length;
  return effects.map((e, k) => {
    const top = y + k * (unit + gap);
    return `<rect x="${x}" y="${top}" width="${w}" height="${unit}" fill="${e.plate}"/>
      <rect x="${x}" y="${top}" width="${w * 0.26}" height="${unit}" fill="${e.header}"/>
      <circle cx="${x + w - unit * 0.6}" cy="${top + unit / 2}" r="${unit * 0.18}" fill="${e.signal}"/>`;
  }).join('');
};

const pictures = {
  'icon-mac': [1024, 1024, icon(1024, 9.8, 18)],
  'icon-win': [1024, 1024, icon(1024, 0, 10)],
  'wizard': [656, 1256, `<svg xmlns="http://www.w3.org/2000/svg" width="656" height="1256">
    <rect width="656" height="1256" fill="${dark}"/>
    <text x="56" y="196" font-size="184" fill="${ink}">ÄfÄX</text>
    ${rack(56, 268, 544, 932)}</svg>`],
  'mac-background': [1240, 836, `<svg xmlns="http://www.w3.org/2000/svg" width="1240" height="836">
    ${rack(44, 470, 250, 326)}</svg>`],
};

(async () => {
  const browser = await chromium.launch();
  for (const [name, [w, h, svg]] of Object.entries(pictures)) {
    const page = await browser.newPage({ viewport: { width: w, height: h } });
    await page.setContent(style + svg);
    await page.evaluate(() => document.fonts.load('20px Plex').then(() => document.fonts.ready));
    await page.screenshot({ path: path.join(out, name + '.png'), omitBackground: true });
    await page.close();
  }
  await browser.close();
})();
