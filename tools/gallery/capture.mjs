// Record live LED frames from the board for the README gallery (Node 22, no packages).
// usage: node tools/gallery/capture.mjs <board-ip> <outdir> <index-to-restore> <effectIndex>:<slug> ...
// Switches the board to each effect, waits out the 2 s fade-in, saves 4 s of raw 64x32 RGB frames from
// /ws/frames, and finally switches back to <index-to-restore>. Then: tools/gallery/frames_to_gif.py per folder.
import { mkdirSync, writeFileSync } from 'node:fs';
const [ip, out, restore, ...picks] = process.argv.slice(2);
const sleep = ms => new Promise(r => setTimeout(r, ms));
const setEffect = i => fetch(`http://${ip}/currentEffect`, { method: 'POST', body: new URLSearchParams({ currentEffectIndex: String(i) }) })
  .then(r => { if (!r.ok) throw new Error(`currentEffect ${i}: ${r.status}`); });
const record = (dir, ms) => new Promise((res, rej) => {
  const ws = new WebSocket(`ws://${ip}/ws/frames`); ws.binaryType = 'arraybuffer';
  let n = 0, t0;
  ws.onopen = () => { t0 = Date.now(); setTimeout(() => { ws.close(); res(n); }, ms); };
  ws.onmessage = e => writeFileSync(`${dir}/f${String(n++).padStart(4, '0')}-${Date.now() - t0}.rgb`, Buffer.from(e.data));
  ws.onerror = () => rej(new Error('ws error'));
});
try {
  for (const p of picks) {
    const [idx, slug] = p.split(':'); const dir = `${out}/${slug}`; mkdirSync(dir, { recursive: true });
    await setEffect(idx); await sleep(2600);
    console.log(slug, await record(dir, 4000), 'frames');
  }
} finally { await setEffect(restore); console.log('restored', restore); }
