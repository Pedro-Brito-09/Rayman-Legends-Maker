// Run with: npm test
// Set RAYMAN_LEGENDS to the game folder if it is not in the default Steam location.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { readScene, writeScene, readActor, writeActor, stringId, FormatError } from '../src/scene/index.mjs';
import { Ipk } from '../src/scene/ipk.mjs';
import { tinyLevel, setOutline } from '../src/scene/level.mjs';
import { roundTripAll } from '../tools/roundtrip.mjs';

const GAME = process.env.RAYMAN_LEGENDS ?? 'C:/Program Files (x86)/Steam/steamapps/common/Rayman Legends';
const archives = ['patch_PC.ipk', 'Bundle_PC.ipk'].map((f) => path.join(GAME, f)).filter((f) => fs.existsSync(f));
const skip = archives.length ? false : `no game archives in ${GAME}`;

/** A small shipped scene that contains at least one actor. */
function sample() {
  const k = new Ipk(archives[0]);
  try {
    for (const e of k.entries.filter((x) => x.path.endsWith('.isc.ckd')).sort((a, b) => a.size - b.size)) {
      const buf = k.read(e); if (readScene(buf).ACTORS.length) return buf;
    }
  } finally { k.close(); }
  throw new Error('no scene with actors');
}

test('stringId ignores case and matches a known class id', () => {
  assert.equal(stringId('world/a.isc'), stringId('WORLD/A.ISC'));
  assert.equal(stringId('Actor'), 0x97ca628b);
  assert.equal(stringId('Scene'), 0x0c75b172);
});

test('every shipped scene and actor is rewritten byte for byte', { skip }, async () => {
  const all = await roundTripAll(archives);
  const bad = all.filter((r) => r.error);
  assert.ok(all.length > 0);
  assert.deepEqual(bad.slice(0, 5).map((r) => `${r.path}: ${r.error}`), [], `${bad.length} of ${all.length} files failed`);
});

test('moving one actor changes only its position bytes', { skip }, () => {
  const buf = sample(), scene = readScene(buf), actor = scene.ACTORS[0];
  const [x, y] = actor.POS2D;
  actor.POS2D = [x + 16, y - 8];
  const out = writeScene(scene);
  assert.equal(out.length, buf.length);
  const changed = [...out.keys()].filter((i) => out[i] !== buf[i]);
  assert.ok(changed.length > 0 && changed.at(-1) - changed[0] < 8, 'only one vec2 may change');
  assert.deepEqual(readScene(out).ACTORS[0].POS2D.map(Math.fround), [x + 16, y - 8].map(Math.fround));
});

test('copying and deleting an actor survives a reload', { skip }, () => {
  const scene = readScene(sample()), n = scene.ACTORS.length;
  const copy = structuredClone(scene.ACTORS[0]); copy.USERFRIENDLY = 'editor_copy'; scene.ACTORS.push(copy);
  const more = readScene(writeScene(scene));
  assert.equal(more.ACTORS.length, n + 1);
  assert.equal(more.ACTORS.at(-1).USERFRIENDLY, 'editor_copy');
  more.ACTORS.pop();
  assert.equal(readScene(writeScene(more)).ACTORS.length, n);
});

test('damaged files are rejected instead of half-read', { skip }, () => {
  const buf = sample();
  assert.throws(() => readScene(buf.subarray(0, buf.length - 1)), FormatError);
  assert.throws(() => readScene(Buffer.concat([buf, Buffer.from([0])])), FormatError);
  assert.throws(() => readScene(Buffer.from('not a scene')), FormatError);
});

test('actors read and write on their own', { skip }, () => {
  const k = new Ipk(archives[0]), e = k.entries.find((x) => x.path.endsWith('.act.ckd')), buf = k.read(e); k.close();
  assert.deepEqual(writeActor(readActor(buf)), buf);
});

test('a tiny level built from scratch survives a reload', { skip }, () => {
  const k = new Ipk(path.join(GAME, 'Bundle_PC.ipk'));
  try {
    const level = readScene(writeScene(tinyLevel(k, readScene))), [floor] = level.FRISE;
    assert.deepEqual(level.ACTORS.map((a) => a.USERFRIENDLY), ['start', 'exit', 'light', 'sky']);
    assert.equal(level.FRISE.length, 1);
    assert.equal(floor.PreComputedForCook, 0);
    assert.equal(floor.CollisionData, null);
    const pts = floor.PointsList.LocalPoints;
    assert.deepEqual(pts[0].POS, pts.at(-1).POS);
    assert.equal(floor.PointsList.Length, 176);
    assert.throws(() => setOutline(floor, [[0, 0], [0, 0]]), /same place/);
  } finally { k.close(); }
});
