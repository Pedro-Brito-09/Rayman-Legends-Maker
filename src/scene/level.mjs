// Build new levels. Every object is copied from the player's own game archive, so no game data ships with us.

const COOKED = 'cache/itf_cooked/pc/';
const MOVING_ROOTS = 'world/jungle/level/ju_rl_2_movingroots/ju_rl_2_movingroots.isc';
const SHAOLIN = 'world/ocean/level/oc_rl_c1_shaolin_1/oc_rl_c1_shaolin_1.isc';

/** Edge of a ground piece that gets no surface texture (used for undersides). */
const HOLE_NO_EDGE = 3;

function findIn(scene, list, test) {
  const own = scene[list].find(test);
  if (own) return own;
  for (const actor of scene.ACTORS) {
    const hit = actor.SCENE && findIn(actor.SCENE, list, test);
    if (hit) return hit;
  }
  return undefined;
}

function pick(scene, list, name, test) {
  const hit = findIn(scene, list, test);
  if (!hit) throw new Error(`the game archive has no ${name}`);
  return structuredClone(hit);
}

/**
 * Give a frieze a new outline and let the game rebuild its mesh and collision when the level loads.
 * `points` are [x, y] or [x, y, holeMode], in the coordinates of the scene the frieze is in.
 * A closed outline runs clockwise and must repeat its first point at the end.
 */
export function setOutline(frieze, points) {
  if (points.length < 2) throw new Error('a frieze needs at least two points');
  const [ox, oy] = points[0], sample = frieze.PointsList.LocalPoints[0];
  let total = 0;
  frieze.POS2D = [ox, oy];
  frieze.ANGLE = 0;
  frieze.SCALE = [1, 1];
  frieze.XfForCook = { ...frieze.XfForCook, Rot: { ...frieze.XfForCook.Rot, Col1: [1, 0], Col2: [0, 1] }, Pos: [ox, oy] };
  frieze.PointsList.LocalPoints = points.map(([x, y, hole = 0], i) => {
    const next = points[i + 1], v = next ? [next[0] - x, next[1] - y] : [0, 0], length = Math.hypot(...v);
    if (next && !length) throw new Error(`points ${i} and ${i + 1} are in the same place`);
    total += length;
    return { ...sample, POS: [x - ox, y - oy], Scale: 1, SwitchTexture: 0, HoleMode: hole,
      Vector: v, NormalizedVector: length ? v.map((c) => c / length) : [0, 0], Length: length };
  });
  const last = points.at(-1);
  frieze.PointsList.Loop = last[0] === ox && last[1] === oy ? 1 : 0;
  frieze.PointsList.Length = total;
  frieze.PreComputedForCook = 0; // off = the game builds these three itself
  frieze.CollisionData = frieze.MeshStaticData = frieze.MeshBuildData = null;
}

/** One floor (top at y = 0), a start on the left and an exit on the right. `ipk` is an open Bundle_PC.ipk. */
export function tinyLevel(ipk, readScene, { halfWidth = 40, depth = 8 } = {}) {
  const load = (path) => {
    const entry = ipk.entries.find((e) => e.path === `${COOKED}${path}.ckd`);
    if (!entry) throw new Error(`the game archive has no ${path}`);
    return readScene(ipk.read(entry));
  };
  const roots = load(MOVING_ROOTS), scene = load(SHAOLIN), byTemplate = (file) => (a) => a.LUA?.file === file;

  const ground = pick(roots, 'FRISE', 'ground piece', (f) => f.ConfigName.file === 'groundsquare_2m.fcg' && f.PointsList.Loop);
  const top = [];
  for (let x = -halfWidth; x < halfWidth; x += 8) top.push([x, 0]);
  setOutline(ground, [[halfWidth, -depth, HOLE_NO_EDGE], [-halfWidth, -depth], ...top, [halfWidth, 0], [halfWidth, -depth, HOLE_NO_EDGE]]);
  ground.USERFRIENDLY = 'floor';
  ground.RELATIVEZ = 0;

  const place = (actor, name, x, y) => Object.assign(actor, { USERFRIENDLY: name, POS2D: [x, y] });
  const start = place(pick(scene, 'ACTORS', 'checkpoint', byTemplate('checkpoint_innovisual.tpl')), 'start', 20 - halfWidth, 2);
  const exit = place(pick(roots, 'ACTORS', 'exit', byTemplate('exitritualmanager_enchanted.tpl')), 'exit', halfWidth - 18, 0.4);
  const light = place(pick(scene, 'ACTORS', 'light', byTemplate('resolvebothmask.tpl')), 'light', 0, 0);
  const sky = place(pick(roots, 'ACTORS', 'sky', byTemplate('clearcolor.tpl')), 'sky', 0, 0);
  sky.SCALE = [1000, 1000];

  scene.FRISE = [ground];
  scene.ACTORS = [start, exit, light, sky];
  scene.sceneConfigs = structuredClone(roots.sceneConfigs);
  return scene;
}
