// node installer/build.mjs   builds mod/out/Rayman-Legends-Maker-Setup.exe. Add "test" for one that asks a pretend GitHub at RELEASE_TEST_AT.
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
const here = path.dirname(fileURLToPath(import.meta.url)), out = path.join(here, '../mod/out'), TEST = process.argv.includes('test'), tool = (n) => path.join(process.env.LLVM_MINGW ?? 'C:/Tools/llvm-mingw-20261215-ucrt-x86_64', 'bin', `i686-w64-mingw32-${n}.exe`);
fs.mkdirSync(out, { recursive: true }); const res = path.join(out, `setup${TEST ? '-test' : ''}.res.o`), exe = path.join(out, TEST ? 'setup-test.exe' : 'Rayman-Legends-Maker-Setup.exe'), src = (f) => path.join(here, '../mod/src', f);
execFileSync(tool('windres'), ['setup.rc', '-O', 'coff', '-o', res], { cwd: here, stdio: 'inherit' });
execFileSync(tool('clang++'), ['-std=c++20', '-O2', '-Wall', '-Wextra', '-DNOMINMAX', '-DUNICODE', '-D_UNICODE', '-DWINVER=0x0A00', '-D_WIN32_WINNT=0x0A00', ...(TEST ? ['-DRELEASE_TEST'] : []), '-static', '-s', '-municode', '-mwindows', path.join(here, 'setup.cpp'), src('release.cpp'), src('archive.cpp'), src('value.cpp'), res, '-o', exe, '-lwinhttp', '-lbcrypt', '-lcomctl32', '-lole32', '-luuid', '-lshell32', '-lgdi32', '-ladvapi32'], { stdio: 'inherit' });
console.log(`${exe}: ${fs.statSync(exe).size} bytes`);
