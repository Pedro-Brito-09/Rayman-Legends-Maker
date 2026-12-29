// node mod/test/presence.mjs   checks the Discord status against an imitation Discord. Takes about half a minute, most of it waiting to connect again.
import net from 'node:net'; import path from 'node:path'; import { execFileSync, spawn } from 'node:child_process'; import { fileURLToPath } from 'node:url';
const here = path.dirname(fileURLToPath(import.meta.url)), exe = path.join(here, '../out/presence_test.exe'), pipe = `\\\\.\\pipe\\le-check-${process.pid}-`;
execFileSync(path.join(process.env.LLVM_MINGW ?? 'C:/Tools/llvm-mingw-20261215-ucrt-x86_64', 'bin/i686-w64-mingw32-clang++.exe'), ['-std=c++20', '-O1', '-static', '-DNOMINMAX', path.join(here, 'presence_test.cpp'), ...['presence', 'value'].map((f) => path.join(here, '../src', `${f}.cpp`)), '-o', exe], { stdio: 'inherit' });
const got = [], pongs = []; let hellos = 0, bad = 0, cut = false; const check = (ok, what) => { if (!ok) bad++; console.log(ok ? 'ok ' : 'BAD', what); };
const frame = (op, v) => { const t = Buffer.from(JSON.stringify(v)), h = Buffer.alloc(8); h.writeUInt32LE(op); h.writeUInt32LE(t.length, 4); return Buffer.concat([h, t]); };
const server = net.createServer((s) => {
  let b = Buffer.alloc(0); s.on('error', () => {}); s.on('data', (d) => {
    b = Buffer.concat([b, d]);
    while (b.length >= 8 && b.length >= 8 + b.readUInt32LE(4)) {
      const op = b.readUInt32LE(0), v = JSON.parse(new TextDecoder('utf-8', { fatal: true }).decode(b.subarray(8, 8 + b.readUInt32LE(4)))); b = b.subarray(8 + b.readUInt32LE(4));
      if (op === 0) { hellos++; check(v.v === 1 && v.client_id === '123456789012345678', 'greets with version and app'); const r = frame(1, { cmd: 'DISPATCH', evt: 'READY', data: {} }); s.write(r.subarray(0, 5)); setTimeout(() => { s.write(r.subarray(5)); s.write(frame(3, { n: 7 })); }, 50); }
      else if (op === 4) pongs.push(v); else if (op === 1) { got.push({ at: Date.now(), ...v }); if (!cut && v.args.activity?.details?.startsWith('Playing "Quo')) { cut = true; setTimeout(() => s.destroy(), 1500); } }
    }
  });
}).listen(`${pipe}3`, () => { // Discord is not always number 0
  spawn(exe, [pipe], { stdio: 'inherit' }).on('close', (code) => {
    const seen = got.map((g) => g.args.activity?.details ?? null); console.log(seen.map((s) => s?.slice(0, 40) ?? 'nothing').join(' | '));
    check(code === 0, 'ends well'); check(hellos === 3, `connected 3 times: ${hellos}`); check(pongs.length === 3 && pongs[0].n === 7, 'answers pings');
    check(got.every((g) => g.cmd === 'SET_ACTIVITY' && g.args.pid > 0 && g.nonce), 'well formed'); check(seen[0] === 'In the level editor' && got[0].args.activity.state === 'Building a level' && got[0].args.activity.timestamps.start === 1700000000, 'first state'); check(got.every((g) => !g.args.activity || g.args.activity.created_at === g.args.activity.timestamps.start * 1000), 'says when it began, to win over Rayman Control Panel');
    const quo = got[1]?.args.activity; check(quo?.details.startsWith('Playing "Quo\\te" é? a') && Buffer.byteLength(quo.details) <= 120 && !('state' in quo), 'odd letters, long names'); check(!seen.some((s) => /number/.test(s ?? '')), 'skips what is already over'); check(got[1].at - got[0].at >= 3900, 'not too often');
    check(seen.includes('Playing after a restart of Discord'), 'comes back when Discord does'); check(seen.at(-3) === null && seen.at(-2) === 'Back' && seen.at(-1) === null, 'off, on again, and off at the end');
    server.close(); console.log(`${bad} bad`); process.exit(bad ? 1 : 0);
  });
});
