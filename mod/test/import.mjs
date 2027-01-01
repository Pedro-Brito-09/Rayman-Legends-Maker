// node mod/test/import.mjs [part of a scene's name] [stock [every nth]]   opens the scenes in the game's patch_PC.ipk (or of the game itself) as levels.
import { execFileSync, spawnSync } from 'node:child_process';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
const here = path.dirname(fileURLToPath(import.meta.url)), src = (f) => path.join(here, '../src', f), at = (f) => path.join(here, '../..', f).replaceAll('\\', '/');
const CXX = path.join(process.env.LLVM_MINGW ?? 'C:/Tools/llvm-mingw-20261215-ucrt-x86_64', 'bin/i686-w64-mingw32-clang++.exe'), GAME = process.env.RAYMAN_LEGENDS ?? 'C:/Program Files (x86)/Steam/steamapps/common/Rayman Legends';
const exe = path.join(here, '../out/import_test.exe');
if (!process.env.BUILT) execFileSync(CXX, ['-std=c++20', '-O2', '-Wall', '-Wextra', '-static', '-municode', '-DNOMINMAX', `-DLAYOUT_FILE="${at('src/scene/schema.json')}"`, `-DWORDS_FILE="${at('mod/src/words.json')}"`, `-DCATALOG_FILE="${at('mod/catalog.tsv')}"`, `-DBOXES_FILE="${at('mod/boxes.tsv')}"`, `-DPARTS_FILE="${at('assets/tool/parts.json')}"`, path.join(here, 'import_test.cpp'), ...['value', 'scene', 'source', 'archive', 'pack', 'mend', 'catalog', 'level', 'motion', 'cook', 'rescue', 'import'].map((f) => src(`${f}.cpp`)), '-o', exe], { stdio: 'inherit' });
process.exit(spawnSync(exe, [GAME, ...process.argv.slice(2)], { stdio: 'inherit' }).status);
