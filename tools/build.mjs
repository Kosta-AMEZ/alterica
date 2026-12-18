// Assembles the game from src/ into app/, which Electron loads.
// The game scripts are concatenated in the order listed in tools/order.json so they
// share one script scope, exactly as they did in the original single-file version.
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const r = (...p) => path.join(root, ...p);
const out = r('app');

fs.rmSync(out, { recursive: true, force: true });
fs.mkdirSync(r('app', 'fonts'), { recursive: true });
fs.mkdirSync(r('app', 'music'), { recursive: true });

// scripts
const order = JSON.parse(fs.readFileSync(r('tools', 'order.json'), 'utf8'));
const parts = [r('src', 'data', 'mapdata.js'), r('src', 'data', 'idpng.js'), ...order.map(n => r('src', 'js', n))];
fs.writeFileSync(r('app', 'game.js'), parts.map(p => fs.readFileSync(p, 'utf8')).join(''));

// page and styles
const body = fs.readFileSync(r('src', 'body.html'), 'utf8');
const page = fs.readFileSync(r('src', 'index.template.html'), 'utf8').replace('<!--BODY-->', body);
fs.writeFileSync(r('app', 'index.html'), page);
fs.copyFileSync(r('src', 'css', 'style.css'), r('app', 'style.css'));

// fonts, bundled so the game works offline
const FONTS = [
  ['unifrakturmaguntia', 'UnifrakturMaguntia', [[400, 'normal']]],
  ['cinzel', 'Cinzel', [[500, 'normal'], [600, 'normal'], [700, 'normal']]],
  ['im-fell-english-sc', 'IM Fell English SC', [[400, 'normal']]],
  ['old-standard-tt', 'Old Standard TT', [[400, 'normal'], [700, 'normal'], [400, 'italic']]],
];
let css = '';
for (const [pkg, family, styles] of FONTS) {
  const dir = r('node_modules', '@fontsource', pkg, 'files');
  for (const [w, s] of styles) {
    for (const subset of ['latin', 'latin-ext']) {
      const f = `${pkg}-${subset}-${w}-${s}.woff2`;
      if (!fs.existsSync(path.join(dir, f))) continue;
      fs.copyFileSync(path.join(dir, f), r('app', 'fonts', f));
      css += `@font-face{font-family:'${family}';font-style:${s};font-weight:${w};font-display:swap;src:url(${f}) format('woff2')}\n`;
    }
  }
}
fs.writeFileSync(r('app', 'fonts', 'fonts.css'), css);

// music
for (const f of fs.readdirSync(r('assets', 'music'))) fs.copyFileSync(r('assets', 'music', f), r('app', 'music', f));

console.log('Built app/ (' + order.length + ' script files)');
