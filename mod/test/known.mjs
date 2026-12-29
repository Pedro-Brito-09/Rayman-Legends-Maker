// node mod/test/known.mjs   checks that the game is recognised with other mods in its exe, and that known.inc has every address of bridge.cpp.
import { execFileSync, spawnSync } from 'node:child_process'; import fs from 'node:fs'; import path from 'node:path'; import { fileURLToPath } from 'node:url';
const here = path.dirname(fileURLToPath(import.meta.url)), inc = path.join(here, '../src/known.inc'), before = fs.readFileSync(inc, 'utf8'), { used } = await import('../known.mjs');
if (fs.readFileSync(inc, 'utf8') !== before) console.log('known.inc was out of date and is new now: build the mod again');
fs.writeFileSync(path.join(here, '../out/used.inc'), used().map((n) => `0x${n.toString(16)},`).join('\n'));
const { shuffled, write } = await import('../find.mjs'); write();
const exe = path.join(here, '../out/known_test.exe'), CXX = path.join(process.env.LLVM_MINGW ?? 'C:/Tools/llvm-mingw-20261215-ucrt-x86_64', 'bin/i686-w64-mingw32-clang++.exe');
execFileSync(CXX, ['-std=c++20', '-O2', '-static', '-DNOMINMAX', path.join(here, 'known_test.cpp'), path.join(here, '../src/known.cpp'), '-o', exe], { stdio: 'inherit' });
// Copies as another build might be. Each place must be found where it went.
const out = path.join(here, '../out'), game = `${process.env.RAYMAN_LEGENDS ?? 'C:/Program Files (x86)/Steam/steamapps/common/Rayman Legends'}/Rayman Legends.exe`, truth = [];
for (let k = 0; k < 10; k++) { const s = shuffled(game, 77 + k * 1013); fs.writeFileSync(path.join(out, `other${k}.bin`), s.image); fs.writeFileSync(path.join(out, `other${k}.fix`), Buffer.from(Uint32Array.from(s.names).buffer)); truth.push([k, ...used().map(s.map)].join(' ')); }
fs.writeFileSync(path.join(out, 'others.txt'), truth.join('\n'));
process.exitCode = (spawnSync(exe, [`${process.env.RAYMAN_LEGENDS ?? 'C:/Program Files (x86)/Steam/steamapps/common/Rayman Legends'}/Rayman Legends.exe`], { stdio: 'inherit', cwd: out }).status);
for (let k = 0; k < 10; k++) for (const e of ['bin', 'fix']) fs.rmSync(path.join(out, `other${k}.${e}`));
