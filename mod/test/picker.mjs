// node mod/test/picker.mjs [folder]   checks the colour window without the game, and saves pictures of it in that folder.
import { execFileSync, spawnSync } from 'node:child_process';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
const here = path.dirname(fileURLToPath(import.meta.url)), exe = path.join(here, '../out/picker_test.exe'), CXX = path.join(process.env.LLVM_MINGW ?? 'C:/Tools/llvm-mingw-20261215-ucrt-x86_64', 'bin/i686-w64-mingw32-clang++.exe'), GAME = process.env.RAYMAN_LEGENDS ?? 'C:/Program Files (x86)/Steam/steamapps/common/Rayman Legends';
execFileSync(CXX, ['-std=c++20', '-O2', '-static', '-municode', '-DNOMINMAX', path.join(here, 'picker_test.cpp'), ...['ui', 'picker', 'gfx', 'photo', 'archive', 'sound'].map((f) => path.join(here, '../src', `${f}.cpp`)), '-o', exe, '-ld3d9', '-lole32', '-lgdi32', '-luser32'], { stdio: 'inherit' });
process.exit(spawnSync(exe, [GAME, ...process.argv.slice(2)], { stdio: 'inherit' }).status ?? 1);
