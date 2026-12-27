import { open, rename, unlink, writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';

const no = message => ({ok:false,message});
const changed = 'The party or selection changed. Review it and try again.';
const unsure = {...no('No confirmation. Check the game before issuing another command.'),uncertain:true};
const fields = ['type','id','quantity','expected','revision','requestId'];

function parse(input) {
  if (!input || Object.keys(input).length !== fields.length ||
      !fields.every(k => Object.hasOwn(input,k)) || !['use','craft'].includes(input.type) ||
      input.quantity !== 1 || !Number.isSafeInteger(input.revision) || input.revision < 0 ||
      !Number.isInteger(input.expected) || input.expected < 1 || input.expected > 0x7fffffff ||
      typeof input.requestId !== 'string' || !/^[0-9a-f]{32}$/.test(input.requestId) ||
      typeof input.id !== 'string' || !/^item-(0|[1-9]\d{0,4})$/.test(input.id)) return null;
  const item = Number(input.id.slice(5));
  return item <= 65535 ? item : null;
}

function allowed(data, seat, generation, input) {
  if (!data || data.actions !== 1 || data.blocked != null) return false;
  const player = data.players.find(p => p.seat === seat);
  if (!player || player.generation !== generation || player.downed || player.hp <= 0) return false;
  if (input.type === 'use') {
    const item = data.items.find(i => i.id === input.id);
    return item && !item.remembered && [1,2,3].includes(item.useKind) && item.count === input.expected;
  }
  const recipe = data.recipes.find(r => r?.id === input.id);
  return recipe && !recipe.remembered && Array.isArray(recipe.stations) &&
    recipe.stations.length === 5 && recipe.stations[seat] === input.expected;
}

async function smallText(path) {
  let file;
  try {
    file = await open(path,'r');
    const info = await file.stat();
    return info.isFile() && info.size > 0 && info.size <= 1024 ? await file.readFile('utf8') : null;
  } catch (e) {
    if (e.code === 'ENOENT') return null;
    throw e;
  } finally { await file?.close(); }
}

// One command per request. Never repeat the write to resolve a lost acknowledgement.
export function createActions({enabled,directory,owner,now,current,refresh,ownsFlag}) {
  const history = new Map(), pending = new Map(), seen = new Map(), last = new Map();
  function observe(data, time) {
    if (!data) return history.clear();
    if (data.revision < [...history.keys()].at(-1)) history.clear();
    if (!history.has(data.revision)) history.set(data.revision,{data,time});
    for (const [revision, entry] of history) {
      if (history.size > 10 || now() - entry.time >= 1800) history.delete(revision);
    }
  }

  async function transmit(seat, input, item, generation, valid, currentSeat) {
    const req = join(directory,'action-' + seat + '.req');
    const ack = join(directory,'action-' + seat + '.ack');
    const tmp = req + '.' + owner + '.tmp';
    const command = [1,generation,input.revision,input.requestId,input.type === 'use' ? 1 : 2,
      item,input.expected,owner].join(' ');
    let published = false;
    try {
      if (!await ownsFlag() || !valid()) return no(changed);
      // The matching ID should only appear after publication, even on restart.
      if ((await smallText(ack))?.startsWith('1 '+generation+' '+input.requestId+' ')) return unsure;
      await writeFile(tmp, command, {flag:'wx',encoding:'ascii'});
      if (!await ownsFlag() || !valid()) return no(changed);
      await rename(tmp,req);
      published = true;
      const start = performance.now();
      while (currentSeat() && performance.now()-start < 3300) {
        const response = await smallText(ack);
        const result = response && /^1 (\d+) ([0-9a-f]{32}) ([01]) ([^\r\n\x00]{1,512})(?:\r?\n)?$/.exec(response);
        if (result && result[1] === String(generation) && result[2] === input.requestId) {
          if (!await ownsFlag() || !currentSeat()) return unsure;
          if (await smallText(ack) === response) await unlink(ack).catch(() => {});
          // A refresh already in flight could have opened the previous export.
          try { await refresh(); await refresh(); } catch { /* The acknowledgement is authoritative. */ }
          return {ok:result[3] === '1',message:result[4]};
        }
        await sleep(45);
      }
      return unsure;
    } catch {
      return published ? unsure : no('Could not send this action to the game.');
    } finally {
      if (!published) await unlink(tmp).catch(() => {});
      else {
        try {
          if (await ownsFlag() && await smallText(req) === command) await unlink(req);
        } catch { /* The native reader also expires and removes commands. */ }
      }
    }
  }

  function act(seat,input,{generation,authorized,current:paired=authorized,allow=enabled}={}) {
    if (allow !== true) return no('Live view is read-only. Use your controller on the TV.');
    const item = parse(input);
    if (item === null || ![1,2,3,4].includes(seat) || !Number.isInteger(generation) ||
        generation < 0 || generation > 0xffffffff || !authorized?.()) return no('Invalid action.');
    const running = {cancelled:false};
    const currentSeat = () => !running.cancelled && paired() &&
      current()?.players.some(p => p.seat === seat && p.generation === generation);
    const valid = () => {
      const earlier = history.get(input.revision);
      return earlier && now()-earlier.time < 1800 && authorized() && currentSeat() &&
        allowed(earlier.data,seat,generation,input) && allowed(current(),seat,generation,input);
    };
    if (!valid()) return no(changed);
    for (const [id,time] of seen) if (now()-time >= 180000) seen.delete(id);
    if (seen.has(input.requestId)) return no('Already sent. Check the game for the result.');
    if (pending.has(seat) || now() - (last.get(seat) ?? -Infinity) < 400)
      return no('Wait for your previous action to finish.');
    last.set(seat,now());
    seen.set(input.requestId,now());
    pending.set(seat,running);
    running.done = transmit(seat,input,item,generation,valid,currentSeat)
      .finally(() => pending.delete(seat));
    return running.done;
  }

  function release(seat) {
    const task = pending.get(seat);
    if (!task) return;
    task.cancelled = true;
    return task.done;
  }
  return {act,observe,release,close:() => Promise.all([...pending.keys()].map(release))};
}
