// The simulator page: the Omega preview kernel in mGBA (WebAssembly), with
// the GBA's buttons on screen and on the keyboard.
//   tools/build.sh omega sim && node sim/web/serve.mjs   → http://localhost:8765
// mGBA's WebAssembly build runs threads, so the page must be cross-origin
// isolated: this server sends the two headers that needs. The first run
// fetches the mGBA package (@thenick775/mgba-wasm, MPL 2.0) into sim/web/vendor.
import { createServer } from 'node:http';
import { readFile, stat } from 'node:fs/promises';
import { existsSync, mkdirSync, readdirSync, renameSync } from 'node:fs';
import { execSync } from 'node:child_process';
import { gzipSync } from 'node:zlib';
import { join, extname, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const HERE = dirname(fileURLToPath(import.meta.url));
const ROOT = join(HERE, '..', '..');
const VENDOR = join(HERE, 'vendor');
const PORT = Number(process.env.PORT || 8765);
const ROM = process.env.ROM || join(ROOT, 'out', 'omega-preview.gba');

if (!existsSync(join(VENDOR, 'mgba.wasm'))) {
  mkdirSync(VENDOR, { recursive: true });
  execSync('npm pack @thenick775/mgba-wasm@2.7.1 --silent', { cwd: VENDOR });
  const tgz = readdirSync(VENDOR).find(f => f.endsWith('.tgz'));
  execSync(`tar xzf ${tgz} && rm ${tgz}`, { cwd: VENDOR });
  for (const f of readdirSync(join(VENDOR, 'package', 'dist'))) renameSync(join(VENDOR, 'package', 'dist', f), join(VENDOR, f));
  execSync('rm -rf package', { cwd: VENDOR });
}

const TYPES = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm', '.data': 'application/octet-stream',
  '.gba': 'application/octet-stream', '.ttf': 'font/ttf', '.png': 'image/png' };

createServer(async (req, res) => {
  const path = decodeURIComponent(new URL(req.url, 'http://x').pathname);
  let file;
  if (path === '/' || path === '/index.html') file = join(HERE, 'index.html');
  else if (path === '/omega.gba') file = ROM;
  else if (path.startsWith('/vendor/') && !path.includes('..')) file = join(HERE, path);
  else if (path.startsWith('/fonts/') && !path.includes('..')) file = join(ROOT, 'assets', path);
  const head = { 'Cross-Origin-Opener-Policy': 'same-origin', 'Cross-Origin-Embedder-Policy': 'require-corp',
    'Cross-Origin-Resource-Policy': 'same-origin', 'Cache-Control': 'no-store' };
  try {
    if (!file) throw 0;
    await stat(file);
    let body = await readFile(file);
    // the preview kernel is mostly padding: a tenth of the size over a slow link
    if (/\bgzip\b/.test(req.headers['accept-encoding'] || '')) { body = gzipSync(body); head['Content-Encoding'] = 'gzip'; }
    res.writeHead(200, { ...head, 'Content-Type': TYPES[extname(file)] || 'application/octet-stream' });
    res.end(body);
  } catch {
    res.writeHead(404, head);
    res.end(path === '/omega.gba' ? 'No preview kernel: run tools/build.sh omega sim first.' : 'Not found');
  }
}).listen(PORT, () => console.log(`Omega simulator: http://localhost:${PORT}`));
