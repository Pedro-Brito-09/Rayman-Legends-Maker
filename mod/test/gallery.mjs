// node mod/test/gallery.mjs   checks the paintings of levels in the gallery, with the player's own archives but without the game.
import { execFileSync } from 'node:child_process';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
const here = path.dirname(fileURLToPath(import.meta.url)), src = (f) => path.join(here, '../src', f), at = (f) => path.join(here, '../..', f).replaceAll('\\', '/');
const CXX = path.join(process.env.LLVM_MINGW ?? 'C:/Tools/llvm-mingw-20261215-ucrt-x86_64', 'bin/i686-w64-mingw32-clang++.exe'), GAME = process.env.RAYMAN_LEGENDS ?? 'C:/Program Files (x86)/Steam/steamapps/common/Rayman Legends', exe = path.join(here, '../out/gallery_test.exe');
execFileSync(CXX, ['-std=c++20', '-O2', '-static', '-municode', '-DNOMINMAX', `-DLAYOUT_FILE="${at('src/scene/schema.json')}"`, `-DWORDS_FILE="${at('mod/src/words.json')}"`, `-DCATALOG_FILE="${at('mod/catalog.tsv')}"`, `-DBOXES_FILE="${at('mod/boxes.tsv')}"`, `-DPARTS_FILE="${at('assets/tool/parts.json')}"`, path.join(here, 'gallery_test.cpp'), ...['gallery', 'value', 'scene', 'source', 'archive', 'pack', 'mend', 'catalog', 'canvas'].map((f) => src(f + '.cpp')), '-o', exe], { stdio: 'inherit' });
execFileSync(exe, [GAME], { stdio: 'inherit' });
