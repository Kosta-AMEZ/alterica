// One-time converter: turns the JavaScript game's map data (src/data/mapdata.js and
// src/data/idpng.js) into the data files the C++ game reads from cpp/data/map/.
// Usage (from the repository root):  node cpp/tools/convert_map.js
'use strict';
const fs = require('fs');
const path = require('path');
const root = path.resolve(__dirname, '..', '..');
const out = path.join(root, 'cpp', 'data', 'map');
fs.mkdirSync(out, { recursive: true });

const MAPDATA = new Function(fs.readFileSync(path.join(root, 'src/data/mapdata.js'), 'utf8') + '; return MAPDATA;')();
const IDPNG = new Function(fs.readFileSync(path.join(root, 'src/data/idpng.js'), 'utf8') + '; return IDPNG;')();

// the province id image: red + green * 256 = province id (0 sea, 1 wilderness, 2.. provinces), blue = flags
fs.writeFileSync(path.join(out, 'provinces.png'), Buffer.from(IDPNG.split(',')[1], 'base64'));

// culture mix drawn by hand (copied from src/js/10-save-load.js)
const CULTMIX = {"3":[["TAN",0.646]],"7":[["TAN",0.747]],"11":[["PIR",0.821]],"13":[["TOR",0.873]],"14":[["TOR",0.718]],"20":[["TAN",0.4]],"22":[["PIR",0.115]],"23":[["TOR",0.263]],"25":[["TAN",0.274]],"27":[["DRI",0.118]],"31":[["DRI",0.51]],"32":[["GHA",0.125]],"33":[["PIR",0.115]],"35":[["OTO",0.341]],"37":[["OTO",0.4]],"38":[["TOR",0.97]],"39":[["TOR",0.423],["OTO",0.261]],"40":[["OTO",0.237]],"41":[["PIR",0.334]],"43":[["DRI",0.224]],"49":[["DRI",0.14]],"55":[["KAV",0.429]],"76":[["DRI",0.225],["KAV",0.225]],"161":[["TAN",0.738]],"166":[["TAN",0.291]],"167":[["TAN",0.823]],"168":[["TAN",0.311]],"171":[["GHA",0.363]],"173":[["TAN",0.628]],"175":[["GHA",0.313]],"178":[["GHA",0.115]],"180":[["GHA",0.127]],"181":[["TAN",0.44]],"183":[["KAV",0.417]],"185":[["GHA",0.686]],"186":[["PIR",0.441],["GHA",0.33]],"188":[["GHA",0.299]],"190":[["KAV",0.424]],"191":[["TAN",0.174]],"192":[["TAN",0.194]],"194":[["TAN",0.362]],"196":[["KAV",0.45]],"197":[["GHA",0.351]],"200":[["KAV",0.137]],"203":[["TAN",0.825]],"207":[["TAN",0.408]],"211":[["GHA",0.863]],"212":[["KAV",0.425],["PIR",0.114]],"213":[["TAN",0.314]],"220":[["TAN",0.772]],"222":[["TAN",0.199]],"223":[["TAN",0.222]],"229":[["PIR",0.97]]};

const q = s => '"' + String(s).replace(/"/g, "'") + '"';
const nums = a => a.join(' ');

let s = `# Map size and the part of the map the camera starts on\nwidth = ${MAPDATA.W}\nheight = ${MAPDATA.H}\nfocus = { ${nums(MAPDATA.focus)} }\n`;
fs.writeFileSync(path.join(out, 'map.txt'), s);

s = `# Provinces, in the order of their ids in provinces.png (id = index + 2).
# owner: the nation that holds it in 1880 · terrain: plains, farmland, forest, hills or mountains
# dev: how developed it is (sets its starting population) · center, bbox and area are in map pixels
# cultures: hand-drawn shares of other cultures living there (the rest are the owner's people)\n`;
MAPDATA.provinces.forEach((p, i) => {
  s += `province = {\n\tid = ${i}\n\tname = ${q(p.name)}\n\towner = ${p.country}\n\tterrain = ${p.terrain}\n\tdev = ${p.dev}\n\tcoastal = ${p.coastal ? 'yes' : 'no'}\n\tcenter = { ${p.cx} ${p.cy} }\n\tbbox = { ${nums(p.bbox)} }\n\tarea = ${p.area}\n`;
  if (CULTMIX[i]) s += `\tcultures = { ${CULTMIX[i].map(([c, v]) => `${c} = ${v}`).join(' ')} }\n`;
  s += `}\n`;
});
fs.writeFileSync(path.join(out, 'provinces.txt'), s);

s = `# Cities: each heads a state made of the provinces around it. province = the province it stands in\n`;
for (const c of MAPDATA.cities) s += `city = { name = ${q(c.name)} province = ${c.p} x = ${c.x} y = ${c.y} capital = ${c.cap ? 'yes' : 'no'} }\n`;
fs.writeFileSync(path.join(out, 'cities.txt'), s);

s = `# Generated from the province image; not meant to be edited by hand.
# adjacency = { a b river strait length }   ids are province indices
# border = { a b lines = { { x y x y ... } ... } }   a and b are image ids (0 sea, 1 wilderness, 2.. provinces)
# river = { x y width x y width ... }\n`;
for (const a of MAPDATA.adj) s += `adjacency = { ${nums(a)} }\n`;
for (const [a, b, lines] of MAPDATA.borders) s += `border = { a = ${a} b = ${b} lines = { ${lines.map(l => `{ ${nums(l)} }`).join(' ')} } }\n`;
for (const r of MAPDATA.rivers) s += `river = { ${nums(r)} }\n`;
fs.writeFileSync(path.join(out, 'geometry.txt'), s);
console.log('wrote', fs.readdirSync(out).join(', '));
