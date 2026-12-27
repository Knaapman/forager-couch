// Run by smoke.ps1 inside the unified mod. All files and network
// requests stay in the temporary fixture and loopback host.
import {spawn} from 'node:child_process'
import {once} from 'node:events'
import {join,resolve} from 'node:path'
import {writeFile,mkdtemp,stat,readFile} from 'node:fs/promises'
import {tmpdir} from 'node:os'
import {setTimeout as delay} from 'node:timers/promises'
import assert from 'node:assert/strict'
import {createLive} from '../../companion/server/live.mjs'
import {start} from '../../companion/server/server.mjs'
const folder=await mkdtemp(join(tmpdir(),'Companion-interop-'))
const directory=join(folder,'ForagerCouch','Companion')
const proc=spawn(resolve(process.argv[2]),[folder,'--simulate'],{windowsHide:true,stdio:'inherit'})
const exit=once(proc,'exit')
let host,game
async function send(path,body,token,signal){
 const res=await fetch(host.url+path,{method:body?'POST':'GET',headers:{'Content-Type':'application/json',
   ...token&&{Authorization:'Bearer '+token}},body:body?JSON.stringify(body):undefined,signal})
 assert.equal(res.status,200,path)
 return res.json()
}
async function pair(seat){
 const {invitation}=await send('/host/invite',{seat})
 return (await send('/api/pair',{code:invitation.code})).token
}
async function until(fn,ms=3500){
 const limit=Date.now()+ms
 do {if(await fn())return;await delay(85)}while(Date.now()<limit)
 throw Error('Timed out waiting for '+fn.toString())
}
try{
 await until(()=>stat(directory).then(()=>true,()=>false))
 game=await createLive({directory,actions:true,parentPid:proc.pid})
 await until(()=>game.diagnostics().health==='ready')
 host=await start({game,port:0})
 const a=await pair(1),b=await pair(4)
 const state=t=>send('/api/state',null,t)
 await until(async()=> (await state(b)).actions)
 assert.equal((await state(a)).producerPid,undefined)
 assert.equal((await state(b)).panels,true)
 assert.equal((await state(a)).vault.length,0)
 assert.equal((await state(b)).vault.length,1)
 for(let menu=0;menu<14;menu++){
  const path='/api/panel?menu='+menu+'&page=0&item=-1'+(menu===7?'&goals=4:31,54:3':'')
  await until(async()=>{
   const r=await fetch(host.url+path,{headers:{Authorization:'Bearer '+b}})
   if(r.status===204)return false
   assert.equal(r.status,200,path)
   const png=Buffer.from(await r.arrayBuffer())
   assert.equal(png.readUInt32BE(16),900)
   assert.equal(png.readUInt32BE(20),400)
   return true
  })
 }
 console.log('PASS all 14 native panel layouts through paired HTTP host')
 for(const [who,id,version] of [[a,3001,3],[b,3001,2],[a,3002,2]]){
  const res=await fetch(host.url+'/api/panel?menu=1&item=-1&page=0&shown='+id,{headers:{Authorization:'Bearer '+who}})
  await res.arrayBuffer()
  const req=await readFile(join(directory,'panel-'+(who===a?1:4)+'.req'),'ascii')
  assert.equal(Number(req[0]),version)
 }
 console.log('PASS station acknowledgement restricted to the active station and seat')
 const use={type:'use',quantity:1,expected:24,requestId:'a'.repeat(32),id:'item-54',revision:(await state(b)).revision}
 const craft={type:'craft',quantity:1,expected:3001,requestId:'b'.repeat(32),id:'item-23',revision:(await state(a)).revision}
 const act=(t,cmd)=>send('/api/action',cmd,t)
 assert.equal((await act(b,craft)).ok,false)
 const stopped=new AbortController()
 const submitted=send('/api/action',use,b,stopped.signal)
 const dropped=assert.rejects(submitted,{name:'AbortError'})
 const crafting=act(a,craft)
 await until(async()=> (await readFile(join(directory,'action-4.req'),'ascii').catch(()=>'')).includes(use.requestId))
 stopped.abort()
 await dropped
 const craftResult=await crafting
 assert.equal(craftResult.ok,true,craftResult.message)
 let recovered
 await until(async()=>{
  recovered=await send('/api/state?receipt='+use.requestId,null,b)
  return !recovered.actionReceipt?.pending
 })
 assert.equal(recovered.actionReceipt.ok,true,recovered.actionReceipt.message)
 assert.equal(recovered.items.find(i=>i.id==='item-54').count,23)
 assert.equal((await act(b,use)).ok,false)
 assert.equal((await act(a,craft)).ok,false)
 const current=await state(b)
 assert.equal(current.items.find(i=>i.id==='item-54').count,23)
 assert.equal(current.items.find(i=>i.id==='item-4').count,3)
 assert.equal(current.recipes[0].stations[1],0)
 assert.deepEqual(current.recipes[0].stock,{'item-4':82,'item-1':930})
 console.log('PASS concurrent P4 meal and P1 craft, receipt after disconnect, wrong seat and replay rejection')
}finally{
 await host?.close()
 await game?.close()
 await writeFile(join(directory,'finish-test'),'done')
 const [code]=await exit
 assert.equal(code,0,'Native fixture did not confirm both actions and all layouts')
}
