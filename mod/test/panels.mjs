// node mod/test/panels.mjs <script> <folder>   draws the editor's panels without the game and saves pictures of them. The commands are in panels.cpp. A third argument is the folder "full" saves into.
import { execFileSync, spawn } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
const here = path.dirname(fileURLToPath(import.meta.url)), src = path.join(here, '../src'), at = (f) => path.join(here, '../..', f).replaceAll('\\', '/'), out = path.join(here, '../out/obj-panels');
const CXX = path.join(process.env.LLVM_MINGW ?? 'C:/Tools/llvm-mingw-20261215-ucrt-x86_64', 'bin/i686-w64-mingw32-clang++.exe'), GAME = process.env.RAYMAN_LEGENDS ?? 'C:/Program Files (x86)/Steam/steamapps/common/Rayman Legends';
const FLAGS = ['-std=c++20', '-O1', '-Wall', '-Wextra', '-Wno-missing-field-initializers', '-DNOMINMAX', '-DPANELS', '-DWINVER=0x0A00', '-D_WIN32_WINNT=0x0A00', `-DLAYOUT_FILE="${at('src/scene/schema.json')}"`, `-DWORDS_FILE="${at('mod/src/words.json')}"`, `-DCATALOG_FILE="${at('mod/catalog.tsv')}"`, `-DBOXES_FILE="${at('mod/boxes.tsv')}"`, `-DPARTS_FILE="${at('assets/tool/parts.json')}"`, `-DLOOKS_FILE="${at('relay/looks.tsv')}"`,];
fs.mkdirSync(out, { recursive: true }); const time = (f) => (fs.existsSync(f) ? fs.statSync(f).mtimeMs : 0), files = fs.readdirSync(src), heads = Math.max(...files.filter((f) => f.endsWith('.h')).map((f) => time(path.join(src, f))));
const jobs = [...files.filter((f) => f.endsWith('.cpp') && !/^(bridge|main|editor_test)\./.test(f)).map((f) => path.join(src, f)), path.join(here, 'panels.cpp')].map((i) => { const o = path.join(out, `${path.basename(path.dirname(i))}-${path.basename(i)}.o`); return time(o) > Math.max(heads, time(i)) ? o : new Promise((ok, no) => spawn(CXX, [...FLAGS, '-c', i, '-o', o], { stdio: 'inherit' }).on('close', (c) => (c ? no(new Error(i)) : ok(o)))); });
const exe = path.join(here, '../out/panels.exe'); execFileSync(CXX, ['-static', '-municode', '-o', exe, ...await Promise.all(jobs), '-ld3d9', '-lbcrypt', '-lcrypt32', '-lole32', '-lwindowscodecs', '-luuid', '-lwinhttp', '-lgdi32', '-luser32', '-lshell32'], { stdio: 'inherit' });
fs.mkdirSync(process.argv[3], { recursive: true }); execFileSync(exe, [GAME, process.argv[2], path.resolve(process.argv[3]), ...process.argv.slice(4).map((f) => path.resolve(f))], { stdio: 'inherit' });
