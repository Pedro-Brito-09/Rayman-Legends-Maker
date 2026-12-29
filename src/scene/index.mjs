// Public entry point: read and write cooked UbiArt scenes and actors.
import fs from 'node:fs';
import { Codec } from './codec.mjs';

/** Root object of each file kind: Scene and Actor. */
export const ROOTS = { isc: 'c75b172', act: '97ca628b' };

let codec;
const get = () => (codec ??= new Codec(JSON.parse(fs.readFileSync(new URL('./schema.json', import.meta.url)))));
export const readScene = (buf) => get().read(buf, ROOTS.isc);
export const writeScene = (scene) => get().write(scene, ROOTS.isc);
export const readActor = (buf) => get().read(buf, ROOTS.act);
export const writeActor = (actor) => get().write(actor, ROOTS.act);
export { FormatError } from './codec.mjs';
export { stringId } from './stringid.mjs';
