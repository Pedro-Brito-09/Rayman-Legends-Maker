// node mod/build.mjs            builds mod/out/dinput8.dll (32-bit)
// node mod/build.mjs install    also copies it into the game folder, if no other mod uses that name
// Add "test" for a build that obeys LevelEditor/test.txt.
import { execFileSync, spawn } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
const here = path.dirname(fileURLToPath(import.meta.url)), out = path.join(here, 'out'), TEST = process.argv.includes('test'), UPDATE = process.argv.includes('update'), obj = path.join(out, UPDATE ? 'obj-update' : TEST ? 'obj-test' : 'obj');
const CXX = path.join(process.env.LLVM_MINGW ?? 'C:/Tools/llvm-mingw-20261215-ucrt-x86_64', 'bin/i686-w64-mingw32-clang++.exe');
const GAME = process.env.RAYMAN_LEGENDS ?? 'C:/Program Files (x86)/Steam/steamapps/common/Rayman Legends';
const src = path.join(here, 'src'), FLAGS = ['-std=c++20', '-O2', '-g', '-Wall', '-Wextra', '-DNOMINMAX', '-DWINVER=0x0A00', '-D_WIN32_WINNT=0x0A00', '-fno-omit-frame-pointer', '-mstackrealign', `-DWORDS_FILE="${path.join(src, 'words.json').replaceAll('\\', '/')}"`, `-DLAYOUT_FILE="${path.join(here, '../src/scene/schema.json').replaceAll('\\', '/')}"`, `-DCATALOG_FILE="${path.join(here, 'catalog.tsv').replaceAll('\\', '/')}"`, `-DBOXES_FILE="${path.join(here, 'boxes.tsv').replaceAll('\\', '/')}"`, `-DPARTS_FILE="${path.join(here, '../assets/tool/parts.json').replaceAll('\\', '/')}"`, `-DLOOKS_FILE="${path.join(here, '../relay/looks.tsv').replaceAll('\\', '/')}"`, ...(TEST ? ['-DEDITOR_TEST'] : []), ...(UPDATE ? ['-DRELEASE_TEST'] : [])];
fs.mkdirSync(obj, { recursive: true });
const files = fs.readdirSync(src), newest = Math.max(...files.filter((f) => f.endsWith('.h')).map((f) => fs.statSync(path.join(src, f)).mtimeMs), fs.statSync(fileURLToPath(import.meta.url)).mtimeMs, ...['catalog.tsv', 'boxes.tsv', '../relay/looks.tsv', '../assets/tool/parts.json', '../src/scene/schema.json', 'src/words.json'].map((f) => fs.statSync(path.join(here, f)).mtimeMs)); // these are inside the mod
const jobs = files.filter((f) => f.endsWith('.cpp')).map((f) => {
  const o = path.join(obj, f.replace('.cpp', '.o')), i = path.join(src, f);
  if (fs.existsSync(o) && fs.statSync(o).mtimeMs > Math.max(newest, fs.statSync(i).mtimeMs)) return o;
  return new Promise((ok, no) => spawn(CXX, [...FLAGS, '-c', i, '-o', o], { stdio: 'inherit' }).on('close', (c) => (c ? no(new Error(`${f} failed`)) : ok(o))));
});
const objects = await Promise.all(jobs).catch((e) => { console.error(e.message); process.exit(1); }), dll = path.join(out, 'dinput8.dll');
// Without -s the names and folders of this PC would be in the file.
execFileSync(CXX, ['-shared', '-static', '-o', dll, ...objects, path.join(src, 'dinput8.def'), '-ld3d9', '-lbcrypt', '-lcrypt32', '-lole32', '-lwindowscodecs', '-luuid', '-lwinhttp', ...(TEST ? [] : ['-s']), '-lgdi32', '-luser32', '-lshell32', '-Wl,--enable-stdcall-fixup'], { stdio: 'inherit' });
console.log(`${dll}: ${fs.statSync(dll).size} bytes`);
if (process.argv.includes('install')) {
  const to = path.join(GAME, 'dinput8.dll');
  if (fs.existsSync(to) && !fs.readFileSync(to).includes('LevelEditor\0'.split('').join('\0'))) throw new Error(`${to} belongs to another mod; not touched`);
  fs.copyFileSync(dll, to); console.log(`installed ${to}`);
}
