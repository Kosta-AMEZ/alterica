// Smoke test: launches the built game in a hidden Electron window, reports script errors,
// optionally runs JS in the page, and saves a screenshot.  Usage:
//   electron tools/smoke.js [screenshot.png] [seconds] [js-to-run-after-load]
const { app, BrowserWindow } = require('electron');
const path = require('path');
const fs = require('fs');
const [shot = 'smoke.png', secs = '8', js = ''] = process.argv.slice(2).filter(a => !a.startsWith('--') && !a.endsWith('smoke.js') && a !== '.');
app.whenReady().then(async () => {
  const win = new BrowserWindow({ width: 1600, height: 900, show: false, webPreferences: { backgroundThrottling: false } });
  const errors = [];
  win.webContents.on('console-message', (e, level, msg, line, src) => { if (level >= 2) errors.push(`${msg} (${path.basename(src || '')}:${line})`); else console.log('[page]', msg); });
  await win.loadFile(path.join(__dirname, '..', 'app', 'index.html'));
  await new Promise(r => setTimeout(r, 3000));
  if (js) { try { console.log('[eval]', JSON.stringify(await win.webContents.executeJavaScript(js))); } catch (e) { errors.push('eval: ' + e.message); } }
  await new Promise(r => setTimeout(r, +secs * 1000));
  fs.writeFileSync(shot, (await win.webContents.capturePage()).toPNG());
  console.log(errors.length ? 'ERRORS:\n' + errors.join('\n') : 'No errors');
  app.exit(errors.length ? 1 : 0);
});
