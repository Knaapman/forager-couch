// Only run via phone-host.ps1. The copied runtime, host, user profile and
// synthetic native executable are all inside this run's private temp folder.
import assert from 'node:assert/strict'
import {spawn} from 'node:child_process'
import {once} from 'node:events'
import {existsSync} from 'node:fs'
import {readFile, rename, writeFile} from 'node:fs/promises'
import {createServer} from 'node:net'
import {resolve,join} from 'node:path'
import {createInterface} from 'node:readline'
import {setTimeout as delay} from 'node:timers/promises'
import {matrix} from './ForagerCouch.Phones/server/pair-qr.mjs'

const root=resolve('ForagerCouch.Phones')
const local=resolve('temp-profile')
assert.equal(resolve(process.env.LOCALAPPDATA),local)
assert.equal(process.execPath,join(root,'runtime','node.exe'))
const dir=join(local,'ForagerCouch','Companion')
const flag=join(dir,'enabled.flag')
assert(!existsSync(dir),'Use a fresh temp profile')
const loopback='127.0.0.1'
const net=createServer()
net.listen(0,loopback)
await once(net,'listening')
const port=net.address().port
await new Promise(resolve=>net.close(resolve))
const url='http://'+loopback+':'+port
const options={windowsHide:true,stdio:['pipe','pipe','inherit']}
const bits=value=>matrix(value).flat().map(Number).join('')

async function request(path,body,token,status=200) {
  const res=await fetch(url+path,{method:body?'POST':'GET',
    headers:{'Content-Type':'application/json',...token&&{Authorization:'Bearer '+token}},
    body:body?JSON.stringify(body):undefined,redirect:'error',signal:AbortSignal.timeout(3000)})
  assert.equal(res.status,status,path)
  return res.json()
}
async function waitFor(fn,why) {
  for(let i=0;i<60;i++) {
    if(await fn())return
    await delay(80)
  }
  throw Error(why)
}
function checkChild(file,args,cwd) {
  const child=spawn(file,args,{...options,cwd})
  const exit=once(child,'exit')
  const lines=createInterface({input:child.stdout,crlfDelay:Infinity})
  const timer=setTimeout(()=>{child.stdin.end();child.kill()},24000)
  child.once('exit',()=>clearTimeout(timer))
  child.stdin.on('error',()=>{})
  return {child,exit,lines}
}

async function native() {
  const {child,lines,exit}=checkChild(resolve('phone-host.exe'),[String(port)],process.cwd())
  let token
  const seen=[]
  try {
    for await(const line of lines) {
      const [tag,a,b]=line.split(' ')
      seen.push(tag)
      if(tag==='readonly') {
        const panel=await request('/host/panel')
        assert.equal(panel.invitation.seat,2)
        assert.equal(panel.invitation.allow,false)
        assert.equal(panel.invitation.code,a)
        assert.equal(bits(panel.invitation.url),b)
      } else if(tag==='canceled') {
        assert.equal((await request('/host/panel')).invitation,null)
        await request('/api/pair',{code:a},null,401)
        // The next invite grants Use and craft. Export the joined players
        // before the TV requests it, as the real game does during pairing.
        const state={revision:1,producerPid:child.pid,panels:1,actions:1,worldSession:'a'.repeat(32),
          players:[1,2,4].map(seat=>({seat,generation:seat,hp:3,maxHp:5,energy:42,maxEnergy:100,effects:[]})),
          items:[],recipes:[],blocked:'settings'}
        await writeFile(join(dir,'state.tmp'),JSON.stringify(state))
        await rename(join(dir,'state.tmp'),join(dir,'state.json'))
        console.log('PASS P2 focus, default view only and code cancellation')
      } else if(tag==='pair') {
        const panel=await request('/host/panel')
        assert(panel.managed && panel.live && !panel.actions && panel.apk && !panel.lan)
        assert.equal(panel.invitation.allow,true)
        assert.equal(panel.phoneUrl,url)
        assert.equal(panel.invitation.seat,4)
        assert.equal(panel.invitation.code,a)
        assert.equal(bits(panel.invitation.url),b)
        const pair=await request('/api/pair',{code:a})
        assert.equal(pair.seat,4)
        token=pair.token
        await request('/api/pair',{code:a},null,401)
        await waitFor(async()=>{
          const current=await request('/api/state',null,token)
          return current.actions && current.seat===4 && current.players.find(p=>p.seat===4)?.energy===42 && !current.producerPid
        },'live snapshot did not bind to test game PID')
        console.log('PASS native process, private pipes, P4 QR and PIN, one-time pairing and live parent PID')
      } else if(tag==='access') {
        const panel=await request('/host/panel')
        assert.equal(panel.seats[3].actions,a==='1')
        assert.equal((await request('/api/state',null,token)).actions,a==='1')
        if(a==='1')console.log('PASS in-game permission changes reached the same paired phone in both directions')
      } else if(tag==='install') {
        assert.equal(a,bits(url+'/CouchCompanion.apk'))
        const response=await fetch(url+'/CouchCompanion.apk',{redirect:'error',signal:AbortSignal.timeout(4000)})
        assert.equal(response.status,200)
        assert((await readFile(join(root,'dist','CouchCompanion.apk'))).equals(Buffer.from(await response.arrayBuffer())))
        console.log('PASS rendered installation QR and exact bundled Android download')
      } else if(tag==='revoked') {
        await request('/api/state',null,token,401)
      } else if(tag==='stopped') {
        assert(!existsSync(flag),'heartbeat left behind after stop')
      } else throw Error('Unexpected game fixture output')
      child.stdin.write('ok\n')
    }
    assert.deepEqual(await exit,[0,null])
    assert.deepEqual(seen,['readonly','canceled','pair','access','access','install','revoked','stopped'])
    assert(!existsSync(flag),'heartbeat left behind after leaving co-op')
    console.log('PASS controller cancel and confirm, token revocation, EOF shutdown, same-port restart and Leave')
  } finally {
    child.stdin.end()
    await exit
  }
}

// Keep stdin open even after the watched PID exits. This distinguishes the
// --parent watchdog from the normal EOF shutdown already exercised above.
async function parentExit() {
  const parent=checkChild(process.execPath,['-e','process.stdin.resume()'],root)
  const args=['server/start.mjs','--live','--actions','--parent',String(parent.child.pid),'--port',String(port)]
  const service=checkChild(process.execPath,args,root)
  try {
    const first=await service.lines[Symbol.asyncIterator]().next()
    assert.equal(first.value,'READY '+url)
    assert(existsSync(flag))
    // Both processes point to this freshly created test profile. The second
    // must decline to start before binding and must preserve our first host.
    const owner=await readFile(flag,'ascii')
    const contender=checkChild(process.execPath,args,root)
    const rejected=await contender.lines[Symbol.asyncIterator]().next()
    contender.child.stdin.end()
    assert.match(rejected.value,/^ERROR Another live host/)
    assert.deepEqual(await contender.exit,[1,null])
    assert.equal(await readFile(flag,'ascii'),owner)
    assert((await request('/host/panel')).managed)
    console.log('PASS second child refused to take over an active test heartbeat')
    parent.child.stdin.end()
    assert.deepEqual(await parent.exit,[0,null])
    await waitFor(()=>service.child.exitCode!==null,'host ignored parent exit')
    assert.deepEqual(await service.exit,[0,null])
    assert(!existsSync(flag),'heartbeat left behind after parent exit')
    console.log('PASS parent exit watchdog released heartbeat while input pipe was still open')
  } finally {
    service.child.stdin.end()
    parent.child.stdin.end()
    await Promise.all([service.exit,parent.exit])
  }
}
await native()
await parentExit()
