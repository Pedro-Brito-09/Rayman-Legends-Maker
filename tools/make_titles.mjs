// node tools/make_titles.mjs [game folder]   writes mod/src/titles.h: the titles of the game's own levels, for the Discord status.
import fs from 'node:fs'; import path from 'node:path'; import { fileURLToPath } from 'node:url'; import { Ipk } from '../src/scene/ipk.mjs';
const here = path.dirname(fileURLToPath(import.meta.url)), GAME = process.argv[2] ?? 'C:/Program Files (x86)/Steam/steamapps/common/Rayman Legends';
const loc = fs.readFileSync(path.join(GAME, 'EngineData/Localisation/localisation.loc8')), texts = new Map(); // a number, the language, how many texts; then number, length and letters of each. English comes first
for (let at = 12, n = loc.readUInt32BE(8); n > 0; n--) { const id = loc.readUInt32BE(at), size = loc.readUInt32BE(at + 4); texts.set(id, loc.toString('utf8', at + 8, at + 8 + size)); at += 8 + size; }
const titles = new Map();
for (const file of ['patch_PC.ipk', 'Bundle_PC.ipk']) {
  const ipk = new Ipk(path.join(GAME, file)), e = [...(ipk.entries.values?.() ?? ipk.entries)].find((x) => x.path.endsWith('gameconfig/gameconfig.isg.ckd')), b = ipk.read(e);
  for (let at = b.indexOf('.isc'); at >= 0; at = b.indexOf('.isc', at + 1)) {
    let from = at; while (from > 0 && /[a-z0-9_]/.test(String.fromCharCode(b[from - 1]))) from--; const name = b.toString('latin1', from, at), end = at + 4; // then a checksum, three zeros, -1, a zero and the number of the title
    if (end + 28 > b.length || b.readInt32BE(end + 16) !== -1 || b.readUInt32BE(end + 4) || b.readUInt32BE(end + 8) || b.readUInt32BE(end + 12) || b.readUInt32BE(end + 20)) continue;
    const title = texts.get(b.readUInt32BE(end + 24)); if (title?.trim() && !/[[\]{}<>\n]/.test(title) && !titles.has(name)) titles.set(name, title.trim());
  }
}
// The settings of the game give every challenge the title of Kung Foot; these are the names on their paintings.
for (const [name, id] of [['challenge_run_main', 4868], ['challenge_goingup_main', 4871], ['challenge_castle_main', 4870], ['challenge_castle_main_am', 4870], ['spikyroad_main', 4867], ['shaolinplaza_main', 4869]]) titles.set(name, texts.get(id));
const rows = [...titles].sort(([a], [b]) => (a < b ? -1 : 1)); if (rows.length < 50) throw new Error(`only ${rows.length} titles`);
fs.writeFileSync(path.join(here, '../mod/src/titles.h'), `// Made by tools/make_titles.mjs: the file of a level of the game and its title. Sorted.\n#pragma once\nstruct Title { const char *file, *title; };\ninline constexpr Title TITLES[] = {\n${rows.map(([f, t]) => `  {"${f}", ${JSON.stringify(t)}},`).join('\n')}\n};\n`);
console.log(`${rows.length} titles`);
