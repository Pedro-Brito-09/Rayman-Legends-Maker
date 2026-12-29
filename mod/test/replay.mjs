// node mod/test/replay.mjs : builds and runs the test of recordings
import { execFileSync } from 'node:child_process'; import path from 'node:path'; import { fileURLToPath } from 'node:url';
const here = path.dirname(fileURLToPath(import.meta.url)), bin = path.join(process.env.LLVM_MINGW ?? 'C:/Tools/llvm-mingw-20261215-ucrt-x86_64', 'bin'), out = path.join(here, '../out/replay_test.exe');
execFileSync(path.join(bin, 'i686-w64-mingw32-clang++.exe'), ['-std=c++20', '-O1', '-g', '-Wall', '-Wextra', '-static', '-fsanitize=undefined', '-fsanitize-trap=undefined', path.join(here, 'replay_test.cpp'), path.join(here, '../src/replay.cpp'), '-o', out], { stdio: 'inherit' });
execFileSync(out, { stdio: 'inherit', timeout: 100000 });
