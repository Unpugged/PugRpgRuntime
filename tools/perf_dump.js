// Prints a recording as text, with the viewer's own code:  node perf_dump.js <recording.perf> [rows]
const fs = require('fs'), path = require('path');
const html = fs.readFileSync(path.join(__dirname, 'perf_viewer.html'), 'utf8');
const api = new Function(html.match(/<script id="parser">([\s\S]*?)<\/script>/)[1] + '; return { parseRecording, makeTree, weigh, topList };')();
const b = fs.readFileSync(process.argv[2]), rows = +process.argv[3] || 25;
const rec = api.parseRecording(b.buffer.slice(b.byteOffset, b.byteOffset + b.length)), h = rec.head;
const sec = (rec.to - rec.from) / 1000, sum = rec.samples.reduce((s, x) => s + x.ms, 0) / 1000, mean = k => (rec.frames.reduce((s, f) => s + f[k], 0) / rec.frames.length).toFixed(1);
console.log(`${h.engine} ${h.build} (${h.git}), ${h.made}`);
console.log(`${sec.toFixed(1)} s, samples cover ${sum.toFixed(1)} s, ${h.samples} samples, ${h.nodes} nodes, ${h.places} places, ${h.nameBytes} bytes of names, full ${h.full}, cost ${(h.costUs / h.duration / h.unit * 100).toFixed(2)}%, longest ${h.longestUs} us`);
if (rec.frames.length) console.log(`${rec.frames.length} frames: script ${mean('script')}, draw ${mean('draw')}, wait ${mean('wait')}, helper ${mean('helper')}, gpu ${mean('gpu')} ms`);
const t = api.makeTree(rec, false); api.weigh(rec, t, rec.from, rec.to);
const show = (i, d) => { const n = t.tree[i]; if (n.total < sec * 1000 * .03 || d > 14) return; console.log(' '.repeat(d) + (n.total / sec / 10).toFixed(1) + '% ' + n.name + (n.file ? '  ' + n.file + ':' + n.line : '')); [...n.kids].sort((a, b) => t.tree[b].total - t.tree[a].total).forEach(k => show(k, d + 1)); };
show(0, 0);
console.log('\nown ms/frame, own %, with calls %');
for (const r of api.topList(t).sort((a, b) => b.self - a.self).slice(0, rows)) console.log((r.self / (rec.frames.length || 1)).toFixed(2).padStart(7), (r.self / sec / 10).toFixed(1).padStart(5), (r.total / sec / 10).toFixed(1).padStart(5), ' ' + r.name + '  ' + r.file + ':' + r.line);
