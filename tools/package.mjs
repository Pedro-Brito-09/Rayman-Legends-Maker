// npm run package: builds the mod and puts what other players need into dist/.
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
const root = path.join(path.dirname(fileURLToPath(import.meta.url)), '..'), at = (...p) => path.join(root, ...p);
const version = /EDITOR_VERSION "([\d.]+)"/.exec(fs.readFileSync(at('mod/src/version.h'), 'utf8'))[1];
const server = /"(https:\/\/[^"]+)"/.exec(fs.readFileSync(at('mod/src/browse.cpp'), 'utf8'))[1].replace('https://', '');
execFileSync(process.execPath, [at('mod/build.mjs')], { stdio: 'inherit' });
const dll = fs.readFileSync(at('mod/out/dinput8.dll'));

// Nothing of this PC, and none of the server's secrets, may leave with it.
const has = (s) => [s, s.toLowerCase(), s.replaceAll('\\', '/')].some((x) => dll.includes(x) || dll.includes(Buffer.from(x, 'utf16le')));
const bad = [];
for (const s of [os.homedir(), root, `\\${os.userInfo().username}\\`, `/${os.userInfo().username}/`]) if (has(s)) bad.push('a folder of this PC');
const secrets = (o, name) => { for (const [k, v] of Object.entries(o ?? {})) if (v && typeof v === 'object') secrets(v, `${name}${k}.`); else if (/key|token|secret/i.test(k) && String(v).length > 7 && has(String(v))) bad.push(`${name}${k} from relay/settings.json`); };
if (fs.existsSync(at('relay/settings.json'))) secrets(JSON.parse(fs.readFileSync(at('relay/settings.json'), 'utf8')), '');
if (dll.includes('LevelEditor\\test.txt'.split('').join('\0'))) bad.push('the test commands');
if (bad.length) { console.error(`Not packed. In dinput8.dll there is ${[...new Set(bad)].join(' and ')}`); process.exit(1); }

const name = `rayman-legends-level-editor-${version}`, tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'editor-')), zip = at('dist', `${name}.zip`);
fs.writeFileSync(path.join(tmp, 'dinput8.dll'), dll);
fs.writeFileSync(path.join(tmp, 'READ ME.txt'), fs.readFileSync(at('tools/README.txt'), 'utf8').replaceAll('\r\n', '\n').replaceAll('{version}', version).replaceAll('{server}', server).replaceAll('\n', '\r\n'));
fs.mkdirSync(at('dist'), { recursive: true }); fs.rmSync(zip, { force: true });
execFileSync(path.join(process.env.SystemRoot, 'System32/tar.exe'), ['-a', '-cf', zip, 'dinput8.dll', 'READ ME.txt'], { cwd: tmp }); fs.rmSync(tmp, { recursive: true });
console.log(`${zip}: ${fs.statSync(zip).size} bytes`);
