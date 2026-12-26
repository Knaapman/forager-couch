import { open, rename, unlink, writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { promisify } from 'node:util';
import { crc32, deflate } from 'node:zlib';

const compress = promisify(deflate);
const width = 900, height = 400, stride = width * 4;
const frameBytes = 32 + height * stride;

function chunk(type, data) {
  const block = Buffer.allocUnsafe(data.length + 12);
  block.writeUInt32BE(data.length);
  block.write(type, 4, 'ascii');
  data.copy(block, 8);
  block.writeUInt32BE(crc32(block.subarray(4, block.length - 4)), block.length - 4);
  return block;
}

async function encode(frame) {
  const header = Buffer.alloc(13);
  header.writeUInt32BE(width);
  header.writeUInt32BE(height, 4);
  header[8] = 8;
  header[9] = 6; // Truecolor with alpha.
  const scanlines = Buffer.alloc(height * (stride + 1));
  for (let y = 0; y < height; y++) {
    // Every row starts with a zero PNG filter byte.
    const start = 32 + y * stride;
    frame.copy(scanlines, y * (stride + 1) + 1, start, start + stride);
  }
  return Buffer.concat([
    Buffer.from('89504e470d0a1a0a','hex'),
    chunk('IHDR', header),
    chunk('IDAT', await compress(scanlines, {level:3})),
    chunk('IEND', Buffer.alloc(0))
  ]);
}

// No path, dimensions or raw image bytes come from the network. The native
// producer supplies a complete per-seat panel in one atomically replaced file.
export function createPanels({directory, owner, now, current}) {
  const pending = new Map(), active = new Map();
  const views = new Map();
  const flag = join(directory, 'enabled.flag');
  const request = seat => join(directory, 'panel-' + seat + '.req');
  const image = seat => join(directory, 'panel-' + seat + '.rgba');
  async function ownsFlag() {
    const file = await open(flag, 'r');
    try {
      const info = await file.stat();
      const elapsed = now() - info.mtimeMs;
      return info.isFile() && info.size === owner.length && elapsed >= -1000 && elapsed < 5000 &&
        (await file.readFile('ascii')) === owner;
    } finally { await file.close(); }
  }

  async function retrieve(seat, {generation, page, item, menu=0, goals='', shown=0, since, authorized}) {
    const snapshot = current();
    const keys = ['items','recipes','buildings','skills','gear','feats','players',null,null,null,
      'requests','vault','market','lands'];
    function identity(data) {
      let rows = data?.[keys[menu]];
      if (!Array.isArray(rows)) return '';
      if (menu >= 11) rows = rows.filter(entry=>entry?.seat===seat);
      return JSON.stringify(rows.slice(page*15,page*15+15).map(entry => [
        entry?.id ?? entry?.name ?? entry?.seat, entry?.stations?.[seat], entry?.generation
      ]));
    }
    const rows = identity(snapshot);
    function valid() {
      const data = current();
      return authorized() && data && data.blocked == null && data.worldSession === snapshot?.worldSession &&
        (snapshot === data || rows === identity(data)) &&
        data.players.some(p => p.seat === seat && p.generation === generation) &&
        (menu !== 0 || ((page === 0 || page * 15 < data.items.length) &&
          (item === -1 || data.items.some(i => i.id === 'item-' + item && i.count > 0))));
    }
    if (!Number.isInteger(generation) || generation < 0 || generation > 0xffffffff ||
        !valid() || !await ownsFlag()) return null;

    // A heartbeat identifies the requested view. It never contains an input,
    // a gameplay command or a client-supplied filename.
    const target = request(seat);
    const tmp = target + '.' + owner + '.tmp';
    const visible = menu === 1 && shown>0 && current()?.recipes?.slice(page*15,page*15+15)
      .some(r => r.stations?.[seat]===shown);
    const spec = visible ? [3,generation,page,item,menu,shown].join(' ') :
      menu === 0 ? [1,generation,page,item].join(' ') :
      [2,generation,page,item,menu,...(goals ? [goals] : [])].join(' ');
    // The frame header identifies its row, not the contents of that row.
    // A station change or reordered catalogue must produce a fresh image.
    const previous = views.get(seat);
    if (previous) {
      since = Math.max(since,previous.since);
      if (previous.request !== spec || previous.rows !== rows) since = Math.max(since,now());
    }
    views.set(seat,{since,request:spec,rows});
    try {
      await writeFile(tmp, spec, {encoding:'ascii',flag:'wx'});
      if (!valid() || !await ownsFlag()) return null;
      await rename(tmp, target);
      active.set(seat,now());
    } finally { await unlink(tmp).catch(() => {}); }

    let timestamp;
    const frame = Buffer.allocUnsafe(frameBytes);
    const file = await open(image(seat), 'r');
    try {
      const info = await file.stat();
      timestamp = info.mtimeMs;
      const age = now() - timestamp;
      if (!info.isFile() || info.size !== frameBytes || timestamp + 0.001 < since ||
          age < -1000 || age > 2000) return null;
      if ((await file.read(frame, 0, frameBytes, 0)).bytesRead !== frameBytes) return null;
    } finally { await file.close(); }

    const version = 1 + menu + (goals ? (crc32(Buffer.from(goals,'ascii')) % 16777216) * 256 : 0);
    const expected = [0x50434f55, generation, page, item >>> 0, width, height, seat, version];
    if (expected.some((value, i) => value !== frame.readUInt32LE(4 * i)) || !valid()) return null;
    const bytes = await encode(frame);
    return await ownsFlag() && valid() && now() - timestamp <= 2000 ? bytes : null;
  }

  function run(seat, task) {
    const promise = task().catch(() => null).finally(() => {
      if (pending.get(seat) === promise) pending.delete(seat);
    });
    pending.set(seat, promise);
    return promise;
  }
  function panel(seat, options) {
    // One in-flight read per seat. Slow clients cannot queue image encodes.
    if (![1,2,3,4].includes(seat) || pending.has(seat)) return null;
    return run(seat, () => retrieve(seat, options));
  }
  function release(seat) {
    const prev = pending.get(seat);
    if (!prev && !active.has(seat)) return;
    return run(seat, async () => {
      await prev;
      if (!active.has(seat) || !await ownsFlag()) return;
      for (const path of [request(seat), image(seat)]) {
        if (!await ownsFlag()) return;
        try { await unlink(path); }
        catch (error) { if (error.code !== 'ENOENT') throw error; }
      }
      active.delete(seat);
      views.delete(seat);
    });
  }
  function expire() {
    const jobs = [];
    for (const [seat, last] of active) {
      if (now() - last >= 3000 && !pending.has(seat)) jobs.push(release(seat));
    }
    return Promise.all(jobs);
  }
  return {panel, release, expire, ownsFlag, close:() => Promise.all([1,2,3,4].map(release))};
}
