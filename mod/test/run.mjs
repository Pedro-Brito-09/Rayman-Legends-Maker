// node mod/test/run.mjs   checks the converter against the player's own archive: every palette thing, then all 5,573 things in 4 parallel parts.
import { execFileSync, spawn } from 'node:child_process';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
const here = path.dirname(fileURLToPath(import.meta.url)), src = (f) => path.join(here, '../src', f), at = (f) => path.join(here, '../..', f).replaceAll('\\', '/');
const CXX = path.join(process.env.LLVM_MINGW ?? 'C:/Tools/llvm-mingw-20261215-ucrt-x86_64', 'bin/i686-w64-mingw32-clang++.exe'), GAME = process.env.RAYMAN_LEGENDS ?? 'C:/Program Files (x86)/Steam/steamapps/common/Rayman Legends';
const exe = path.join(here, '../out/cook_test.exe');
execFileSync(CXX, ['-std=c++20', '-O2', '-static', '-municode', '-DNOMINMAX', `-DLAYOUT_FILE="${at('src/scene/schema.json')}"`, `-DCATALOG_FILE="${at('mod/catalog.tsv')}"`, `-DBOXES_FILE="${at('mod/boxes.tsv')}"`, path.join(here, 'cook_test.cpp'), ...['value', 'scene', 'archive', 'catalog', 'level', 'motion', 'cook'].map((f) => src(`${f}.cpp`)), '-o', exe], { stdio: 'inherit' });
const run = (...a) => new Promise((ok) => spawn(exe, [GAME, ...a], { stdio: 'inherit' }).on('close', ok));
if (process.argv[2] === "first") process.exit(await run());
const codes = await Promise.all([run(), ...[0, 1, 2, 3].map((p) => run('all', String(p)))]);
process.exit(codes.some(Boolean) ? 1 : 0);
