// Usage: node tools/make_tiny_level.mjs <out.isc.ckd>    (never overwrites a file)
// Set RAYMAN_LEGENDS to the game folder if it is not in the default Steam location.
import fs from 'node:fs';
import path from 'node:path';
import { readScene, writeScene } from '../src/scene/index.mjs';
import { Ipk } from '../src/scene/ipk.mjs';
import { tinyLevel } from '../src/scene/level.mjs';

const GAME = process.env.RAYMAN_LEGENDS ?? 'C:/Program Files (x86)/Steam/steamapps/common/Rayman Legends';
const out = process.argv[2];
if (!out?.endsWith('.isc.ckd')) { console.error('usage: node tools/make_tiny_level.mjs <out.isc.ckd>'); process.exit(1); }
const ipk = new Ipk(path.join(GAME, 'Bundle_PC.ipk'));
try {
  const data = writeScene(tinyLevel(ipk, readScene));
  fs.mkdirSync(path.dirname(out), { recursive: true });
  fs.writeFileSync(out, data, { flag: 'wx' });
  console.log(`${out}: ${data.length} bytes`);
} finally { ipk.close(); }
