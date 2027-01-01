// node mod/test/run.mjs   checks the converter against the player's own archive: every palette thing, then all 5,573 things, all in parallel parts. `first` leaves out the last ones.
import { execFileSync, spawn } from 'node:child_process';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
const here = path.dirname(fileURLToPath(import.meta.url)), src = (f) => path.join(here, '../src', f), at = (f) => path.join(here, '../..', f).replaceAll('\\', '/');
const CXX = path.join(process.env.LLVM_MINGW ?? 'C:/Tools/llvm-mingw-20261215-ucrt-x86_64', 'bin/i686-w64-mingw32-clang++.exe'), GAME = process.env.RAYMAN_LEGENDS ?? 'C:/Program Files (x86)/Steam/steamapps/common/Rayman Legends';
const exe = path.join(here, '../out/cook_test.exe');
execFileSync(CXX, ['-std=c++20', '-O2', '-static', '-municode', '-DREAD_TEST', '-DNOMINMAX', `-DLAYOUT_FILE="${at('src/scene/schema.json')}"`, `-DWORDS_FILE="${at('mod/src/words.json')}"`, `-DCATALOG_FILE="${at('mod/catalog.tsv')}"`, `-DBOXES_FILE="${at('mod/boxes.tsv')}"`, `-DPARTS_FILE="${at('assets/tool/parts.json')}"`, path.join(here, 'cook_test.cpp'), ...['value', 'scene', 'source', 'archive', 'pack', 'mend', 'catalog', 'level', 'motion', 'cook', 'rescue'].map((f) => src(`${f}.cpp`)), '-o', exe], { stdio: 'inherit' });
const run = (...a) => new Promise((ok) => spawn(exe, [GAME, ...a], { stdio: 'inherit' }).on('close', ok));
const first = [run(), run('changes'), ...[0, 1, 2].map((p) => run('named', String(p)))];
const codes = await Promise.all([...first, ...(process.argv[2] === "first" ? [] : [0, 1, 2, 3].map((p) => run('all', String(p))))]);
process.exit(codes.some(Boolean) ? 1 : 0);
