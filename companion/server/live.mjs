import { mkdir, open, readFile, unlink, writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { randomUUID } from 'node:crypto';
import { createPanels } from './panels.mjs';
import { createActions } from './actions.mjs';

function readSnapshot(bytes) {
  const data = JSON.parse(bytes.replace(/^\uFEFF/, ''));
  if (!Number.isSafeInteger(data.revision) || !Array.isArray(data.players) ||
      !Array.isArray(data.items) || !Array.isArray(data.recipes) ||
      data.players.length > 4 || data.items.length > 4096 ||
      !data.players.every(p => [1,2,3,4].includes(p.seat) && Number.isSafeInteger(p.generation) &&
        p.generation >= 0 && p.generation <= 0xffffffff &&
        [p.hp,p.maxHp,p.energy,p.maxEnergy].every(Number.isFinite) && Array.isArray(p.effects)) ||
      new Set(data.players.map(p => p.seat)).size !== data.players.length ||
      !data.items.every(item => typeof item.name === 'string' && Number.isFinite(item.count)) ||
      data.worldSession !== undefined && (typeof data.worldSession !== 'string' || !/^[0-9a-f]{32}$/.test(data.worldSession))) {
    throw new Error('Invalid live snapshot');
  }
  return data;
}

// The PC controls each seat's grant. --actions sets the initial grant.
export async function createLive({ directory, now = Date.now, autoPoll = true, actions = false, parentPid } = {}) {
  directory ??= join(process.env.LOCALAPPDATA, 'ForagerCouch', 'Companion');
  const flag = join(directory, 'enabled.flag');
  const path = join(directory, 'state.json');
  const owner = randomUUID();
  await mkdir(directory, {recursive:true});
  let latest, timestamp, lastFlag = -Infinity, timer, pending, closed = false;
  const started = now();
  const frameAfter = new Map();
  let health = 'waiting', lastValid, firstSeen;
  const panels = createPanels({directory, owner, now, current});
  const commands = createActions({enabled:actions === true, directory, owner, now, current, refresh, ownsFlag:panels.ownsFlag});
  async function heartbeat() {
    let handle;
    try {
      try { handle = await open(flag, 'r+'); }
      catch (error) {
        if (error.code !== 'ENOENT') throw error;
        await writeFile(flag, owner, {flag:'wx'});
        return;
      }
      const info = await handle.stat();
      const ours = info.isFile() && info.size === owner.length &&
        await handle.readFile('ascii') === owner;
      if (!ours) {
        // A running instance cannot reclaim a replacement host's files.
        if (lastFlag !== -Infinity || !info.isFile() || now()-info.mtimeMs < 5000) {
          closed = true;
          clearInterval(timer);
          throw new Error('Another live host owns the export. Stop it and wait five seconds.');
        }
        await handle.truncate(0);
        await handle.write(owner, 0, 'ascii');
      }
      // Avoid exposing a truncated heartbeat while serving a frame.
      const t = new Date(now());
      await handle.utimes(t,t);
    } finally { await handle?.close(); }
  }
  function accept(next, stamp, status) {
    const worldChanged = latest?.worldSession !== next?.worldSession;
    const gap = latest && timestamp <= now()-2000;
    const reset = !next || !latest || worldChanged ||
      next.blocked !== latest.blocked || next.revision < latest.revision;
    const changed = [];
    for (const seat of [1,2,3,4]) {
      const before = latest?.players.find(p => p.seat === seat);
      const after = next?.players.find(p => p.seat === seat);
      if (before && (reset || before.generation !== after?.generation)) changed.push(seat);
      if (after && (reset || gap || before?.generation !== after.generation)) frameAfter.set(seat,stamp);
    }
    if (reset || gap || changed.length) commands.observe(null);
    latest = next;
    timestamp = stamp;
    health = status;
    for (const seat of changed) {
      commands.release(seat);
      panels.release(seat);
    }
    commands.observe(next,stamp);
  }
  async function poll() {
    if (now() - lastFlag >= 900) {
      await heartbeat();
      lastFlag = now();
    }
    await panels.expire();
    let file;
    try {
      file = await open(path, 'r');
      const info = await file.stat();
      const age = now() - info.mtimeMs;
      if (!info.isFile() || info.size > 4 * 1024 * 1024) return accept(null,null,'invalid');
      if (age >= 2000 || age < -1000 || (parentPid && info.mtimeMs+1 < started))
        return accept(null,null,'stale');
      const parsed = readSnapshot(await file.readFile('utf8'));
      if (parentPid && (parsed.producerPid !== parentPid || parsed.panels !== 1 || !parsed.worldSession))
        return accept(null,null,'incompatible');
      if (parsed.worldSession && parsed.worldSession === lastValid?.worldSession) {
        if (parsed.revision < lastValid.revision) return accept(null,null,'stale');
        if (parsed.revision === lastValid.revision && now()-firstSeen>=2000)
          return accept(null,null,'stale');
      }
      if (parsed.worldSession !== lastValid?.worldSession || parsed.revision !== lastValid?.revision)
        firstSeen=info.mtimeMs;
      lastValid = parsed;
      accept(parsed, info.mtimeMs, 'ready');
    } catch (e) {
      accept(null,null,e.code === 'ENOENT' ? 'waiting' : 'invalid');
    } finally {
      await file?.close();
    }
  }
  function refresh() {
    if (!closed) pending ??= poll().finally(() => { pending = null; });
    return pending;
  }
  await refresh();
  if (autoPoll) timer = setInterval(() => {
    refresh()?.catch(e => console.warn('Companion export unavailable:', e.code || e.message));
  }, 300).unref();

  function current() {
    return !closed && latest && now() - timestamp < 2000 ? latest : null;
  }
  function snapshot(seat,allow=actions) {
    const data = current();
    const available = !!data?.players.some(p => p.seat === seat);
    const empty = {
      live:true, seat, mode:'phone', waiting:!available, actions:!!available && allow === true && data.actions === 1,
      panels:available && data.panels === undefined ? undefined : !!available && data.panels === 1,
      worldSession:available ? data.worldSession : undefined,
      jobs:[], skills:[], goals:[], pins:[], requests:[], gear:[], feats:[], buildings:[],
      lands:[], market:[], vault:[], favorites:[], items:[], recipes:[], players:[],
      revision:0, coins:0, level:0, xp:0, nextXp:0, points:0, blocked:null
    };
    if (!available) return empty;
    if (Array.isArray(data.jobs)) empty.jobs = data.jobs.filter(j => j?.seat === seat).slice(0,128);
    for (const key of ['gear','skills','feats','buildings','requests']) {
      if (Array.isArray(data[key])) empty[key] = data[key];
    }
    for (const key of ['vault','market','lands']) {
      if (Array.isArray(data[key])) empty[key] = data[key].filter(row => row?.seat === seat);
    }
    const {revision,players,coins,level,xp,nextXp,points,items,recipes,blocked} = data;
    return {...empty,revision,players,coins,level,xp,nextXp,points,items,recipes,blocked:blocked ?? null};
  }
  return {
    live:true, snapshot, refresh, actionMode:actions === true,
    panel:(seat,options) => panels.panel(seat,{...options,since:Math.max(options.since,frameAfter.get(seat)??0)}),
    world:() => current()?.worldSession,
    color:seat => current()?.players.find(p=>p.seat===seat)?.color,
    job:seat => {
      const jobs = current()?.jobs;
      if (!Array.isArray(jobs)) return;
      const own = jobs.filter(j=>j?.seat===seat).slice(0,128);
      if (!own.length) return;
      const running = own.find(j=>!j.free && j.queued !== true);
      if (running) return {free:false,percent:Number.isFinite(running.percent) && running.percent >= 0 ?
        Math.round(Math.min(100,running.percent)) : null};
      return own.some(j=>j.queued === true) ? {free:false,queued:true} : {free:true};
    },
    cancelAction:commands.release,
    diagnostics() {
      const data = current();
      return {health:closed ? 'stopped' : data ? 'ready' : health === 'ready' ? 'stale' : health,
        blocked:data?.blocked??null,
        panels:data?.panels === 1, actions:data?.actions === 1,
        age:data && Math.max(0, Math.round(now() - timestamp)), joined:data?.players.length ?? 0};
    },
    release:seat => Promise.all([panels.release(seat),commands.release(seat)]),
    generation:seat => current()?.players.find(p => p.seat === seat)?.generation,
    act:commands.act,
    async close() {
      closed = true;
      clearInterval(timer);
      await pending?.catch(() => {});
      await Promise.all([panels.close(),commands.close()]);
      try {
        if (await readFile(flag, 'utf8') === owner) await unlink(flag);
      } catch (e) { if (e.code !== 'ENOENT') throw e; }
    }
  };
}
