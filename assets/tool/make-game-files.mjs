// node assets/tool/make-game-files.mjs <game folder>   notes which file names the game uses itself, as hashes, so that no pack can replace one. Nothing of the files is kept.
import fs from 'node:fs'; import path from 'node:path'; import { Ipk } from '../../src/scene/ipk.mjs'; import { stringId } from '../../src/scene/stringid.mjs';
const all = new Set(); for (const f of ['Bundle_PC.ipk', 'persistentLoading_PC.ipk']) { const a = new Ipk(path.join(process.argv[2], f)); for (const e of a.entries) all.add(stringId(e.path)); a.close(); }
const b = Buffer.alloc(all.size * 4); [...all].sort((x, y) => x - y).forEach((h, k) => b.writeUInt32LE(h, 4 * k)); fs.writeFileSync(new URL('./game-files.bin', import.meta.url), b); console.log(`${all.size} files`);
