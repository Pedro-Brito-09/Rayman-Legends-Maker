// Writes mod/src/songs.h: the music a level can have, and where stock levels keep the things that play it.
//   node tools/make_songs.mjs <scan.json>     scan.json lists every object file with the places that use it
import fs from 'node:fs';
const T = JSON.parse(fs.readFileSync(process.argv[2])).T, dir = 'sound/common/music_trees/';
const L = [ // name, folder, tune
  ['Enchanted forest', '01_jungle_legends/ju_rl_2_movingroots', 'ju_rl_2_explo'], ['Forest fight', '01_jungle_legends/ju_rl_2_movingroots', 'ju_rl_2_fight'], ['Castle dungeon', '01_jungle_legends/ju_rl_3_castle', 'ju_rl_3_jail_explo'],
  ['Dungeon fight', '01_jungle_legends/ju_rl_3_castle', 'ju_rl_3_jail_fight'], ['Rope swing', '01_jungle_legends/ju_rl_3_ropsnroll', 'ju_rl_3_ropsnroll_explo'], ['Tall tower', '01_jungle_legends/ju_rl_4_babeltower', 'ju_rl_4_part1'],
  ['Dragon chase', '01_jungle_legends/ju_rl_5_goingdown', 'ju_rl_5_pursuit'], ['Beanstalk', '02_music/mu_rl_1_upright', 'mu_rl_1_explo_bis'], ['Rising winds', '02_music/mu_rl_2_goingup', 'mu_rl_2_theme'],
  ['Flight', '02_music/mu_rl_3_flyingright', 'mu_rl_3_explo'], ['Village', '02_music/mu_rl_4_goinguppursuit', 'mu_rl_4_village'], ['Pursuit', '02_music/mu_rl_4_goinguppursuit', 'mu_rl_4_action'],
  ['Fiesta', '03_food_legends/fo_rl_1', 'fo_rl_1_explo'], ['Fiesta rush', '03_food_legends/fo_rl_1', 'fo_rl_1_action'], ['Cake ride', '03_food_legends/fo_rl_2', 'fo_rl_2_explo'], ['Kitchen', '03_food_legends/fo_rl_3', 'fo_rl_3_explo'],
  ['Wrestling night', '03_food_legends/fo_rl_5', 'fo_rl_5_explo'], ['Big match', '03_food_legends/fo_rl_6', 'fo_rl_6_action'], ['Under the sea', '04_ocean_legends/oc_rl_1', 'oc_rl_1_glouglou'], ['Laboratory', '04_ocean_legends/oc_rl_2', 'oc_rl_2_labo_explo'],
  ['Night mission', '04_ocean_legends/oc_rl_3', 'oc_rl_3_night'], ['Secret agent', '04_ocean_legends/oc_rl_4', 'oc_rl_4_explo_01'], ['Deep water', '04_ocean_legends/oc_rl_5', 'oc_rl_5_water'], ['Sea dragon', '04_ocean_legends/oc_rl_6', 'oc_rl_6_poursuite_01'],
  ['Olympus', '06_mountain_legends/mo_rl_1_flyingshield', 'mo_rl_1_explo'], ['Olympus battle', '06_mountain_legends/mo_rl_1_flyingshield', 'mo_rl_1_action'], ['Dark creatures', '06_mountain_legends/mo_rl_1b_darkcreatures', 'mo_rl_1b_explo'],
  ['Maze', '06_mountain_legends/mo_rl_2_mazecube', 'mo_rl_2_stealth'], ['Hell gate', '06_mountain_legends/mo_rl_03_hellgate', 'mo_rl_3_hellgate_action'], ['Invasion', '01_jungle_legends/ju_rl_1_castle_inv', 'ju_rl_1_castle_inv'], ['Gallery', '00_home', 'home_music'],
];
// The levels of Back to Origins. Their tunes share names, so the level is part of the id.
const RETRO = [
  ['Jungle run', '01_jungle_retro/ju_a1', 'action'], ['Swinging caves', '01_jungle_retro/ju_a5', 'exploration'], ['Quiet caves', '01_jungle_retro/ju_a5', 'suspens'], ['Climb out', '01_jungle_retro/ju_b4', 'action'], ['With the flow', '01_jungle_retro/ju_b5', 'land_action'], ['Mosquito ride', '01_jungle_retro/ju_shooter_a', 'jun_shooter'], ['Treasure chase', '01_jungle_retro/ju_chest_b', 'chest'],
  ['Xylophones', '02_music_retro/mu_a2', 'classic_xylo'], ['Tricky winds', '02_music_retro/mu_a3', 'b_action'], ['Snake ride', '02_music_retro/mu_a5', 'a_action'], ['Desert band', '02_music_retro/mu_b5', 'full'], ['Desert flight', '02_music_retro/mu_shooter_b', 'shooter_nokazoo'],
  ['Icy fruit', '03_food_retro/fo_a2', 'foodparadise_aventure'], ['Cold and quiet', '03_food_retro/fo_a2', 'foodparadise_suspens'], ['Hot kitchen', '03_food_retro/fo_b1', 'foodinferno_action'], ['Boiling over', '03_food_retro/fo_a3', 'foodinferno_action_02'], ['Food chase', '03_food_retro/fo_b3', 'foodparadise_poursuite'], ['In the stomach', '03_food_retro/fo_b3', 'bossfood_estomac_part1'], ['Kitchen flight', '03_food_retro/fo_shooter_a', 'foodinferno_shooter'],
  ['Gloo gloo', '04_ocean_retro/oc_a2', 'glouglou_start'], ['Sea dream', '04_ocean_retro/oc_a2', 'glouglou_dream_start'], ['Abyss', '04_ocean_retro/oc_a3', 'abyssal_glouglou'], ['Dark water', '04_ocean_retro/oc_b1', 'glouglou_suspense'], ['Eel chase', '04_ocean_retro/oc_b3', 'moraypoursuite'], ['Ocean flight', '04_ocean_retro/oc_shooter_a', 'ocean_shooter'],
  ['Mountain fight', '06_moutain_retro/mo_a2', 'mountain_fight'], ['Quiet mountain', '06_moutain_retro/mo_a3', 'mountain_suspens'], ['Machine room', '06_moutain_retro/mo_b1', 'steampunk_suspens'], ['Wild machines', '06_moutain_retro/mo_b2', 'steampunk_action'], ['Mountain flight', '06_moutain_retro/mo_shooter_a', 'mou_shooter'],
];
const place = (re) => { const k = Object.keys(T).filter((x) => re.test(x)); if (k.length !== 1) throw new Error(`${re}: ${k.length} files`); return T[k[0]].src[0].slice(0, 2).join('#'); };
const esc = (s) => s.replace(/[.\\/]/g, '\\$&');
const rows = L.map(([name, folder, tune]) => `  {"${tune}", "${name}", "${place(new RegExp(`^${esc(dir + folder)}\\/musictree_[^/]*$`))}", "${place(new RegExp(`^${esc(`${dir + folder}/triggermusic_${tune}.tpl`)}$`))}"},`);
for (const [name, folder, tune] of RETRO) { const id = `${folder.split('/')[1]}_${tune}`; if (id.length > 40) throw new Error(id); rows.push(`  {"${id}", "${name}", "${place(new RegExp(`^${esc(dir + folder)}\\/musictree_[^/]*$`))}", "${place(new RegExp(`^${esc(`${dir + folder}/music_${tune}.tpl`)}$`))}", true},`); }
fs.writeFileSync('mod/src/songs.h', `// Music for levels. Made by tools/make_songs.mjs; "tree" holds a level's tunes, "trigger" starts one when a player touches it.\n#pragma once\nstruct Song { const char *id, *name, *tree, *trigger; bool origins = false; };\nconstexpr Song SONGS[] = {\n${rows.join('\n')}\n};\n`);
console.log(`${rows.length} songs`);
