// node mod/test/doors.mjs   checks the button in the pause menus and the gallery painting against the player's own archives.
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { readScene } from '../../src/scene/index.mjs';
import { Ipk } from '../../src/scene/ipk.mjs';
const here = path.dirname(fileURLToPath(import.meta.url)), src = (f) => path.join(here, '../src', f), at = (f) => path.join(here, '../..', f).replaceAll('\\', '/');
const CXX = path.join(process.env.LLVM_MINGW ?? 'C:/Tools/llvm-mingw-20261215-ucrt-x86_64', 'bin/i686-w64-mingw32-clang++.exe'), GAME = process.env.RAYMAN_LEGENDS ?? 'C:/Program Files (x86)/Steam/steamapps/common/Rayman Legends', exe = path.join(here, '../out/doors_test.exe');
execFileSync(CXX, ['-std=c++20', '-O2', '-static', '-municode', '-DNOMINMAX', '-DEDITOR_PAINTING', `-DLAYOUT_FILE="${at('src/scene/schema.json')}"`, `-DWORDS_FILE="${at('mod/src/words.json')}"`, `-DCATALOG_FILE="${at('mod/catalog.tsv')}"`, `-DBOXES_FILE="${at('mod/boxes.tsv')}"`, `-DPARTS_FILE="${at('assets/tool/parts.json')}"`, path.join(here, 'doors_test.cpp'), ...['doors', 'value', 'scene', 'source', 'archive', 'pack', 'mend', 'catalog', 'canvas', 'painting'].map((f) => src(f + '.cpp')), '-o', exe], { stdio: 'inherit' });
execFileSync(exe, [GAME], { stdio: 'inherit' });
const made = path.join(GAME, 'cache/itf_cooked/pc/world/leveleditor'), stock = new Ipk(path.join(GAME, 'Bundle_PC.ipk')); let bad = 0;
for (const m of ['menupause_home', 'menupause_main', 'menupause_main_checkpoint']) {
  const now = readScene(fs.readFileSync(path.join(made, m + '.isc.ckd'))), was = readScene(stock.read(stock.entries.find((e) => e.path.endsWith(`menupause/pc/${m}.isc.ckd`)))), rows = now.ACTORS.filter((a) => a.USERFRIENDLY.startsWith('item')).sort((a, b) => a.POS2D[1] - b.POS2D[1]);
  const ys = rows.map((a) => a.POS2D[1]), gaps = ys.slice(1).map((y, i) => y - ys[i]), box = (s) => s.ACTORS.find((a) => a.USERFRIENDLY === 'uibackground').COMPONENTS;
  const ok = now.ACTORS.length === was.ACTORS.length + 1 && rows.at(-2).USERFRIENDLY === 'itemLevelEditor' && gaps.every((g) => g > 55 && g < 80); bad += !ok;
  console.log(ok ? 'ok' : 'BAD', m, rows.map((a) => `${a.USERFRIENDLY} ${a.POS2D[1].toFixed(0)}`).join(', '), '| box', box(was).find((c) => c.size).size[1].toFixed(2), '->', box(now).find((c) => c.size).size[1].toFixed(2));
}
const door = readScene(fs.readFileSync(path.join(made, 'door.isc.ckd'))), of = (n) => door.ACTORS.find((a) => a.USERFRIENDLY === n), has = (a, c) => a.COMPONENTS.find((x) => x.$class === c);
for (const a of door.ACTORS) console.log(a.USERFRIENDLY, a.LUA.dir + a.LUA.file, a.POS2D.map((v) => v.toFixed(2)).join(' '), a.SCALE.map((v) => v.toFixed(2)).join(' '));
const node = of('le_door_node'), out = of('le_door_exit'), sheet = fs.readFileSync(path.join(made, 'painting.tga.ckd')), tpl = fs.readFileSync(path.join(made, 'painting.tpl.ckd'));
for (const [ok, what] of [[door.ACTORS.length === 4, 'four parts'], [has(node, 'a68df4a2').channelID === has(out, 'a68df4a2').channelID, 'the way in leads to the way out'], [has(node, '44376f1b').Children[0].Path.id === 'le_door_painting', 'the trigger moves the picture'], [sheet.length === 1398308, 'the sheet is whole'], [tpl.includes('world/leveleditor/') && !tpl.includes('collectionofheroes_a1.tga'), 'the puppet wears it']]) { console.log(ok ? 'ok' : 'BAD', what); bad += !ok; }
process.exit(bad ? 1 : 0);
