// clicks.js <keys.txt> <folder> : writes each setup as plain values in table order
const fs = require('fs'), [kf, out] = process.argv.slice(2), P = new Function(fs.readFileSync(__dirname + '/../ui/presets.js', 'utf8') + ';return PRESETS')();
const en = { notes: ['all', 'high', 'low', 'mid', 'wander', 'bass'], body: ['none', 'string', 'metal', 'glass', 'choir', 'breath'], wanderOrder: ['random', 'up', 'down', 'updown', 'downup', 'converge', 'diverge', 'played'] }, keys = fs.readFileSync(kf, 'utf8').trim().split('\n').map(l => l.split(' '));
Object.values(P).forEach((s, i) => fs.writeFileSync(`${out}/setup${i}`, Buffer.from(Float64Array.from(keys, ([g, k]) => { const v = (g < 0 ? s.macros : s.players[g])[k] ?? 0; return en[k] ? en[k].indexOf(v) : +v; }).buffer)));
