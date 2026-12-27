import { randomBytes, randomInt } from 'node:crypto';
import { networkInterfaces } from 'node:os';
import { createServer } from 'node:http';
import { readFile, stat } from 'node:fs/promises';
import { extname, join, resolve, sep } from 'node:path';
import { fileURLToPath } from 'node:url';
import { setTimeout as sleep } from 'node:timers/promises';
import { matrix, qrSvg } from './pair-qr.mjs';

const here = fileURLToPath(new URL('.', import.meta.url));
const publicRoot = resolve(here, '../public');
const apk = resolve(here, '../dist/CouchCompanion.apk');
const loopback = '127.0.0.1';
const seats = [1, 2, 3, 4];
const secret = () => randomBytes(24).toString('base64url');
const validActionId = id => typeof id === 'string' && /^[0-9a-f]{32}$/.test(id);
const noReceipt = {ok:false, uncertain:true, message:'No confirmation. Check the game before issuing another command.'};
const types = {
  '.html':'text/html; charset=utf-8', '.css':'text/css; charset=utf-8',
  '.js':'text/javascript; charset=utf-8', '.mjs':'text/javascript; charset=utf-8',
  '.svg':'image/svg+xml', '.png':'image/png', '.webp':'image/webp',
  '.jpg':'image/jpeg', '.ico':'image/x-icon', '.woff2':'font/woff2',
  '.json':'application/json', '.webmanifest':'application/manifest+json',
  '.apk':'application/vnd.android.package-archive'
};

function isPrivate(ip) {
  return /^(10\.|192\.168\.|172\.(1[6-9]|2\d|3[01])\.)/.test(ip);
}
export function localAddresses() {
  const virtual = /vpn|virtual|vethernet|docker|wsl|hyper-v|tap[- ]|tun[- ]|vmware|tailscale|bluetooth/i;
  return Object.entries(networkInterfaces()).sort(([a],[b]) => Number(virtual.test(a))-Number(virtual.test(b)))
    .flatMap(([,items]) => items.filter(n => n.family === 'IPv4' && !n.internal && isPrivate(n.address)).map(n => n.address));
}

function fail(status, message) {
  throw Object.assign(new Error(message), { status });
}

async function body(req) {
  if (!/^application\/json(?:\s*;|$)/i.test(req.headers['content-type'] || ''))
    fail(415, 'Use a JSON request.');
  let bytes = 0;
  const chunks = [];
  for await (const chunk of req) {
    if ((bytes += chunk.length) > 8192) fail(413, 'Request too large.');
    chunks.push(chunk);
  }
  let value;
  try { value = JSON.parse(Buffer.concat(chunks).toString()); }
  catch { fail(400, 'Invalid JSON.'); }
  if (!value || Array.isArray(value) || typeof value !== 'object') fail(400, 'Expected a JSON object.');
  return value;
}

function json(res, value, status = 200) {
  res.writeHead(status, {'Content-Type':'application/json; charset=utf-8'});
  res.end(JSON.stringify(value));
}

function panelSelection(url) {
  const params = new URLSearchParams(url.slice(url.indexOf('?') + 1));
  const page = params.get('page'), item = params.get('item');
  const menu = params.get('menu') ?? '0', goals = params.get('goals') ?? '';
  const shown = params.get('shown');
  if (shown !== null && (menu !== '1' || !/^[1-9]\d{0,9}$/.test(shown) || Number(shown)>0x7fffffff))
    fail(400, 'Invalid station.');
  if (params.size !== 2 + Number(params.has('menu')) + Number(params.has('goals')) + Number(params.has('shown')) ||
      !/^(?:[0-9]|1[0-3])$/.test(menu) || !/^(?:0|[1-9]\d{0,2})$/.test(page) || Number(page) > 255 ||
      !/^(?:-1|0|[1-9]\d{0,4})$/.test(item) || Number(item) > 65535)
    fail(400, 'Invalid menu selection.');
  if (params.has('goals')) {
    const pairs = goals.split(',');
    let previous = -1;
    if (menu !== '7' || pairs.length > 15) fail(400, 'Invalid goal selection.');
    for (const pair of pairs) {
      const match = /^(0|[1-9]\d{0,4}):[1-9]\d{0,7}$/.exec(pair);
      if (!match || Number(match[1]) > 65535 || Number(match[1]) <= previous)
        fail(400, 'Invalid goal selection.');
      previous = Number(match[1]);
    }
  }
  return {page:Number(page), item:Number(item), menu:Number(menu), goals, shown:Number(shown)};
}

async function sendFile(res, path, head) {
  const mime = types[extname(path)];
  if (typeof mime !== 'string') fail(404, 'Not found.');
  const bytes = await readFile(path);
  if (path === apk) res.setHeader('Content-Disposition', 'attachment; filename="CouchCompanion.apk"');
  res.writeHead(200, {'Content-Type':mime, 'Content-Length':bytes.length});
  res.end(head ? undefined : bytes);
}

// The transport owns pairing, presence and routing, never inventory quantities.
// The game adapter resolves every action against current authoritative state.
export async function start({ game, port = 4173, lan = false, address, now = Date.now, stopSharing, onChange }) {
  const privateIps = localAddresses();
  const ip = lan ? address || privateIps[0] : loopback;
  if (lan && !privateIps.includes(ip)) throw new Error('Choose a private LAN IPv4 adapter with --lan --address <IP>.');
  const sessions = new Map(), failures = new Map();
  let invitation, phoneUrl, timer, lastStatus, closed=false;
  let rosterSeen = false, inviteRevision = 0;
  const servers = [];
  function invitationUrl() { return phoneUrl + '/#pair=' + invitation.token; }
  const bits = url => matrix(url).map(row => row.map(Number).join('')).join('');
  const permissions = () => seats.map(seat => Number(invitation?.seat === seat ?
    invitation.allow : sessions.get(seat)?.actions === true)).join('');
  function statusLine() {
    const digits = seats.map(seat => !sessions.has(seat) ? 0 : sessions.get(seat).online ? 1 : 2).join('');
    const grant = '\nPERMS ' + permissions();
    if (!invitation) return 'STATUS ' + digits + ' 0 000000 0 -' + grant;
    const seconds = Math.max(0, Math.ceil((invitation.until-now()) / 1000));
    invitation.bits ??= bits(invitationUrl());
    return ['STATUS',digits,invitation.seat,invitation.code,seconds,invitation.bits].join(' ') + grant;
  }
  const statusKey = () => statusLine().split(' ').slice(1,4).join(' ') + permissions();
  function notify() {
    if (!onChange || closed || !timer) return;
    const key = statusKey();
    if (key !== lastStatus) { lastStatus = key; onChange(statusLine()); }
  }
  function differentPlayer(binding, seat) {
    const world = game.world?.();
    const current = game.generation?.(seat);
    if (world && binding.world && world !== binding.world) return true;
    if (current !== undefined && binding.generation !== undefined && current !== binding.generation) return true;
    binding.generation ??= current;
    binding.world ??= world;
    return false;
  }

  function release(seat) {
    const session = sessions.get(seat);
    if (!session) return;
    sessions.delete(seat);
    if (session.online) return game.release?.(seat);
  }
  function sweep() {
    const t = now();
    if (!rosterSeen && game.diagnostics?.().health === 'ready') rosterSeen = true;
    if (invitation && (invitation.until <= t || differentPlayer(invitation,invitation.seat))) invitation = null;
    for (const [seat, session] of sessions) {
      if (differentPlayer(session,seat)) {
        release(seat);
        continue;
      }
      if (session.online && t - session.last >= 2000 && !(session.actionUntil > t)) {
        session.online = false;
        game.release?.(seat);
      }
      if (t - session.last >= 15 * 60_000) release(seat);
    }
    for (const [client, entry] of failures) if (t >= entry.until) failures.delete(client);
    notify();
  }
  function identify(req) {
    for (const [seat, session] of sessions) {
      if (req.headers.authorization === 'Bearer ' + session.token) {
        if (!session.online && !game.live && game.snapshot(seat).mode === 'tv')
          game.act(seat, {type:'mode',mode:'dashboard',revision:game.snapshot(seat).revision});
        session.online = true;
        session.last = now();
        notify();
        return seat;
      }
    }
    fail(401, 'Pair this phone again on the PC.');
  }
  function exchange(value, client) {
    const attempts = failures.get(client) || { count:0, until:now() + 60_000 };
    if (attempts.count >= 8) fail(429, 'Too many attempts. Try again in a minute.');
    if (!invitation || !(invitation.token === value.token || invitation.code === value.code)) {
      attempts.count++;
      failures.set(client, attempts);
      fail(401, 'Invalid or expired pairing code. Check the PC.');
    }
    failures.delete(client);
    // A code may be redeemed during a brief export gap. Keep the identity
    // already reviewed on the TV or PC even when no snapshot is available.
    const { seat, allow, generation, world } = invitation;
    invitation = null;
    const token = secret();
    if (!game.live && game.snapshot(seat).mode === 'tv')
      game.act(seat, {type:'mode',mode:'phone',revision:game.snapshot(seat).revision});
    sessions.set(seat, {token, last:now(), paired:now(), online:true, generation, world,
      pairId:secret(), actions:allow, permission:0, receipts:new Map()});
    notify();
    return { seat, token };
  }
  async function control(path,{seat,pairId,allow,inviteId}) {
    sweep();
    if (closed || !seats.includes(seat)) fail(400, 'Unknown seat.');
    const session = sessions.get(seat);
    if (pairId !== undefined && session?.pairId !== pairId) fail(409, 'This pairing changed. Check the player again.');
    if (path === '/host/invite') {
      if (session) fail(409, 'Disconnect this phone first.');
      if (allow !== undefined && typeof allow !== 'boolean') fail(400,'Invalid permission.');
      const actions = !!game.live && (allow ?? !!game.actionMode);
      const revision = ++inviteRevision;
      if (actions && !rosterSeen && game.diagnostics) {
        // The helper can start before the first export. Wait inside the TV
        // command timeout, but never wait for a later occupant of an empty seat.
        const deadline = performance.now() + 1800;
        while (!rosterSeen && !closed && revision === inviteRevision && performance.now() < deadline) {
          await sleep(50);
          sweep();
        }
        if (closed || revision !== inviteRevision || sessions.has(seat))
          fail(409, 'Pairing changed. Check the player again.');
      }
      const generation = game.generation?.(seat);
      if (actions && generation === undefined) fail(409, 'Join on the TV before allowing actions.');
      invitation = { seat, token:secret(), code:String(randomInt(100000,1000000)), until:now()+120_000,
        allow:actions, inviteId:secret(), generation, world:game.world?.() };
    } else if (path === '/host/access') {
      if (!session || !game.live || !pairId || typeof allow !== 'boolean') fail(400,'Choose a paired phone.');
      if (allow && game.generation?.(seat) === undefined) fail(409, 'Join on the TV before allowing actions.');
      if (session.actions !== allow) {
        session.actions = allow;
        session.permission++;
        if (!allow) await game.cancelAction?.(seat);
      }
    } else {
      if (inviteId !== undefined && invitation?.inviteId !== inviteId) fail(409,'This invitation changed.');
      ++inviteRevision;
      if (invitation?.seat === seat) invitation = null;
      if (path === '/host/revoke') await release(seat);
    }
    notify();
  }
  async function parentCommand(line) {
    if (line === 'INSTALL') {
      const available = await stat(apk).then(f => f.isFile(), () => false);
      return 'INSTALL ' + (available ? bits(phoneUrl + '/CouchCompanion.apk') : '-');
    }
    const match = /^(PAIR|ACCESS|REVOKE|CANCEL) ([1-4])(?: ([01]))?$/.exec(line);
    if (!match) return;
    const [,op,value,bit] = match, seat = Number(value);
    const routes = {PAIR:'invite',ACCESS:'access',CANCEL:'cancel',REVOKE:'revoke'};
    if ((op==='ACCESS' && bit===undefined) || ((op==='CANCEL'||op==='REVOKE') && bit!==undefined))
      return statusLine();
    const before = lastStatus;
    await control('/host/'+routes[op],{seat, allow:bit===undefined ? undefined : bit==='1',
      pairId:op==='ACCESS' ? sessions.get(seat)?.pairId : undefined});
    // On unchanged state (e.g. cancelling a just-consumed code), acknowledge
    // the actual seat state too. A changed state was already sent by notify.
    if (before===lastStatus) return statusLine();
  }
  async function panel() {
    const available = await stat(apk).then(f => f.isFile(), () => false);
    return {
      phoneUrl, lan, live:!!game.live, actions:!!game.actionMode, apk:available, managed:!!stopSharing,
      source:game.diagnostics?.(), seats:seats.map(seat => {
        const session = sessions.get(seat);
        const color = game.color?.(seat);
        return {seat, status:!session ? 'free' : session.online ? 'online' : 'away',
          color:/^#[0-9a-f]{6}$/i.test(color) ? color : undefined, job:game.job?.(seat),
          activity:session?.online && now()-session.activityAt<2200 ? session.activity : undefined,
          pairId:session?.pairId, actions:session?.actions, lastSeen:session && Math.floor((now()-session.last)/1000),
          waiting:!!game.live && game.generation(seat) === undefined};
      }),
      invitation:invitation && {
        seat:invitation.seat, code:invitation.code, allow:invitation.allow, inviteId:invitation.inviteId,
        url:invitationUrl(), seconds:Math.ceil((invitation.until - now()) / 1000)
      }
    };
  }
  async function handle(req, res) {
    const { method, socket } = req;
    const host = socket.localAddress + ':' + socket.localPort;
    const local = socket.localAddress === loopback && socket.remoteAddress === loopback;
    if (req.headers.host !== host && !(local && req.headers.host === 'localhost:' + socket.localPort))
      fail(403, 'Use the address shown on the PC.');
    if (!local && !isPrivate(socket.remoteAddress)) fail(403, 'Private networks only.');
    if (req.headers.origin && req.headers.origin !== 'http://' + req.headers.host)
      fail(403, 'Open the companion directly.');
    if (!req.url.startsWith('/') || req.url.startsWith('//')) fail(400, 'Invalid path.');
    const path = req.url.split('?')[0];
    const get = method === 'GET';
    if (path === '/host' || path.startsWith('/host/')) {
      if (!local || (req.headers['sec-fetch-site'] && !['none','same-origin'].includes(req.headers['sec-fetch-site'])))
        fail(403, 'Pair on the host PC.');
      if (get && path === '/host') return sendFile(res, join(here, 'host.html'));
      if (get && path === '/host/main.js') return sendFile(res, join(here, 'host.js'));
      if (get && path === '/host/main.css') return sendFile(res, join(here, 'host.css'));
      if (get && path === '/host/panel') return json(res, await panel());
      if (get && path === '/host/qr.svg') {
        const install = req.url === '/host/qr.svg?install';
        if (!install && !invitation) fail(410, 'Pairing code expired.');
        res.writeHead(200, {'Content-Type':'image/svg+xml'});
        return res.end(qrSvg(phoneUrl + (install ? '/CouchCompanion.apk' : '/#pair=' + invitation.token)));
      }
      if (method === 'POST' && path === '/host/stop' && stopSharing) {
        await body(req);
        res.once('finish', () => setImmediate(stopSharing));
        return json(res,{ok:true});
      }
      if (method === 'POST' && ['/host/invite','/host/revoke','/host/cancel','/host/access'].includes(path)) {
        await control(path,await body(req));
        return json(res, await panel());
      }
      fail(404, 'Not found.');
    }

    if (method === 'POST' && path === '/api/pair') {
      const value = await body(req);
      sweep();
      return json(res, exchange(value, socket.remoteAddress));
    }
    if (path.startsWith('/api/')) {
      const value = method === 'POST' && path === '/api/action' ? await body(req) : null;
      sweep();
      const seat = identify(req);
      if (get && path === '/api/state') {
        const session = sessions.get(seat);
        const state = game.snapshot(seat,session.actions);
        const id = new URL(req.url,'http://localhost').searchParams.get('receipt');
        if (game.live && validActionId(id)) {
          const entry = session.receipts.get(id);
          state.actionReceipt = {id,...(entry ? entry.result ?? {pending:true} : noReceipt)};
        }
        return json(res, state);
      }
      if (get && path === '/api/panel') {
        const selection = panelSelection(req.url);
        const session = sessions.get(seat);
        const authorized = () => sessions.get(seat) === session && session.online && !res.destroyed;
        const bytes = game.live && await game.panel?.(seat, {
          ...selection, shown:session.actions ? selection.shown : 0, generation:session.generation, since:session.paired, authorized
        });
        sweep();
        if (!authorized()) fail(401, 'Pair this phone again on the PC.');
        if (!bytes) return res.writeHead(204).end();
        session.activity = selection.menu;
        session.activityAt = now();
        res.writeHead(200, {'Content-Type':'image/png', 'Content-Length':bytes.length});
        return res.end(bytes);
      }
      if (method === 'POST' && path === '/api/unpair') {
        await release(seat);
        notify();
        return json(res, {ok:true});
      }
      if (value) {
        if (typeof value.type !== 'string' || !Number.isSafeInteger(value.revision))
          fail(400, 'Expected a menu action and revision.');
        const session = sessions.get(seat);
        const paired = () => sessions.get(seat) === session && session.online;
        const authorized = () => paired() && !res.destroyed;
        const permission = session.permission;
        const permitted = () => paired() && session.permission === permission;
        let result;
        if (game.live && validActionId(value.requestId)) {
          if (session.receipts.has(value.requestId)) {
            result = {ok:false,message:'Already sent. Check the original result.'};
          } else {
            const outcome = game.act(seat, value, {generation:session.generation, allow:session.actions,
              authorized:() => authorized() && permitted(), current:permitted});
            const entry = {result:outcome};
            if (outcome?.then) {
              entry.result = null;
              session.receipts.set(value.requestId,entry);
              if (session.receipts.size > 32) session.receipts.delete(session.receipts.keys().next().value);
              session.actionUntil = now()+4000;
              try {
                entry.result = await outcome;
              } catch {
                entry.result = noReceipt;
              } finally {
                session.actionUntil = 0;
                if (authorized()) session.last = now();
              }
            }
            result = entry.result;
          }
        } else {
          result = await game.act(seat, value, {generation:session.generation, allow:session.actions,
            authorized:() => authorized() && permitted()});
        }
        sweep();
        if (res.destroyed) return;
        if (!authorized()) fail(401, 'Pair this phone again on the PC.');
        return json(res, {...result, state:game.snapshot(seat,session.actions)});
      }
      fail(404, 'Not found.');
    }
    if (!get && method !== 'HEAD') fail(405, 'Method not allowed.');
    if (path === '/CouchCompanion.apk') return sendFile(res, apk, method === 'HEAD');
    if (!/^\/[a-zA-Z0-9._/-]*$/.test(path) || path.split('/').some(s => s.startsWith('.')))
      fail(404, 'Not found.');
    const file = resolve(publicRoot, path === '/' ? 'index.html' : path.slice(1));
    if (!file.startsWith(publicRoot + sep)) fail(404, 'Not found.');
    return sendFile(res, file, method === 'HEAD');
  }

  function listen(bind, n) {
    const server = createServer({requestTimeout:10000,headersTimeout:7000}, (req,res) => {
      res.setHeader('Cache-Control', 'no-store');
      res.setHeader('Referrer-Policy', 'no-referrer');
      res.setHeader('X-Content-Type-Options', 'nosniff');
      res.setHeader('Cross-Origin-Resource-Policy', 'same-origin');
      res.setHeader('Content-Security-Policy', "default-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' data: blob:; object-src 'none'; base-uri 'none'; frame-ancestors 'none'");
      sweep();
      handle(req,res).catch(error => {
        if (res.headersSent) return res.destroy();
        if (['ENOENT','EISDIR','ENOTDIR'].includes(error.code)) return json(res,{message:'Not found.'},404);
        if (!error.status) console.error(error);
        json(res,{message:error.status ? error.message : 'Companion unavailable.'},error.status || 500);
      });
    });
    servers.push(server);
    return new Promise((accept,reject) => {
      server.once('error', reject);
      server.listen(n,bind,() => accept(server.address().port));
    });
  }
  function close() {
    closed=true;
    clearInterval(timer);
    sessions.forEach((_, seat) => release(seat));
    return Promise.all(servers.map(server => new Promise(resolve => {
      server.close(() => resolve());
      server.closeAllConnections();
    })));
  }
  try {
    port = await listen(loopback, port);
    phoneUrl = 'http://' + ip + ':' + port;
    if (lan) await listen(ip, port);
    lastStatus = statusKey();
    timer = setInterval(sweep, 250).unref();
    return { url:'http://' + loopback + ':' + port, phoneUrl, close, parentCommand, statusLine };
  } catch (error) {
    await close();
    throw error;
  }
}
