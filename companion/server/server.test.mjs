import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { mkdtemp, readFile, rm, stat, writeFile, utimes } from 'node:fs/promises';
import { setTimeout as sleep } from 'node:timers/promises';
import { join } from 'node:path';
import { tmpdir } from 'node:os';
import { matrix } from './pair-qr.mjs';
import { createLive } from './live.mjs';
import { start } from './server.mjs';
import { createDemo } from '../public/demo.js';

// Stop the HTTP host, then drain the live bridge before removing the
// directory. A pending panel release can otherwise race rm on Windows.
const cleanups = new WeakMap();
function cleanup(t, task) {
  if (!cleanups.has(t)) {
    const stack = [];
    cleanups.set(t, stack);
    t.after(async () => {
      const errors = [];
      for (const close of stack.reverse()) {
        try { await close(); } catch (error) { errors.push(error); }
      }
      if (errors.length) throw new AggregateError(errors, 'Fixture cleanup failed');
    });
  }
  cleanups.get(t).push(task);
}

async function setup(t, game = createDemo()) {
  let time = Date.now();
  const host = await start({game,port:0,now:() => time});
  cleanup(t, () => host.close());
  function request(path, data, token, headers = {}, signal) {
    return fetch(host.url + path, {
      method:data === undefined ? 'GET' : 'POST',
      headers:{'Content-Type':'application/json',...token && {Authorization:'Bearer ' + token},...headers},
      body:JSON.stringify(data), signal
    });
  }
  async function get(path, data, token) {
    const res = await request(path, data, token);
    const parsed = await res.json();
    assert.equal(res.status,200,parsed.message);
    return parsed;
  }
  async function pair(seat) {
    const {invitation} = await get('/host/invite', {seat});
    const result = await get('/api/pair', {code:invitation.code});
    assert.equal(result.seat,seat);
    return result.token;
  }
  return {request, get, pair, parentCommand:host.parentCommand, advance:ms => {time += ms}};
}

test('QR modules match the reference version 4-L symbol, mask 0', () => {
  const symbol = matrix('http://192.168.1.1:4173/#pair=abcd');
  // Validated against the QRCode encoder from qrcode-terminal with the same mask.
  assert.equal(createHash('sha256').update(JSON.stringify(symbol)).digest('hex'),
    '87ec05bd8ff05ae078e6bc5fa2f77256ab4958f29ed18364022c62c5a88e0823');
  assert.throws(() => matrix('x'.repeat(79)));
});

test('each invitation accepts one device, expires and rotates independently of sessions',async t => {
  const {request,get,pair,advance} = await setup(t);
  const a = (await get('/host/invite',{seat:1})).invitation;
  assert.equal((await request('/host/qr.svg')).headers.get('Content-Type'),'image/svg+xml');
  const token = new URLSearchParams(new URL(a.url).hash.slice(1)).get('pair');
  const first = await get('/api/pair',{token});
  assert.equal(first.seat,1);
  assert.notEqual(first.token,token);
  assert.equal((await request('/api/pair',{code:a.code})).status,401);
  assert.equal((await request('/host/invite',{seat:1})).status,409);
  const b = (await get('/host/invite',{seat:2})).invitation;
  advance(120_000);
  assert.equal((await request('/api/pair',{code:b.code})).status,401);
  const second = await pair(2);
  assert.notEqual(first.token,second);
  await get('/host/revoke',{seat:1});
  assert.equal((await request('/api/state',undefined,first.token)).status,401);
  assert.equal((await get('/api/state',undefined,second)).seat,2);
  await get('/api/unpair',{},second);
  assert.equal((await request('/api/state',undefined,second)).status,401);
});

test('host is same-origin only, paths and unauthorized requests cannot read private data', async t => {
  const {request} = await setup(t);
  assert.equal((await request('/host')).status,200);
  assert.equal((await request('/host/main.js')).status,200);
  assert.equal((await request('/host/panel',undefined,null,{Origin:'https://example.com'})).status,403);
  assert.equal((await request('/host/invite',{seat:5})).status,400);
  assert.equal((await request('/host/invite',{seat:1},null,{'Content-Type':'text/plain'})).status,415);
  assert.equal((await request('/api/pair',{token:'X'.repeat(9000)})).status,413);
  assert.equal((await request('/api/state')).status,401);
  assert.equal((await request('/api/action',{},'invalid')).status,401);
  assert.equal((await request('/server/start.mjs')).status,404);
  assert.equal((await request('/..%2fserver%2fstart.mjs')).status,404);
  const font = await request('/fonts/nunito.woff2');
  assert.equal(font.headers.get('Content-Type'),'font/woff2');
  await font.arrayBuffer();
  for (let i=0;i<8;i++) assert.equal((await request('/api/pair',{code:'wrong'})).status,401);
  assert.equal((await request('/api/pair',{code:'wrong'})).status,429);
});

test('four phones share one simulation, seat follows credential, stale actions fail and disconnect restores TV', async t => {
  const game = createDemo();
  const {get,pair,advance,request} = await setup(t,game);
  const tokens = [];
  for (let seat=1;seat<=4;seat++) tokens.push(await pair(seat));
  const read = i => get('/api/state',undefined,tokens[i]);
  const s = await read(0);
  const action = {type:'favorite',seat:2,revision:s.revision,id:'orange'};
  const result = await get('/api/action',action,tokens[0]);
  assert.equal(result.ok,true);
  assert.equal(result.state.seat,1);
  assert.equal(result.state.items.find(i=>i.id==='orange').favorite,true);
  assert.equal((await read(1)).items.find(i=>i.id==='orange').favorite,false);
  assert.equal((await get('/api/action',action,tokens[0])).ok,false);
  advance(2100);
  assert.equal((await get('/host/panel')).seats[0].status,'away');
  assert.equal(game.snapshot(1).mode,'tv');
  assert.equal((await read(0)).mode,'dashboard');
  advance(15*60_000);
  assert.equal((await request('/api/state',undefined,tokens[0])).status,401);
});

test('live mode waits, publishes only fresh seat data, rejects writes, revokes changed seats and cleans its heartbeat', async t => {
  const directory = await mkdtemp(join(tmpdir(),'couch-test-'));
  cleanup(t, () => rm(directory,{force:true,recursive:true,maxRetries:3,retryDelay:40}));
  let time = Date.now();
  const game = await createLive({directory,autoPoll:false,now:() => time});
  cleanup(t, () => game.close());
  const flag = join(directory,'enabled.flag');
  assert.ok((await stat(flag)).isFile());
  const {get,pair,request} = await setup(t,game);
  const token = await pair(3);
  const read = () => get('/api/state',undefined,token);
  assert.equal((await read()).waiting,true);
  const sample = {
    revision:10, players:[{seat:3,generation:4,hp:3,maxHp:5,energy:22,maxEnergy:90,effects:[]}],
    items:[{id:'item-55',name:'Ore',count:3,icon:'ironOre'}], recipes:[],coins:1,
    xp:3,level:2,nextXp:null,points:0,blocked:null
  };
  const path = join(directory,'state.json');
  async function publish(data) {
    await writeFile(path,data);
    await utimes(path,new Date(time),new Date(time));
    await game.refresh();
  }
  await publish('{malformed');
  assert.deepEqual((await read()).items,[]);
  await publish(JSON.stringify(sample));
  const state = await read();
  assert.equal(state.live,true);
  assert.equal(state.waiting,false);
  assert.deepEqual(state.items,sample.items);
  assert.equal(game.snapshot(1).waiting,true);
  const result = await get('/api/action',{type:'favorite',revision:10,id:'item-55'},token);
  assert.equal(result.ok,false);
  assert.deepEqual(result.state,state);
  time += 2100;
  assert.equal((await read()).waiting,true);
  assert.deepEqual((await read()).players,[]);
  sample.players[0].generation++;
  await publish(JSON.stringify(sample));
  assert.equal((await request('/api/state',undefined,token)).status,401);
  await game.close();
  await assert.rejects(() => stat(flag), {code:'ENOENT'});
});


function nativeFrame({seat = 3, generation = 41, page = 0, item = 54, width = 900,
                      height = 400, version = 1, magic = 0x50434f55} = {}) {
  const data = Buffer.alloc(32 + 900 * 400 * 4);
  [magic,generation,page,item,width,height,seat,version].forEach((value,i) => data.writeUInt32LE(value >>> 0,4*i));
  data.fill(Buffer.from([0x45, 0x39, 0xf1, 0xff]), 32);
  data.set([1,2,3,4],32);
  data.set([5,6,7,8],32+900*4);
  data.set([9,10,11,12],data.length-4);
  return data;
}

test('native panels require a current paired seat, exact frame metadata and a fresh complete image', async t => {
  const {readFile, unlink} = await import('node:fs/promises');
  const {inflateSync, crc32} = await import('node:zlib');
  const directory = await mkdtemp(join(tmpdir(),'couch-panel-test-'));
  cleanup(t, () => rm(directory,{force:true,recursive:true,maxRetries:3,retryDelay:40}));
  let time = Date.now();
  const game = await createLive({directory,autoPoll:false,now:() => time});
  cleanup(t, () => game.close());
  const {request,get,pair} = await setup(t,game);
  const a = await pair(3), b = await pair(4);
  const query = '/api/panel?page=0&item=54';
  const fetchPanel = (token=a,url=query) => request(url, undefined, token);
  const req = join(directory,'panel-3.req');
  const frame = join(directory,'panel-3.rgba');
  const flag = join(directory,'enabled.flag');
  const sample = {
    revision:22,players:[3,4].map(seat => ({seat,generation:41,hp:3,maxHp:5,energy:40,maxEnergy:90,effects:[]})),
    items:[{id:'item-54',name:'Material',count:3}],recipes:[],blocked:null
  };
  async function write(path,bytes,at = time) {
    await writeFile(path,bytes);
    await utimes(path,new Date(at),new Date(at));
  }
  async function publish() {
    await write(join(directory,'state.json'),JSON.stringify(sample));
    await game.refresh();
  }
  time = Date.now()+100;
  assert.equal((await request(query)).status,401);
  assert.equal((await fetchPanel()).status,204);
  await publish();
  for (const q of ['','item=54','page=0','page=256&item=0','page=0&item=65536','page=-1&item=54',
    'page=1e2&item=0','page=0&item=-2','page=0&item=../test','page=0&item=54&item=1','page=0&item=54&seat=4']) {
    assert.equal((await fetchPanel(a,'/api/panel?'+q)).status,400,q);
  }
  assert.equal((await fetchPanel(a,'/api/panel?page=0&item=19')).status,204);
  await assert.rejects(() => stat(req),{code:'ENOENT'});
  assert.equal((await fetchPanel()).status,204);
  assert.equal(await readFile(req,'ascii'),'1 41 0 54');
  for (const bad of [{magic:1},{generation:40},{page:1},{item:5},{width:899},{height:401},{seat:4},{version:2}]) {
    await write(frame,nativeFrame(bad));
    assert.equal((await fetchPanel()).status,204,JSON.stringify(bad));
  }
  const bytes=nativeFrame();
  await write(frame,bytes.subarray(0,bytes.length-4));
  assert.equal((await fetchPanel()).status,204);
  await write(frame,bytes,time-4000);
  assert.equal((await fetchPanel()).status,204);
  await write(frame,bytes);
  const [r,other] = await Promise.all([fetchPanel(),fetchPanel(b)]);
  assert.equal(other.status,204);
  assert.equal(r.status,200);
  assert.equal(r.headers.get('Content-Type'),'image/png');
  assert.equal(r.headers.get('Cache-Control'),'no-store');
  const png = Buffer.from(await r.arrayBuffer());
  assert.equal(png.subarray(0,8).toString('hex'),'89504e470d0a1a0a');
  assert.equal(png.readUInt32BE(16),900);
  assert.equal(png.readUInt32BE(20),400);
  const chunks = [];
  for (let i=8; i<png.length;) {
    const n=png.readUInt32BE(i);
    const type=png.toString('ascii',i+4,i+8);
    assert.equal(png.readUInt32BE(i+8+n),crc32(png.subarray(i+4,i+8+n)));
    if (type==='IDAT') chunks.push(png.subarray(i+8,i+8+n));
    i+=n+12;
  }
  const raw=inflateSync(Buffer.concat(chunks));
  assert.equal(raw.length,400*3601);
  for(let row=0; row<400; row++) {
    assert.equal(raw[row*3601],0);
    assert.deepEqual(raw.subarray(row*3601+1,row*3601+3601),bytes.subarray(row*3600+32,row*3600+3632));
  }
  await write(frame,nativeFrame({item:-1}));
  assert.equal((await fetchPanel(a,'/api/panel?page=0&item=-1')).status,200);
  assert.equal(await readFile(req,'ascii'),'1 41 0 -1');
  for (const menu of [1,2,3,4,5,6,7,8,9,10,11,12,13]) {
    const url = '/api/panel?menu=' + menu + '&page=1&item=20';
    await write(frame,nativeFrame({page:1,item:20,version:menu+1}));
    const panel = await fetchPanel(a,url);
    assert.equal(panel.status,200);
    await panel.arrayBuffer();
    assert.equal(await readFile(req,'ascii'),'2 41 1 20 ' + menu);
  }
  const goals='1:2,5:4,65535:99999999';
  const goalsQuery='/api/panel?menu=7&page=0&item=-1&goals='+encodeURIComponent(goals);
  await write(frame,nativeFrame({item:-1,version:8}));
  assert.equal((await fetchPanel(a,goalsQuery)).status,204);
  await write(frame,nativeFrame({item:-1,version:8+(crc32(Buffer.from(goals))%16777216)*256}));
  assert.equal((await fetchPanel(a,goalsQuery)).status,200);
  assert.equal(await readFile(req,'ascii'),'2 41 0 -1 7 '+goals);
  for (const suffix of ['menu=0&shown=1','menu=1&shown=-1','menu=1&shown=0','menu=1&shown=3000000000','menu=14','menu=-1','menu=01','menu=0&goals=1:2','menu=7&goals=',
      'menu=7&goals=1:3,1:4','menu=7&goals=2:2,1:2','menu=7&goals=1:0','menu=7&goals=65536:1',
      'menu=7&goals=5:100000000','menu=7&goals='+Array.from({length:16},(_,i)=>i+':1').join(',')]) {
    assert.equal((await fetchPanel(a,query+'&'+suffix)).status,400,suffix);
  }
  await write(frame,bytes);
  sample.blocked='story';
  await publish();
  assert.equal((await fetchPanel()).status,204);
  sample.blocked=null;
  await publish();
  await unlink(flag);
  assert.equal((await fetchPanel()).status,204);
  time+=2100;
  assert.equal((await fetchPanel()).status,204);
  await publish();
  assert.equal((await fetchPanel()).status,204);
  await write(frame,bytes);
  await get('/host/revoke',{seat:3});
  assert.equal((await fetchPanel()).status,401);
  await assert.rejects(() => stat(req),{code:'ENOENT'});
  await assert.rejects(() => stat(frame),{code:'ENOENT'});
  await game.close();
});

test('demo seats have no native panel and revoking a live seat suppresses a pending response',async t=>{
  const demo = await setup(t);
  const endpoint = '/api/panel?page=0&item=-1';
  const demoToken = await demo.pair(2);
  assert.equal((await demo.request(endpoint,undefined,demoToken)).status,204);
  let entered, finish;
  const waiting = new Promise(resolve => {entered=resolve});
  const ready = new Promise(resolve => {finish=resolve});
  const {request,get,pair}=await setup(t,{
    live:true,generation:()=>1,
    async panel() { entered(); await ready; return Buffer.from('removed'); }
  });
  const token=await pair(2);
  const pending=request(endpoint,undefined,token);
  await waiting;
  await get('/host/revoke',{seat:2});
  finish();
  assert.equal((await pending).status,401);
});

test('panel cleanup follows view inactivity per seat and cannot remove a newer host’s files', async t => {
  const {readFile} = await import('node:fs/promises');
  const directory = await mkdtemp(join(tmpdir(),'couch-view-test-'));
  cleanup(t, () => rm(directory,{force:true,recursive:true,maxRetries:3,retryDelay:40}));
  let time = Date.now();
  const options = {directory,autoPoll:false,now:() => time};
  const game = await createLive(options);
  cleanup(t, () => game.close());
  await assert.rejects(createLive(options),/Another live host/);
  const {request,pair,get} = await setup(t,game);
  const tokens = [null,await pair(1),await pair(2)];
  const control = join(directory,'enabled.flag');
  const mark = seat => join(directory,'panel-' + seat + '.req');
  const frame = seat => join(directory,'panel-' + seat + '.rgba');
  async function publish() {
    const path = join(directory,'state.json');
    await writeFile(path, JSON.stringify({
      revision:55, players:[1,2].map(seat => ({seat,generation:41,hp:3,maxHp:5,energy:40,maxEnergy:90,effects:[]})),
      items:[{id:'item-54',name:'Material',count:3}],recipes:[],blocked:null
    }));
    await utimes(path,new Date(time),new Date(time));
    await game.refresh();
  }
  async function view(seat) {
    await writeFile(frame(seat),nativeFrame({seat}));
    await utimes(frame(seat),new Date(time),new Date(time));
    const reply = await request('/api/panel?page=0&item=54',undefined,tokens[seat]);
    assert.equal(reply.status,200);
    await reply.arrayBuffer();
    assert.equal(await readFile(mark(seat),'ascii'),'1 41 0 54');
  }
  time=Date.now()+100;
  await publish();
  await Promise.all([view(1),view(2)]);
  time+=2400;
  await publish();
  await get('/api/state',undefined,tokens[1]);
  await view(2);
  assert.ok((await stat(frame(1))).isFile());
  time+=700;
  await publish();
  assert.equal((await get('/api/state',undefined,tokens[1])).waiting,false);
  for (const path of [mark(1),frame(1)]) await assert.rejects(stat(path),{code:'ENOENT'});
  for (const path of [mark(2),frame(2)]) assert.ok((await stat(path)).isFile());
  await view(1);
  await game.close();
  for (const path of [mark(1),frame(1),mark(2),frame(2),control]) await assert.rejects(stat(path),{code:'ENOENT'});

  await writeFile(control,'retired owner');
  await utimes(control,new Date(time-6000),new Date(time-6000));
  const resumed=await createLive(options);
  await resumed.panel(1,{generation:41,page:0,item:-1,since:0,authorized:()=>true});
  assert.equal(await readFile(mark(1),'ascii'),'1 41 0 -1');
  for (const path of [control,mark(1),frame(1)]) await writeFile(path,'other owner');
  time+=1000;
  await assert.rejects(resumed.refresh(),/Another live host/);
  await resumed.close();
  for (const path of [control,mark(1),frame(1)]) assert.equal(await readFile(path,'ascii'),'other owner');
});

test('live commands require host opt-in and native support, validate recent rows and relay a single matching ack',async t=>{
  const directory = await mkdtemp(join(tmpdir(),'couch-command-test-'));
  cleanup(t, () => rm(directory,{force:true,recursive:true,maxRetries:3,retryDelay:40}));
  let time = Date.now();
  const options = {directory,autoPoll:false,now:() => time};
  const source = join(directory,'state.json');
  const req = join(directory,'action-2.req'), ack=join(directory,'action-2.ack');
  const sourceRow={seat:2,generation:41,hp:3,maxHp:5,energy:40,maxEnergy:90,effects:[]};
  const sample = {
    revision:100,actions:1,players:[sourceRow],items:[{id:'item-54',name:'Fruit',count:3,useKind:1}],
    recipes:[{id:'item-22',name:'Soup',stations:[0,555,444,0,0]}],blocked:null,
    requests:[{name:'Goal'}],vault:[{seat:1},{seat:2}],market:[{seat:1}],lands:[{seat:2}]
  };
  const use={type:'use',quantity:1,expected:3,id:'item-54',revision:100,requestId:'a'.repeat(32)};
  async function publish(game) {
    await writeFile(source,JSON.stringify(sample));
    await utimes(source,new Date(time),new Date(time));
    await game.refresh();
  }
  async function waitForRequest() {
    for(let i=0;i<100;i++){
      const text=await readFile(req,'ascii').catch(()=>null);
      if(text) return text;
      await sleep(10);
    }
    assert.fail('No request was published.');
  }
  const readonly=await createLive(options);
  await publish(readonly);
  assert.equal(readonly.snapshot(2).actions,false);
  assert.equal((await readonly.act(2,use,{authorized:()=>true,generation:41})).ok,false);
  await assert.rejects(stat(req),{code:'ENOENT'});
  await readonly.close();

  const game=await createLive({...options,actions:true});
  cleanup(t, () => game.close());
  const {get,pair,request} = await setup(t,game);
  const token=await pair(2);
  const send=body=>get('/api/action',body,token);
  const owner=await readFile(join(directory,'enabled.flag'),'utf8');
  assert.equal((await get('/host/panel')).actions,true);
  const initial=await get('/api/state',undefined,token);
  assert.equal(initial.actions,true);
  assert.deepEqual(initial.vault,[{seat:2}]);
  assert.deepEqual(initial.market,[]);
  assert.deepEqual(initial.lands,[{seat:2}]);
  assert.deepEqual(initial.requests,[{name:'Goal'}]);
  assert.equal((await request('/api/action',use)).status,401);
  for(const bad of [{type:'move'},{revision:101},{id:'item-055'},{id:'item-65536'},{seat:1},{target:1},
      {expected:2},{quantity:2},{quantity:0},{requestId:'F'.repeat(32)},{requestId:'1'.repeat(31)},
      {id:'item-77'},{type:'craft',id:'item-22',expected:555}]) {
    assert.equal((await send({...use,...bad})).ok,false,JSON.stringify(bad));
  }
  for(const patch of [{actions:0},{blocked:'boss'},{players:[{...sourceRow,downed:true}]},
      {players:[{...sourceRow,hp:0}]},{items:[{...sample.items[0],useKind:4}]},
      {items:[{...sample.items[0],count:2}]},{items:[{...sample.items[0],remembered:true}]}]){
    const saved={...sample};
    Object.assign(sample,patch);
    sample.revision++; await publish(game);
    if(!sample.actions)assert.equal(game.snapshot(2).actions,false);
    assert.equal((await send({...use,revision:sample.revision})).ok,false);
    Object.assign(sample,{...saved,revision:sample.revision});
  }
  await assert.rejects(stat(req),{code:'ENOENT'});
  sample.revision=120;time+=200;await publish(game);
  sample.revision=121;time+=350;await publish(game);
  const command={...use,revision:120};
  const first=send(command);
  assert.equal(await waitForRequest(),'1 41 120 '+use.requestId+' 1 54 3 '+owner);
  const craft={...use,requestId:'b'.repeat(32),type:'craft',id:'item-22',revision:121,expected:444};
  assert.equal((await send(craft)).ok,false);
  await writeFile(ack,'1 41 '+craft.requestId+' 1 Incorrect stale reply');
  await sleep(90);
  assert.ok((await stat(req)).isFile());
  await writeFile(ack,'1 41 '+use.requestId+' 1 Fruit used. Énergie +8\n');
  const done=await first;
  assert.equal(done.ok,true);
  assert.equal(done.message,'Fruit used. Énergie +8');
  await assert.rejects(stat(req),{code:'ENOENT'});
  await assert.rejects(stat(ack),{code:'ENOENT'});
  assert.equal((await send(craft)).ok,false);
  time+=450;
  assert.equal((await send(command)).ok,false);
  const second=send(craft);
  assert.equal(await waitForRequest(),'1 41 121 '+craft.requestId+' 2 22 444 '+owner);
  await writeFile(ack,'1 41 '+craft.requestId+' 0 Station busy.');
  const rejected=await second;
  assert.equal(rejected.ok,false);
  assert.equal(rejected.message,'Station busy.');
  time+=1900;
  sample.revision=150;await publish(game);
  const third={...command,requestId:'d'.repeat(32)};
  assert.equal((await send(third)).ok,false);
  const cancelled=request('/api/action',{...third,revision:150},token);
  await waitForRequest();
  await get('/host/revoke',{seat:2});
  assert.equal((await cancelled).status,401);
  await assert.rejects(stat(req),{code:'ENOENT'});
});

test('a lost action response can be read by the same pairing without writing the command again', async t => {
  const directory = await mkdtemp(join(tmpdir(),'couch-receipt-test-'));
  cleanup(t, () => rm(directory,{force:true,recursive:true,maxRetries:3,retryDelay:40}));
  const game = await createLive({directory,autoPoll:false,actions:true});
  cleanup(t, () => game.close());
  const players = [1,4].map(seat => ({seat,generation:seat+40,hp:3,maxHp:5,energy:40,maxEnergy:90,effects:[]}));
  const item = {id:'item-54',name:'Fruit',count:1,useKind:1};
  const publish = async (revision, count) => {
    await writeFile(join(directory,'state.json'),JSON.stringify({
      revision,actions:1,players,items:[{...item,count}],recipes:[]
    }));
    await game.refresh();
  };
  await publish(1,1);
  const {get,pair,request} = await setup(t,game);
  const [phone,other] = [await pair(1),await pair(4)];
  const use = {type:'use',quantity:1,expected:1,id:item.id,revision:1,requestId:'a'.repeat(32)};
  const receipt = '/api/state?receipt='+use.requestId;
  const stopped = new AbortController();
  const submitted = request('/api/action',use,phone,{},stopped.signal);
  const disconnected = assert.rejects(submitted,{name:'AbortError'});
  const req = join(directory,'action-1.req');
  let command;
  for (let i=0;i<100&&!command;i++) {
    await sleep(10);
    command = await readFile(req,'ascii').catch(()=>null);
  }
  assert.ok(command?.includes(use.requestId));
  assert.deepEqual((await get(receipt,undefined,phone)).actionReceipt,{id:use.requestId,pending:true});
  assert.equal((await get(receipt,undefined,other)).actionReceipt.uncertain,true);
  assert.equal((await get('/api/action',use,phone)).ok,false);
  assert.equal(await readFile(req,'ascii'),command);

  stopped.abort();
  await disconnected;
  // The game commits and exports the new count after the response socket is lost.
  await publish(2,0);
  await writeFile(join(directory,'action-1.ack'),'1 41 '+use.requestId+' 1 Fruit used.');
  let state;
  for (let i=0;i<100;i++) {
    state = await get(receipt,undefined,phone);
    if (!state.actionReceipt.pending) break;
    await sleep(10);
  }
  assert.deepEqual(state.actionReceipt,{id:use.requestId,ok:true,message:'Fruit used.'});
  assert.equal(state.items[0].count,0);
  assert.equal((await get('/api/action',{...use,revision:2},phone)).ok,false);
  await assert.rejects(stat(req),{code:'ENOENT'});
  await assert.rejects(stat(join(directory,'action-4.req')),{code:'ENOENT'});
  assert.equal((await get(receipt,undefined,other)).actionReceipt.uncertain,true);
  await get('/host/revoke',{seat:1});
  assert.equal((await request(receipt,undefined,phone)).status,401);
  assert.equal((await get(receipt,undefined,await pair(1))).actionReceipt.uncertain,true);
});

test('embedded host answers the game pipe, detects only its parent, exits on EOF or PC stop', {timeout:14000}, async t=>{
  const {spawn}=await import('node:child_process');
  const {createServer}=await import('node:net');
  const {createInterface}=await import('node:readline');
  const {fileURLToPath}=await import('node:url');
  const {once}=await import('node:events');
  for (const browserStop of [false,true]) {
    const directory=await mkdtemp(join(tmpdir(),'couch-parent-test-'));
    cleanup(t, () => rm(directory,{force:true,recursive:true,maxRetries:3,retryDelay:40}));
    const listener=createServer();
    listener.listen(0,'127.0.0.1');
    await once(listener,'listening');
    const port=listener.address().port;
    await new Promise(resolve=>listener.close(resolve));
    const child=spawn(process.execPath,[fileURLToPath(new URL('./start.mjs',import.meta.url)),
      '--live','--actions','--parent',String(process.pid),'--port',String(port)],
      {windowsHide:true,stdio:'pipe',env:{...process.env,LOCALAPPDATA:directory}});
    const exit=once(child,'exit');
    let err='';
    child.stderr.on('data',d=>err+=d);
    const lines=createInterface({input:child.stdout})[Symbol.asyncIterator]();
    const next=async ()=>(await lines.next()).value;
    try {
      const url='http://127.0.0.1:'+port;
      assert.equal(await next(),'READY '+url);
      assert.equal(await next(),'STATUS 0000 0 000000 0 -');
      assert.equal(await next(),'PERMS 0000');
      child.stdin.write('PAIR 2 0\r\n');
      const code=await next();
      assert.equal(await next(),'PERMS 0000');
      assert.match(code,/^STATUS 0000 2 [1-9]\d{5} 1[12]\d [01]{1089}$/);
      const data=await fetch(url+'/host/panel').then(r=>r.json());
      assert.equal(data.managed,true);
      assert.equal(data.source.health,'waiting');
      assert.equal(code.split(' ')[3],data.invitation.code);
      assert.equal(code.split(' ')[5],matrix(data.invitation.url).flat().map(Number).join(''));
      const post=(path,value)=>fetch(url+path,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(value)});
      const reply=await post('/api/pair',{code:data.invitation.code});
      assert.equal(reply.status,200);
      assert.equal(await next(),'STATUS 0100 0 000000 0 -');
      assert.equal(await next(),'PERMS 0000');
      // A waiting device may pair to view menus, but granting actions
      // requires a current roster from the game that owns the pipe.
      child.stdin.write('ACCESS 2 1\n');
      assert.equal(await next(),'STATUS 0100 0 000000 0 -');
      assert.equal(await next(),'PERMS 0000');
      const state={
        producerPid:process.pid,worldSession:'f'.repeat(32),panels:1,actions:1,revision:1,
        players:[1,2,3].map(seat=>({seat,generation:seat,hp:3,maxHp:5,energy:40,maxEnergy:90,effects:[]})),
        items:[],recipes:[],blocked:'settings'
      };
      await writeFile(join(directory,'ForagerCouch','Companion','state.json'),JSON.stringify(state));
      for (let i=0;i<60;i++) {
        const panel=await fetch(url+'/host/panel').then(r=>r.json());
        if (panel.source.health==='ready') break;
        await new Promise(resolve=>setTimeout(resolve,15));
      }
      child.stdin.write('ACCESS 2 1\nCANCEL 2\nACCESS 2 0\nREVOKE 2\nPAIR 3 1\nCANCEL 3\nINSTALL\n');
      assert.equal(await next(),'STATUS 0100 0 000000 0 -');
      assert.equal(await next(),'PERMS 0100');
      assert.equal(await next(),'STATUS 0100 0 000000 0 -');
      assert.equal(await next(),'PERMS 0100');
      assert.equal(await next(),'STATUS 0100 0 000000 0 -');
      assert.equal(await next(),'PERMS 0000');
      assert.equal(await next(),'STATUS 0000 0 000000 0 -');
      assert.equal(await next(),'PERMS 0000');
      assert.match(await next(),/^STATUS 0000 3 [1-9]\d{5} 1[12]\d [01]{1089}$/);
      assert.equal(await next(),'PERMS 0010');
      assert.equal(await next(),'STATUS 0000 0 000000 0 -');
      assert.equal(await next(),'PERMS 0000');
      assert.match(await next(),/^INSTALL ([01]{1089}|-)$/);
      if (browserStop) assert.equal((await post('/host/stop',{})).status,200);
      else child.stdin.end();
      const [result]=await exit;
      assert.equal(result,0,err);
      await assert.rejects(stat(join(directory,'ForagerCouch','Companion','enabled.flag')),{code:'ENOENT'});
    } finally {child.stdin.end();}
  }
});

test('Alpha 11 sessions survive transient loss but reject wrong-process, stale and previous-world data',async t=>{
  const directory=await mkdtemp(join(tmpdir(),'couch-world-test-'));
  cleanup(t, () => rm(directory,{force:true,recursive:true,maxRetries:3,retryDelay:40}));
  let time=Date.now();
  const game=await createLive({directory,autoPoll:false,now:()=>time,parentPid:451});
  cleanup(t, () => game.close());
  const {request,get,pair}=await setup(t,game);
  const a=await pair(1);
  const read=()=>get('/api/state',undefined,a);
  const query='/api/panel?page=0&item=-1';
  const world={
    panels:1,actions:1,worldSession:'d'.repeat(32),producerPid:451,
    revision:1,players:[{seat:1,generation:2,hp:3,maxHp:5,energy:40,maxEnergy:90,effects:[]}],
    items:[{id:'item-9',name:'Fig',count:3,useKind:1}],recipes:[],blocked:null
  };
  async function write(name,data) {
    const path=join(directory,name);
    await writeFile(path,data);
    await utimes(path,new Date(time),new Date(time));
  }
  async function publish(fields={}) {
    await write('state.json',JSON.stringify({...world,...fields}));
    await game.refresh();
  }
  time=Date.now()+100;
  for (const fields of [{producerPid:876},{panels:0},{worldSession:undefined},{worldSession:'short'}]) {
    await publish(fields);
    assert.equal((await read()).waiting,true);
  }
  await publish();
  const state=await read();
  assert.equal(state.panels,true);
  assert.equal(state.worldSession,world.worldSession);
  assert.equal(state.producerPid,undefined);
  await write('panel-1.rgba',nativeFrame({seat:1,generation:2,item:-1}));
  assert.equal((await request(query,undefined,a)).status,200);
  time+=2100;
  await publish();
  assert.equal((await read()).waiting,true);
  await publish({revision:2});
  assert.equal((await read()).waiting,false);
  await publish({revision:1});
  assert.equal((await read()).waiting,true);
  await publish({revision:3});
  const transient=await read();
  assert.equal(transient.seat,1);
  assert.equal(transient.waiting,false);
  await publish({revision:4,players:[]});
  assert.equal((await read()).waiting,true);
  await write('panel-1.rgba',nativeFrame({seat:1,generation:2,item:-1}));
  time+=300;
  await publish({revision:5});
  assert.equal((await request(query,undefined,a)).status,204);
  await write('panel-1.rgba',nativeFrame({seat:1,generation:2,item:-1}));
  assert.equal((await request(query,undefined,a)).status,200);
  const old=await get('/host/invite',{seat:3});
  time+=100;
  await publish({revision:6,worldSession:'e'.repeat(32)});
  assert.equal((await request('/api/state',undefined,a)).status,401);
  assert.equal((await request('/api/pair',{code:old.invitation.code})).status,401);
  const next=await pair(1);
  assert.equal((await get('/api/state',undefined,next)).worldSession,'e'.repeat(32));
});

async function rosterFixture(t) {
  const directory=await mkdtemp(join(tmpdir(),'couch-roster-test-'));
  cleanup(t, () => rm(directory,{force:true,recursive:true,maxRetries:3,retryDelay:40}));
  let time=Date.now(), revision=0;
  const game=await createLive({directory,autoPoll:false,actions:true,parentPid:451,now:()=>time});
  cleanup(t, () => game.close());
  const host=await setup(t,game);
  const player=(seat,generation)=>({seat,generation,hp:3,maxHp:5,energy:40,maxEnergy:90,effects:[]});
  async function publish(generation,world='a') {
    const players=[player(1,1),player(2,2)];
    if (generation!==undefined) players.push(player(3,generation));
    const data={producerPid:451,panels:1,actions:1,revision:++revision,worldSession:world.repeat(32),
      players,items:[{id:'item-54',name:'Carrot',count:3,useKind:1}],recipes:[],blocked:null};
    const path=join(directory,'state.json');
    await writeFile(path,JSON.stringify(data));
    await utimes(path,new Date(time),new Date(time));
    await game.refresh();
    assert.equal(game.diagnostics().health,'ready');
  }
  async function stale() {
    time+=2100;
    host.advance(2100);
    await game.refresh();
    assert.equal(game.diagnostics().health,'stale');
  }
  return {...host,publish,stale,directory};
}

test('redeeming during a roster gap preserves the invited player and world',async t=>{
  const {publish,stale,get,request,directory}=await rosterFixture(t);
  for (const gap of ['missing player','stale snapshot','changed world','same player']) {
    await publish(3);
    const {invitation}=await get('/host/invite',{seat:3,allow:true});
    if (gap==='missing player') await publish(undefined);
    else await stale();
    const qr=new URLSearchParams(new URL(invitation.url).hash.slice(1)).get('pair');
    const {token}=await get('/api/pair',gap==='missing player'?{code:invitation.code}:{token:qr});
    const waiting=await get('/api/state',undefined,token);
    assert.equal(waiting.waiting,true);
    assert.equal(waiting.actions,false);
    if (gap==='same player') {
      await publish(3);
      const state=await get('/api/state',undefined,token);
      assert.equal(state.waiting,false);
      assert.equal(state.actions,true);
      await get('/api/unpair',{},token);
      continue;
    }
    if (gap==='changed world') await publish(3,'b');
    else await publish(5);
    assert.equal((await request('/api/state',undefined,token)).status,401,gap);
    const use={id:'item-54',type:'use',quantity:1,expected:3,revision:1,requestId:'a'.repeat(32)};
    assert.equal((await request('/api/action',use,token)).status,401,gap);
    await assert.rejects(stat(join(directory,'action-3.req')),{code:'ENOENT'});
  }
});

test('action invitations wait for the first export and never grant a future occupant access',async t=>{
  const {publish,stale,get,request,parentCommand}=await rosterFixture(t);
  const startup=parentCommand('PAIR 3 1');
  await publish(3);
  await startup;
  const {invitation}=await get('/host/panel');
  assert.equal(invitation.allow,true);
  const {token}=await get('/api/pair',{code:invitation.code});
  assert.equal((await get('/api/state',undefined,token)).actions,true);
  await get('/api/unpair',{},token);
  await publish(undefined);
  // Neither explicit grants nor a host started with --actions can attach
  // spending access to a player who has not joined yet.
  for (const body of [{seat:3},{seat:3,allow:true}])
    assert.equal((await request('/host/invite',body)).status,409);
  assert.equal((await get('/host/panel')).invitation,null);
  const standby=(await get('/host/invite',{seat:3,allow:false})).invitation;
  const session=await get('/api/pair',{code:standby.code});
  const pairId=(await get('/host/panel')).seats[2].pairId;
  const grant={seat:3,pairId,allow:true};
  assert.equal((await request('/host/access',grant)).status,409);
  await publish(5);
  const read=()=>get('/api/state',undefined,session.token);
  assert.equal((await read()).actions,false);
  await stale();
  assert.equal((await request('/host/access',grant)).status,409);
  assert.equal((await request('/host/invite',{seat:2,allow:true})).status,409);
  await publish(5);
  assert.equal((await read()).actions,false);
  await get('/host/access',grant);
  assert.equal((await read()).actions,true);
});

test('PC action access is isolated by session, cancellable, and reset on re-pair',async t=>{
  const directory=await mkdtemp(join(tmpdir(),'couch-access-test-'));
  cleanup(t, () => rm(directory,{force:true,recursive:true,maxRetries:3,retryDelay:40}));
  const game=await createLive({directory,autoPoll:false});
  cleanup(t, () => game.close());
  const world={
    panels:1,actions:1,worldSession:'d'.repeat(32),producerPid:451,
    revision:1,players:[1,2].map(seat=>({seat,generation:2,hp:3,maxHp:5,energy:40,maxEnergy:90,effects:[]})),
    items:[{id:'item-9',name:'Fig',count:3,useKind:1}],recipes:[],blocked:null
  };
  await writeFile(join(directory,'state.json'),JSON.stringify(world));
  await game.refresh();
  const {request,get,pair}=await setup(t,game);
  const a=await pair(1), b=await pair(2);
  const read=token=>get('/api/state',undefined,token);
  assert.equal((await read(a)).actions,false);
  const pairId=(await get('/host/panel')).seats[0].pairId;
  assert.equal((await request('/host/access',{seat:1,allow:true})).status,400);
  const grant={seat:1,pairId,allow:true};
  assert.equal((await request('/host/access',grant,a,{Origin:'https://example.com'})).status,403);
  await get('/host/access',grant);
  assert.equal((await read(a)).actions,true);
  assert.equal((await read(b)).actions,false);
  const use={id:'item-9',revision:1,expected:3,type:'use',quantity:1,requestId:'b'.repeat(32)};
  assert.equal((await get('/api/action',use,b)).ok,false);
  const response=get('/api/action',use,a);
  const req=join(directory,'action-1.req');
  for(let i=0;i<60;i++) {
    if(await stat(req).catch(()=>null)) break;
    await new Promise(resolve=>setTimeout(resolve,10));
  }
  assert.ok((await stat(req)).isFile());
  await get('/host/access',{...grant,allow:false});
  await assert.rejects(stat(req),{code:'ENOENT'});
  assert.equal((await response).ok,false);
  assert.equal((await read(a)).actions,false);
  await get('/host/access',grant);
  await get('/api/unpair',{},a);
  const replacement=await pair(1);
  assert.equal((await read(replacement)).actions,false);
  assert.equal((await request('/host/access',grant)).status,409);
});

test('embedded host stops if the player process exits with the control pipe still open', {timeout:8000}, async t=>{
  const {spawn}=await import('node:child_process');
  const {createServer}=await import('node:net');
  const {createInterface}=await import('node:readline');
  const {fileURLToPath}=await import('node:url');
  const {once}=await import('node:events');
  const directory=await mkdtemp(join(tmpdir(),'couch-exit-test-'));
  cleanup(t, () => rm(directory,{force:true,recursive:true,maxRetries:3,retryDelay:40}));
  const listener=createServer();
  listener.listen(0,'127.0.0.1');
  await once(listener,'listening');
  const port=listener.address().port;
  await new Promise(resolve=>listener.close(resolve));
  const owner=spawn(process.execPath,['-e','process.stdin.resume()'],{windowsHide:true,stdio:'pipe'});
  const ownerExit=once(owner,'exit');
  const child=spawn(process.execPath,[fileURLToPath(new URL('./start.mjs',import.meta.url)),
      '--live','--parent',String(owner.pid),'--port',String(port)],
      {windowsHide:true,stdio:'pipe',env:{...process.env,LOCALAPPDATA:directory}});
  const exit=once(child,'exit');
  const lines=createInterface({input:child.stdout})[Symbol.asyncIterator]();
  try {
    assert.equal((await lines.next()).value,'READY http://127.0.0.1:'+port);
    owner.stdin.end();
    await ownerExit;
    const timeout=setTimeout(()=>child.stdin.end(),4500);
    try {
      assert.equal((await exit)[0],0);
      assert.equal(child.stdin.writableEnded,false);
    } finally {clearTimeout(timeout);}
    await assert.rejects(stat(join(directory,'ForagerCouch','Companion','enabled.flag')),{code:'ENOENT'});
  } finally {owner.stdin.end();child.stdin.end();}
});

test('invite permissions isolate activity, running work and queued jobs by player',async t=>{
  const directory=await mkdtemp(join(tmpdir(),'couch-12-test-'));
  cleanup(t, () => rm(directory,{force:true,recursive:true,maxRetries:3,retryDelay:40}));
  const game=await createLive({directory,actions:true,autoPoll:false});
  cleanup(t, () => game.close());
  const world={
    panels:1,actions:1,worldSession:'d'.repeat(32),producerPid:451,
    revision:10,players:[1,2,3].map(seat=>({seat,color:seat===1?'#cc88dd':'#33ffaa',generation:41,hp:3,maxHp:5,energy:40,maxEnergy:90,effects:[]})),
    items:[{id:'item-54',name:'Carrot',count:3,useKind:1}],
    recipes:[{id:'item-28',name:'Soup',workProgress:58,workRemaining:42,stations:[0,34,0,0,0]}],
    jobs:[{seat:2,stationId:34,name:'Key',quantity:2,percent:-1,free:false,queued:true},
      {seat:3,free:true},{seat:1,stationId:56,name:'Coin',quantity:1,percent:-1,free:false,queued:true},
      ...Array.from({length:135},()=>({seat:1,percent:58,free:false}))],blocked:null
  };
  await writeFile(join(directory,'state.json'),JSON.stringify(world));
  await game.refresh();
  const {request,get,advance}=await setup(t,game);
  const invite=allow=>get('/host/invite',{seat:1,allow});
  assert.equal((await request('/host/invite',{seat:1,allow:'false'})).status,400);
  const pending=(await invite(true)).invitation;
  const first=(await invite(false)).invitation;
  assert.equal((await request('/host/cancel',{seat:1,inviteId:pending.inviteId})).status,409);
  assert.equal(first.allow,false);
  const session=await get('/api/pair',{code:first.code,allow:true});
  const state=await get('/api/state',undefined,session.token);
  assert.equal(state.actions,false);
  assert.ok(!Object.hasOwn(state,'language'));
  assert.equal(state.players[0].color,'#cc88dd');
  assert.equal(state.jobs.length,128);
  assert.ok(state.jobs.every(row=>row.seat===1));
  assert.deepEqual(state.jobs[0],world.jobs[2]);
  assert.equal(state.recipes[0].workProgress,58);
  assert.equal(state.recipes[0].workRemaining,42);
  await writeFile(join(directory,'panel-1.rgba'),nativeFrame({seat:1}));
  const panel=await request('/api/panel?page=0&item=54',undefined,session.token);
  assert.equal(panel.status,200);
  await panel.arrayBuffer();
  const host=await get('/host/panel');
  assert.ok(!Object.hasOwn(host.source,'language'));
  assert.equal(host.seats[0].activity,0);
  assert.equal(host.seats[0].color,'#cc88dd');
  assert.equal(host.seats[0].job.percent,58);
  assert.deepEqual(host.seats[1].job,{free:false,queued:true});
  assert.equal(host.seats[2].job.free,true);
  advance(2300);
  assert.equal((await get('/host/panel')).seats[0].activity,undefined);
  await get('/host/revoke',{seat:1,pairId:host.seats[0].pairId});
  const inviteB=(await invite(true)).invitation;
  const next=await get('/api/pair',{code:inviteB.code});
  assert.equal((await get('/api/state',undefined,next.token)).actions,true);
  await get('/host/cancel',{seat:1});
  assert.equal((await get('/api/state',undefined,next.token)).actions,true);
});
