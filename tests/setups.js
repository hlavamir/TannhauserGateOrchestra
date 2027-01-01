// setups.js <out.txt> : the setups with their macros, for "host presets". One line each: S name | V parameter value | M parameter place source amount | N name of a macro
const fs = require('fs'), rd = f => fs.readFileSync(__dirname + '/../' + f, 'utf8'), { PRESETS, SOUND } = new Function(rd('ui/presets.js') + ';return {PRESETS, SOUND}')(), src = rd('src/params.h'), keys = n => [...src.split(`Def ${n}[] = {`)[1].split('};')[0].matchAll(/\{"(\w+)"/g)].map(m => m[1]), en = JSON.parse(rd('src/generated.h').split('R"(')[1].split(')"')[0]);
const MK = keys('MACRO'), PK = keys('PLAYER'), o = [];
for (const [name, s] of Object.entries(PRESETS)) {
  o.push('S ' + name); const v = (ix, k, x) => { if (x !== undefined) o.push(`V ${ix} ${en[k] && typeof x === 'string' ? en[k].indexOf(x) : +x}`); };
  MK.forEach((k, i) => { if (s.own.includes(k) || ['alien', 'motion', 'swell', 'distance', 'room', 'guard'].includes(k)) v(i, k, s.macros[k]); }); s.players.forEach((p, g) => PK.forEach((k, i) => { if (k !== 'entry' && k !== 'place') v(MK.length + g * PK.length + i, k, p[k]); }));
  const at = {}; for (const [g, k, from, amt] of s.moves) { const ix = g < 0 ? MK.indexOf(k) : MK.length + g * PK.length + PK.indexOf(k); at[ix] = (at[ix] ?? -1) + 1; o.push(`M ${ix} ${at[ix]} ${from} ${amt}`); }
  s.names.forEach(n => o.push('N ' + n));
}
fs.writeFileSync(process.argv[2], o.join('\n') + '\n');
