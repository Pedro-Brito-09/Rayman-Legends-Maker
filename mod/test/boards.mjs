// node mod/test/boards.mjs   checks that the page of a level never shows the times of another one. Uses an imitation server.
import http from 'node:http'; import os from 'node:os'; import fs from 'node:fs'; import path from 'node:path'; import { execFile } from 'node:child_process'; import { fileURLToPath } from 'node:url';
const here = path.dirname(fileURLToPath(import.meta.url)), dir = fs.mkdtempSync(path.join(os.tmpdir(), 'le-boards-')), slow = new Set(); let asked = 0;
const server = http.createServer((q, r) => {
  const id = q.url.match(/^\/levels\/(\w+)\/times/)?.[1], say = (v) => { r.setHeader('content-type', 'application/json'); r.end(JSON.stringify(v)); };
  if (!id) return say({ levels: [], pages: 1, page: 0, accounts: true, categories: true, ghosts: true }); asked++;
  setTimeout(() => say({ count: 1, times: [{ name: `times-of-${id}`, time: 5, rev: 1, who: 'aaaaaaaaaa' }], all: [], lums: [] }), id === '3' ? 700 : 20); // level 3 answers late
}).listen(0, '127.0.0.1', () => {
  const script = ['full', 'key 27', 'clear', 'sizes', `server http://127.0.0.1:${server.address().port} 0123456789abcdef0123456789abcdef`, 'visit 1', 'wait', 'board', 'left 2', 'board', 'wait', 'board', 'visit 1', 'late 2', 'wait', 'board', 'visit 3', 'visit 1', 'wait', 'wait', 'board', 'left 1', 'wait', 'board'].join('\n'), file = path.join(dir, 'script.txt'); fs.writeFileSync(file, script);
  execFile(process.execPath, [path.join(here, 'panels.mjs'), file, dir, dir], { maxBuffer: 1 << 24 }, (e, out, err) => {
    const got = out.split(/\r?\n/).filter((l) => /^page \S+ shows/.test(l)), want = ['page 1 shows times-of-1', 'page 2 shows nothing', 'page 2 shows times-of-2', 'page 1 shows times-of-1', 'page 1 shows times-of-1', 'page 1 shows times-of-1'], why = ['a page opened from the list', 'left a level played from the list: not the times of the one before', 'its own times come', 'another level is finished late', 'the answer for the page before comes late', 'left the same level again'];
    let bad = 0; want.forEach((w, k) => { const ok = got[k] === w; if (!ok) bad++; console.log(ok ? 'ok ' : 'BAD', why[k], ok ? '' : `(${got[k]})`); }); if (got.length !== want.length) { bad++; console.log(e?.message?.slice(0, 600), err.slice(0, 1500), out.slice(-800)); }
    const sizes = out.split(/\r?\n/).filter((l) => l.startsWith('sizes: ')), dragged = sizes.length === 1 && /^sizes: [1-9]\d+ corners/.test(sizes[0]); if (!dragged) bad++; console.log(dragged ? 'ok ' : 'BAD', 'triggers follow the corner that is dragged', dragged ? '' : sizes.slice(0, 5).join(' / '));
    server.close(); fs.rmSync(dir, { recursive: true }); console.log(`${asked} requests, ${bad} bad`); process.exit(bad ? 1 : 0);
  });
});
