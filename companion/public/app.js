import {createDemo} from './demo.js'

const $ = s=>document.querySelector(s)
const head=$('header'),main=$('main'),nav=$('nav'),dialog=$('dialog')
const paths={
 bag:'M8 6V5a4 4 0 0 1 8 0v1M4 20V10a5 5 0 0 1 5-5h6a5 5 0 0 1 5 5v10a2 2 0 0 1-2 2H6a2 2 0 0 1-2-2ZM8 21v-6a1 1 0 0 1 1-1h6a1 1 0 0 1 1 1v6M10 10h4',
 craft:'m3 18 10-10 3 3L6 21H3ZM9 5l3-3 5 1 5 5-4 4ZM4 5l2 2M5 4v4M17 16v5m-2.5-2.5h5',
 build:'M2 11 12 3l10 8M5 9v12h14V9M10 21v-7h4v7',
 skills:'M9 5a3 3 0 1 0 6 0 3 3 0 1 0-6 0ZM2 18a3 3 0 1 0 6 0 3 3 0 1 0-6 0Zm14 0a3 3 0 1 0 6 0 3 3 0 1 0-6 0ZM12 8v3M5 15v-4h14v4',
 more:'M3 3h7v7H3ZM14 3h7v7h-7ZM3 14h7v7H3ZM14 14h7v7h-7Z',
 search:'M18 10a8 8 0 1 1-16 0 8 8 0 0 1 16 0ZM16 16l6 6',
 close:'m6 6 12 12M18 6 6 18',right:'m9 6 6 6-6 6',left:'m15 6-6 6 6 6',
 star:'m12 2 3.1 6.4 7 1-5.1 5 1.2 7-6.2-3.3-6.2 3.3 1.2-7-5.1-5 7-1Z',
 list:'M8 5h13M8 12h13M8 19h13M3 5h.2M3 12h.2M3 19h.2',
 settings:'M3 6h6m4 0h8M3 12h11m4 0h3M3 18h3m4 0h11M9 4v4m9 2v4M6 16v4',
 down:'m6 9 6 6 6-6',plus:'M4 12h16M12 4v16',minus:'M4 12h16',
 pin:'M5 3h14m-3 0v6l4 4v2H4v-2l4-4V3m4 12v7',
 team:'M5 7a4 4 0 1 0 8 0 4 4 0 1 0-8 0ZM2 21v-2a6 5 0 0 1 6-5h2a6 5 0 0 1 6 5v2M17 4q6 3 0 7m2 4q3 1 3 6',
 check:'m4 12 5 5L20 6',tv:'M2 4h20v13H2ZM8 21h8m-4-4v4',
 clock:'M12 6v6l4 2M22 12a10 10 0 1 1-20 0 10 10 0 1 1 20 0Z'
}
const icon=(key,fill=false)=>`<svg aria-hidden="true" viewBox="0 0 24 24" fill="${fill?'currentColor':'none'}" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="${paths[key]}"/></svg>`
const esc=x=>String(x??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]))
const art=(id,w=34)=>`<img alt="" width="${w}" src="art/${/^[a-zA-Z0-9]+$/.test(id)&&id?id:'backpack'}.svg">`
const thumb=(x)=>`<span class="thumb">${art(x.icon||x.id)}</span>`
const fmt=n=>n==null?'—':Number(n).toLocaleString('en-US',{maximumFractionDigits:2})
const time=n=>`${Math.floor(n/60)}:${String(Math.floor(n%60)).padStart(2,'0')}`
const coins=n=>`<span class="money">${art('coin',20)}${fmt(n)}</span>`
const bar=(n,max)=>`<span class="bar"><i style="width:${Math.min(100,Math.max(0,100*n/max||0))}%"></i></span>`
const button=(act,html,cls='',disabled=false,label='')=>`<button data-act="${esc(act)}" class="${cls}" ${disabled?'disabled':''} ${label?`aria-label="${esc(label)}"`:''}>${html}</button>`
const square=(act,key,label,active=false)=>button(act,icon(key),'square'+(active?' active':''),false,label)
const title=(name,tools='',count='')=>`<div class="title"><div><h1>${esc(name)}</h1>${count!==''?`<span class="count">${esc(count)}</span>`:''}</div><div>${tools}</div></div>`
const line=(x,text,sub='',trailing=icon('right'))=>`${thumb(x)}<span class="spread"><b>${esc(text)}</b><small>${esc(sub)}</small></span>${trailing}`
const blank=(name,note='',extra='',img='backpack')=>`<div class="blank">${art(img,56)}<h2>${esc(name)}</h2><p>${esc(note)}</p>${extra}</div>`
const find=(list,id)=>list.find(o=>String(o.id)===String(id))
const item=id=>find(state.items,id)
const livePins=new Map(),liveStars=new Set()
const books={recipes:new Map(),buildings:new Map()}
function clearBooks(){
 livePins.clear();liveStars.clear()
 for(const book of Object.values(books))book.clear()
}
function rememberRows(s,key){
 const book=books[key]
 for(const row of s[key])if(!row.remembered){
  // Keep the recipe and cost, never reuse a station's stock or authority.
  const saved={...row,remembered:true}
  delete saved.stations
  delete saved.stock
  book.set(row.id,saved)
 }
 const openIds=new Set(s[key].map(r=>r.id))
 s[key]=[...s[key],...[...book.values()].filter(r=>!openIds.has(r.id))]
}
function prepareLive(s){
 if(!s.live)return s
 if(s.waiting||s.blocked)return s
 const active=s.players.find(p=>p.seat===s.seat)
 if(!active)return s
 const current=[s.seat,active.generation,s.worldSession].join('/')
 if(identity&&identity!==current){
  dismiss();closePanel();clearBooks();positions.clear();follow=null
 }
 identity=current
 for(const key of Object.keys(books))rememberRows(s,key)
 for(const i of s.items)i.favorite=liveStars.has(i.id)
 for(const r of [...s.recipes,...s.buildings]){
  r.pinned=livePins.has(r.id)
  if(r.pinned)livePins.set(r.id,r)
 }
 return s
}
const me=()=>state.players.find(p=>p.seat===state.seat)
const get=(k)=>{try{return sessionStorage.getItem(k)}catch{return null}}
const save=(k,v)=>{try{if(v==null)sessionStorage.removeItem(k);else sessionStorage.setItem(k,v)}catch{}}
let state,local,seat=1,token=get('session'),offline=false,busy=false,polling=false,epoch=0
let pendingAction=token?get('pendingAction'):null, activeAction=null, unconfirmed=token&&get('unconfirmed')==='1'
const checkGame='No confirmation. Check the game before issuing another command.'
let view='bag',filter='All',selected='berry',page=0,search=false,term='',list=false,modal=null,qty=1,hold=null,notice,stamp='',section='buy'
let panel=null
const panelMenus={bag:0,craft:1,build:2,skills:3,gear:4,feats:5,team:6,goals:7,more:8,settings:9,requests:10,vault:11,market:12,lands:13}
const panelTitles={bag:'Backpack',craft:'Craft',build:'Build',skills:'Skills',gear:'Gear',feats:'Feats',team:'Party',goals:'Shopping list',more:'More',settings:'Settings',requests:'Requests',vault:'Vault',market:'Market',lands:'Land'}
const positions=new Map()
let identity,follow,fallback=false,preferences=false
let noticeJob=''
if(token&&Object.hasOwn(panelMenus,get('liveTab')))view=get('liveTab')
function resetSession(){
 closePanel();clearBooks();positions.clear()
 identity=follow=null;fallback=preferences=false;noticeJob=''
 if(activeAction){activeAction.abort();busy=false}
 pendingAction=activeAction=null;unconfirmed=false
 save('pendingAction',null);save('unconfirmed',null)
 save('session',null);save('viewMode',null);save('liveTab',null)
}
function preferGame(){
 return state?.panels===true&&!fallback&&!preferences
}
const mounted=matchMedia('(orientation: landscape) and (min-width: 500px)')
const androidShell=navigator.userAgent.includes('CouchCompanion/')
const demoPage=new URLSearchParams(location.search).has('demo')||location.protocol==='file:'||globalThis.offlinePreview
function toast(message,ms=2900){
 clearTimeout(notice)
 $('#toast').textContent=message
 notice=setTimeout(()=>$('#toast').textContent='',ms)
}
function stopHold(){
 if(hold){clearTimeout(hold.timer);hold.el.classList.remove('holding');hold=null}
}
function dismiss(){stopHold();modal=null;dialog.close();dialog.innerHTML=''}
function change(next){
 if(follow)follow.manual=true
 preferences=false
 closePanel()
 dismiss()
 view=next;page=0;filter='All';search=false;term='';section=next==='vault'?'deposit':'buy'
 main.scrollTop=0;window.scrollTo(0,0)
 if(state)render(true)
}
function display(node,html){
 if(node._html===html)return
 if(node===head&&html&&node.firstElementChild){
  // Timer updates should not replace the two header buttons under a finger.
  const next=document.createElement('template')
  next.innerHTML=html
  if(node.firstElementChild.outerHTML===next.content.firstElementChild.outerHTML){
   next.content.firstElementChild.remove()
   while(node.firstElementChild.nextSibling)node.firstElementChild.nextSibling.remove()
   node.append(next.content)
  }else node.innerHTML=html
 }else node.innerHTML=html
 node._html=html
}
function startDemo(){
 if(token){request('unpair',{},token).catch(()=>{});token=null;resetSession()}
 local=createDemo();seat=1;epoch++;offline=false
 state=local.snapshot(seat);selected='berry';change('bag')
}
function welcome(error=''){
 resetSession()
 clearTimeout(notice);$('#toast').textContent='';dismiss();state=null;local=null;offline=false;stamp='';epoch++
 display(head,'');display(nav,'')
 main.dataset.view='pair'
 main.innerHTML=`<div class="hero">${art('landscape',440)}</div>
 <div class="intro"><div class="kicker">Forager Couch</div><h1>Join your party</h1>
 <p>On the TV, select your player in Phones and press A. Enter the six digits here.</p></div>
 <div class="pair"><form id="pair" class="card"><label for="pairCode">Player code</label>
 <input id="pairCode" aria-label="Pairing code" aria-describedby="pairError" placeholder="000000" name="code" inputmode="numeric" enterkeyhint="go" autocomplete="one-time-code" pattern="[0-9]{6}" maxlength="6" required>
 <div id="pairError" role="alert">${esc(error)}</div>
 <button class="primary wide">Pair phone ${icon('right')}</button></form>
 <div class="actions">${androidShell?'<a class="home-link" href="https://preview.invalid/connect.html">Change PC</a>':''}${button('demo','Try the offline demo','clear mint')}</div></div>`
 main.scrollTop=0;window.scrollTo(0,0)
}
async function request(path,data,auth=token,signal=AbortSignal.timeout(2400)){
 const headers=auth?{Authorization:'Bearer '+auth}:{}
 if(data)headers['Content-Type']='application/json'
 const res=await fetch('/api/'+path,{method:data?'POST':'GET',headers,body:data?JSON.stringify(data):undefined,cache:'no-store',redirect:'error',signal})
 const json=await res.json()
 if(!res.ok&&!json.state)throw Object.assign(new Error(json.message||'Unable to connect.'),{status:res.status})
 return json
}
async function pair(data){
 if(busy)return
 token=null;resetSession();local=null
 const submit=$('#pair button')
 if(submit){submit.disabled=true;submit.textContent='Pairing…'}
 busy=true
 const id=++epoch
 try{
  const result=await request('pair',data,null)
  if(id!==epoch)return
  token=result.token;save('session',token);local=null;offline=false
  view='bag';selected='berry';filter='All';term='';page=0;search=false;stamp='';state=null
 }catch(e){if(id===epoch)welcome(e.status?e.message:'Check your Wi-Fi and the PC address.')}
 finally{busy=false}
 poll()
}
async function disconnect(){
 const prev=token
 token=null;welcome()
 if(prev){
  const life=epoch
  try{await request('unpair',{},prev)}
  catch(e){if(epoch===life&&e.status!==401)$('#pairError').textContent='Phone disconnected. If the PC still shows this player, choose Unpair there.'}
 }
}
function lost(e){
 if(e.status===401){
  const check=pendingAction||unconfirmed
  token=null
  welcome((check?checkGame+' ':'')+'Pair again to reconnect to this seat.')
  return
 }
 if(offline)return
 closePanel()
 offline=true;dismiss();display(head,'');display(nav,'')
 main.dataset.view='connection'
 main.innerHTML=blank('Reconnecting…','Check your Wi-Fi and the PC. Your menus will return automatically.',button('disconnect','Leave session'),'island')
}
async function poll(){
 if(document.hidden||polling||busy||(!local&&!token))return
 const id=epoch
 const read=polling=Symbol()
 try{
  const receipt=pendingAction
  const next=local?local.snapshot(seat):await request(receipt?'state?receipt='+encodeURIComponent(receipt):'state')
  if(id!==epoch||polling!==read||document.hidden)return
  const wasOffline=offline
  offline=false;state=prepareLive(next);followStation();updateWork();render(wasOffline)
  if(receipt&&receipt===pendingAction){
   const result=next.actionReceipt?.id===receipt?next.actionReceipt:null
   if(!result?.pending)finishLiveAction(result)
  }
 }catch(e){if(id===epoch&&polling===read){if(local||!e.status&&e instanceof ReferenceError)throw e;lost(e)}}
 finally{if(polling===read)polling=false}
}
async function send(type,id,extra={}){
 if(!state||busy||offline)return
 if(state.live){
  if(type==='favorite'){
   if(!liveStars.delete(id))liveStars.add(id)
  }else if(type==='pin'){
   const row=find([...state.recipes,...state.buildings],id)
   if(!livePins.delete(id)&&row)livePins.set(id,row)
  }else return
  dismiss();prepareLive(state);render(true)
  toast(type==='favorite'?(liveStars.has(id)?'Added to favorites.':'Favorite removed.'):(livePins.has(id)?'Goal pinned.':'Goal unpinned.'),1500)
  return
 }
 const action={type,revision:modal?.revision??state.revision,...extra}
 if(id!=null)action.id=id
 const seq=++epoch
 busy=true;dismiss()
 try{
  const result=local?local.act(seat,action):await request('action',action)
  if(seq!==epoch)return
  state=local?local.snapshot(seat):result.state
  render(true);toast(result.message)
 }catch(e){if(seq===epoch){if(e.status&&e.status!==401)toast(e.message);else lost(e)}}
 finally{busy=false}
}
function vitals(p,interactive=false){
 if(p.downed)p={...p,hp:0}
 const hearts=p.maxHp<=6&&Number.isInteger(p.hp)?`<div class="hearts" aria-label="${p.hp} of ${p.maxHp} health">${Array.from({length:p.maxHp},(_,i)=>`<span class="${i<p.hp?'':'ghost'}">${art('heart',20)}</span>`).join('')}</div>`:`<div class="tight">${art('heart',21)}${fmt(p.hp)}/${fmt(p.maxHp)}</div>`
 const effects=p.effects||[]
 const effect=e=>`<span class="status" title="${esc(e.name)}">${art(e.icon,17)}<span>${p.downed?'SOS ':''}${e.seconds!=null?time(e.seconds):esc(e.name)}</span></span>`
 return `<div class="stats">${hearts}<div class="vital" aria-label="Stamina">${art('bolt',19)}${bar(p.energy,p.maxEnergy)}${fmt(Math.round(p.energy*100/p.maxEnergy))}%</div>${effects.length?interactive?button('status:'+p.seat,effect(effects[0])+(effects.length>1?' +'+(effects.length-1):''),'effect-hit',false,'Status'):effect(effects[0]):''}</div>${effects.length>1?`<div class="statuses">${effects.slice(1).map(effect).join('')}</div>`:''}`
}
function seatTint(p){
 return /^#[a-f0-9]{6}$/i.test(p.color||'')?p.color:['','#fff4ce','#71e9fb','#ff46c7','#ff7820'][p.seat]
}
function avatar(p){return `<span class="avatar p${p.seat}" style="--seat:${seatTint(p)}">${art('p'+p.seat,38)}</span>`}
function header(){
 const p=me()
 const status=state.live?state.actions===true?'Live':'View only':local?'Demo':'LAN demo'
 return `<div class="head">${button('go:team',`${avatar(p)}<span><strong style="color:${seatTint(p)}">Player ${p.seat}</strong><span class="online ${state.live?'':'demo'}">${status}</span></span>${icon('down')}`,'clear player')}
 <div class="spread"></div><div>${coins(state.coins)}<div class="level">Lv. ${fmt(state.level)} ${state.nextXp?bar(state.xp,state.nextXp):''}</div></div>
 <span class="head-tools">${square('go:settings','settings','Settings',view==='settings')}</span></div>${vitals(p,true)}`
}
const queuedWork=j=>j.queued===true
const runningWork=j=>!j.free&&!queuedWork(j)
const workPercent=j=>Number.isFinite(j.percent)&&j.percent>=0?Math.min(100,Math.round(j.percent)):null
function ownWork(){
 const jobs=state?.live?state.jobs?.filter(j=>j.seat===state.seat)||[]:[]
 const occupied=new Set(jobs.filter(j=>j.stationId>0&&(!j.free||queuedWork(j))).map(j=>j.stationId))
 return jobs.filter(j=>!j.free||queuedWork(j)||!occupied.has(j.stationId))
}
function workBadge(){
 const jobs=ownWork(),job=jobs.find(runningWork)||jobs.find(queuedWork)
 if(!job)return ''
 const progress=runningWork(job)?workPercent(job):null
 const label=queuedWork(job)?'Queued':progress===null?'Working':progress+'%'
 return `<span class="work-badge" title="${label}">${progress===null?icon('clock'):label}</span>`
}
function workshop(){
 return ownWork().map(j=>{
  const queued=queuedWork(j),progress=runningWork(j)?workPercent(j):null
  const status=queued?'Queued':j.free?'Station free':progress===null?'Working':progress+'%'
  const quantity=Number.isInteger(j.quantity)&&j.quantity>0?` × ${fmt(j.quantity)}`:''
  return `<div class="work-order${queued?' queued':''}"><div class="row"><b>${esc(j.name)}${quantity} · ${esc(j.station)}</b><strong>${status}</strong></div>${queued?'<small>Open the station, then X on TV to cancel.</small>':progress===null?'':bar(progress,100)}</div>`
 }).join('')
}
function updateWork(){
 if(!state.live||state.blocked||state.waiting)return
 const ready=ownWork().find(j=>j.free&&!queuedWork(j))
 const key=ready?ready.stationId+'/'+ready.name:''
 if(key&&key!==noticeJob)toast(ready.name+' · Station free')
 noticeJob=key
}
const tabArt={bag:'backpack',craft:'anvil',build:'table',skills:'crystal',more:'island'}
const tabs={bag:'Backpack',craft:'Craft',build:'Build',skills:'Skills',more:'More'}
function navigation(){
 const active=tabs[view]?view:'more'
 return Object.entries(tabs).map(([k,name])=>button('go:'+k,art(tabArt[k],30)+name+(k==='craft'?workBadge():''),k===active?'active':'')).join('')
}
function chips(arr){
 return `<div class="filters">${arr.map(f=>button('filter:'+f,f==='Favorites'?icon('star',true):esc(f),filter===f?'chosen':'',false,f)).join('')}</div>`
}
function restore(i){
 return i.restore?`${i.restore.hp?`<span>${art('heart',17)} +${i.restore.hp}</span>`:''}${i.restore.energy?`<span>${art('bolt',16)} +${i.restore.energy}</span>`:''}`:''
}
// Freeze the item stack or recipe price and station. Track available materials
// separately so automated production can increase stock during review.
function liveIntent(type,id){
 if(!state?.live||state.actions!==true||!token||offline||state.blocked||state.waiting||!me()||me().downed||me().hp<=0)return
 if(!/^item-(0|[1-9]\d{0,4})$/.test(id)||Number(id.slice(5))>65535)return
 const craft=type==='craft'
 const row=craft?find(state.recipes,id):item(id)
 if(!row||row.remembered)return
 const label=craft?'Craft':['','Eat','Drink','Use'][row.useKind]
 const expected=craft?row.stations?.[state.seat]:row.count
 if(!label||!Number.isSafeInteger(expected)||expected<=0||expected>0x7fffffff||craft&&!available(row))return
 const price=craft?Object.keys(row.needs).sort().map(key=>[key,row.needs[key]]):[]
 const stock=craft?Object.fromEntries(price.map(([key])=>[key,materialCount(row,key)])):null
 const signature=JSON.stringify([type,id,state.seat,me().generation,label,row.name,expected,craft?row.station:null,price])
 return {type,id,label,expected,signature,row,stock}
}
function askLive(type,id){
 if(pendingAction)return toast('Waiting for confirmation from the game.')
 if(unconfirmed){
  modal={type:'checkAction'}
  sheet()
  if(!dialog.open)dialog.showModal()
  return
 }
 const intent=liveIntent(type,id)
 if(!intent)return toast('This action is no longer available.')
 modal={type:'liveAction',intent}
 sheet()
 if(!dialog.open)dialog.showModal()
 dialog.scrollTop=0
}
function liveStillValid(){
 const a=modal?.intent
 const current=a&&liveIntent(a.type,a.id)
 if(!current||current.signature!==a.signature)return false
 if(a.type!=='craft')return true
 if(panel&&activeSlot()?.key!==a.id)return false
 // Reject the whole change if any input dropped since the last visible count.
 // Update only the numbers, preserving the focused button and the original price.
 const ids=Object.keys(a.stock)
 if(ids.some(id=>current.stock[id]<a.stock[id]))return false
 if(ids.some(id=>current.stock[id]>a.stock[id])){
  for(const node of dialog.querySelectorAll('[data-have]')){
   const id=node.dataset.have
   if(current.stock[id]>a.stock[id])node.textContent=fmt(current.stock[id])
  }
  a.stock=current.stock
 }
 return true
}
function cancelStale(){
 dismiss()
 toast('The selection changed. Review it again.')
}
function finishLiveAction(result){
 pendingAction=null
 save('pendingAction',null)
 unconfirmed=!result||result.uncertain===true
 save('unconfirmed',unconfirmed?'1':null)
 toast(unconfirmed?checkGame:result.message||(result.ok?'Action confirmed.':'Action not completed.'),5500)
}
async function commitLive(){
 if(busy||pendingAction||unconfirmed)return
 if(!liveStillValid()||document.hidden)return cancelStale()
 const {type,id,expected}=modal.intent
 const requestId=Array.from(crypto.getRandomValues(new Uint8Array(16)),b=>b.toString(16).padStart(2,'0')).join('')
 const action={type,id,revision:state.revision,quantity:1,requestId,expected}
 const seq=++epoch
 polling=false
 const controller=activeAction=new AbortController()
 const timeout=setTimeout(()=>controller.abort(),5500)
 pendingAction=requestId
 save('pendingAction',requestId)
 busy=true;dismiss();pausePanel()
 toast('Waiting for the game…',5600)
 try{
  const result=await request('action',action,token,controller.signal)
  if(seq!==epoch)return
  if(result.state?.live)state=prepareLive(result.state)
  finishLiveAction(result)
 }catch(error){
  if(seq!==epoch)return
  if(error.status===401)return lost(error)
  if(error.status>=400&&error.status<500)finishLiveAction({message:error.message})
  else lost(error)
 }finally{
  clearTimeout(timeout)
  if(activeAction===controller){
   activeAction=null;busy=false
   if(seq===epoch){render(true);poll()}
  }
 }
}
function detail(i){
 const favorite=i.restore||state.live?button('favorite:'+i.id,icon('star',i.favorite),'square '+(i.favorite?'gold':''),false,i.favorite?'Remove favorite':'Add favorite'):''
 const recipes=state.recipes.filter(r=>r.needs[i.id])
 const liveUse=liveIntent('use',i.id)
 const use=liveUse?button('liveUse:'+i.id,liveUse.label+' × 1','primary live-use'):''
 const usedIn=recipes.length?button('recipes:'+i.id,icon('craft')+(use?' Recipes':` Used in ${recipes.length} recipe${recipes.length===1?'':'s'}`),'secondary'):''
 return `<div class="card detail"><div class="line"><span class="thumb">${art(i.icon||i.id,43)}</span><div class="spread"><h2>${esc(i.name)}</h2>
 <span class="small">${i.value!=null&&i.value!==''?`<span class="gold">${art('coin',17)}${fmt(i.value)}</span> · `:''}${esc(i.category)} ${restore(i)}</span></div>${favorite}</div>
 <div class="item-info">${i.description?`<p>${esc(i.description)}</p>`:''}</div>
 <div class="stock"><span>Shared bag</span><strong>× ${fmt(i.count)}</strong></div>
 ${i.restore&&!state.live?`<div class="actions">${button('use:'+i.id,i.id==='potion'?'Drink':'Eat','primary',!i.count)}${button('give:'+i.id,icon('team')+' Give','',!i.count)}</div>`:use||usedIn?`<div class="actions">${use}${usedIn}</div>`:''}</div>`
}
// The private image feed is read-only. Slot taps only request another frame.
function canShowPanel(){
 return state?.live&&state.panels!==false&&state.mode==='phone'&&Object.hasOwn(panelMenus,view)&&token&&!state.waiting&&!state.blocked&&!offline&&me()
}
function followStation(){
 if(!state.live||state.waiting||state.blocked||!me())return
 const visible=state.recipes.filter(r=>!r.remembered)
 const index=visible.findIndex(r=>r.stations?.[state.seat]>0)
 const station=visible[index]?.stations?.[state.seat]
 // B on the controller can retire the station while a phone confirmation
 // is open. Retire that review before deciding whether the player is busy.
 if(modal?.intent?.type==='craft'&&modal.intent.expected!==station)cancelStale()
 if(station){
  if(follow?.station===station)return
  const manual=!!modal||view==='settings'||!!follow?.manual
  follow={station,tab:follow?.tab||view,filter:follow?.filter??filter,manual}
  if(manual)return
  closePanel();view='craft';main.scrollTop=0;filter='All'
  positions.set(panelMenus.craft,{page:Math.floor(index/15),item:index,key:visible[index].id})
 }else if(follow){
  if(!follow.manual&&view==='craft'){
   // Let the player finish reading details or searching. The next poll
   // restores the tab once the sheet closes, unless they navigate away.
   if(modal)return
   closePanel();view=follow.tab;filter=follow.filter;main.scrollTop=0
  }
  follow=null
 }
}
function pausePanel(){
 if(!panel)return
 clearTimeout(panel.refresh);clearTimeout(panel.expiry)
 panel.req?.abort();panel.req=null
 const frame=$('.game-frame')
 if(frame){
  frame.querySelector('img').hidden=true
  frame.querySelector('.frame-controls').hidden=true
  frame.querySelector('.frame-loading').hidden=false
 }
 panel.paused=true
}
function closePanel(){
 if(!panel)return
 if(panel.items)positions.set(panel.menu,{page:panel.page,item:panel.item,key:panel.choiceKey})
 pausePanel()
 if(panel.url)URL.revokeObjectURL(panel.url)
 panel=null
}
function panelTimeout(p){
 clearTimeout(p.expiry)
 p.expiry=setTimeout(()=>{
  if(p!==panel||p.paused)return
  dismiss();fallback=true;closePanel();render(true);toast('Using compact menus. Retry in Settings.')
 },3000)
}
function openPanel(){
 if(!canShowPanel()||panel||document.hidden)return
 const menu=panelMenus[view]
 const saved=positions.get(menu)
 panel={page:saved?.page??0,item:saved?.item??-1,choiceKey:saved?.key,paused:true,menu}
 stamp=''
 main.scrollTop=0;window.scrollTo(0,0)
 render(true)
}
function nativePanel(){
 return `<div class="game-panel"><div class="game-frame">
 <img alt="Player ${state.seat} ${panelTitles[view]}, rendered by the game" draggable="false" hidden>
 <div class="frame-controls" role="group" aria-label="${panelTitles[view]}" hidden></div>
 <div class="frame-loading" role="status">Opening menus…</div>
 </div></div><div class="panel-commands"></div>`
}
function shoppingRows(){
 const totals=new Map()
 for(const r of livePins.values())for(const [key,n] of Object.entries(r.needs)){
  const id=Number(/^item-(\d+)$/.exec(key)?.[1])
  if(!(id>=0&&id<=65535&&Number.isSafeInteger(n)&&n>0))continue
  const total=totals.get(id)
  totals.set(id,{key,name:item(key)?.name||r.ingredientNames?.[key]||'Material '+id,ingredient:id,need:Math.min(99999999,(total?.need||0)+n)})
 }
 return [...totals.values()].sort((a,b)=>a.ingredient-b.ingredient)
}
function panelRows(){
 // Match native order, ignoring the phone's filter, search and favorites.
 if(view==='bag')return state.items.filter(i=>i.count>0).map(i=>({id:Number(String(i.id).replace(/^item-/,'')),key:i.id,name:i.name}))
   .filter(i=>Number.isSafeInteger(i.id)&&i.id>=0&&i.id<=65535).sort((a,b)=>a.id-b.id)
 if(view==='more')return extras.map(([key,name],id)=>({id,key,name}))
 if(view==='settings')return ['Preferences','Clear pins','Unpair'].map((name,id)=>({id,name}))
 if(view==='goals')return shoppingRows().map((row,id)=>({...row,id}))
 if(view==='team')return state.players.map((p,id)=>({id,key:p.seat,name:'Player '+p.seat}))
 const rows=state[({craft:'recipes',build:'buildings'})[view]||view]||[]
 return rows.filter(r=>!r.remembered).map((r,id)=>({id,key:r.id,name:r.name}))
}
function activeSlot(){
 if(!panel?.items)return
 return panel.item<0?panel.items[0]:panel.items.find(i=>i.id===panel.item)
}
function findable(){return ['bag','craft','build'].includes(view)}
function recipeState(r){
 if(r.remembered)return 'Last seen'
 if(view==='craft'&&(!state.actions||!r.stations?.[state.seat]))return 'View only'
 return available(r)?'Ready':'Missing'
}
function deficit(r){
 return Object.entries(r.needs).map(([id,n])=>{
  const missing=n-materialCount(r,id)
  return missing>0?fmt(missing)+' '+(item(id)?.name||r.ingredientNames?.[id]||'Unknown material'):''
 }).filter(Boolean).join(', ')
}
// Search is an index into the unmodified game catalogue. Resolve the stable
// key again after every snapshot before moving the rendered cursor.
function openFinder(kind='All',ingredient=''){
 modal={type:'finder',kind,ingredient,query:''}
 dialog.dataset.type='finder'
 const name=view==='bag'?'Find an item':'Find a recipe'
 dialog.innerHTML=`<div class="title"><h2 id="modalName">${name}</h2>${square('dismiss','close','Back to menu')}</div>
 <div class="find-tools"><input id="findTerm" type="search" autocomplete="off" placeholder="${name}" aria-label="${name}"><div class="filters"></div></div>
 <div class="find-results"><div class="production"></div><div class="index-rows"></div></div>`
 refreshFinder()
 dialog.showModal();dialog.scrollTop=0
}
function refreshFinder(){
 if(modal?.type!=='finder')return
 const {kind,query,ingredient}=modal,bag=view==='bag'
 const source=bag?state.items:view==='craft'?state.recipes:state.buildings
 const filters=bag?['All','Favorites',...new Set(source.map(i=>i.category).filter(Boolean))]
   :['All',...(view==='craft'?['At my station']:[]),'Ready','Missing','Pinned','Last seen',...(ingredient?['Ingredient']:[])]
 display($('#modalName'),bag?'Find an item':'Find a recipe')
 display($('dialog .filters'),filters.map(f=>button('findFilter:'+f,esc(f),kind===f?'chosen':'')).join(''))
 display($('dialog .production'),view==='craft'?workshop():'')
 const rows=source.filter(r=>{
  if(query&&![r.name,r.station,...Object.values(r.ingredientNames||{})].some(s=>s?.toLowerCase().includes(query)))return false
  if(bag)return r.count>0&&(kind==='All'||kind==='Favorites'&&liveStars.has(r.id)||kind===r.category)
  return kind==='All'||kind==='Pinned'&&livePins.has(r.id)||kind==='At my station'&&!r.remembered&&r.stations?.[state.seat]>0||
   kind==='Ingredient'&&ingredient in r.needs||kind===recipeState(r)
 })
 const content=rows.map(r=>{
  const label=bag?'× '+fmt(r.count):recipeState(r)
  const note=bag?r.category:label==='Missing'?deficit(r):r.station||r.description
  const marked=(bag?liveStars:livePins).has(r.id)
  return button('findRow:'+r.id,`<div class="spread"><b>${esc(r.name)}</b><small>${esc(note)}</small></div>
   ${marked?icon(bag?'star':'pin',true):''}<span class="${label==='Missing'?'red':label==='Ready'?'mint':''}">${esc(label)}</span>${icon('right')}`,'entry')
 }).join('')
 display($('dialog .index-rows'),content||'<p class="empty-note">No matches</p>')
}
function goToRow(key){
 if(!panel||!findable())return
 const rows=panelRows(),index=rows.findIndex(r=>r.key===key)
 if(index<0){
  if(view!=='bag'&&find(view==='craft'?state.recipes:state.buildings,key)?.remembered){dismiss();return show(view,key)}
  return refreshFinder()
 }
 dismiss()
 const row=rows[index]
 panel.page=Math.floor(index/15);panel.item=row.id;panel.choiceKey=row.key
 panel.key=null;updatePanel()
}
function panelCommands(){
 const {pending,page:cur,pages}=panel
 const id=activeSlot()?.key,area=$('.panel-commands')
 let left='',right=''
 if(pages>1)left+=button('panelPage:-1',icon('left'),'step-page',cur===0,'Previous page')+
  `<b class="page-count">${cur+1}/${pages}</b>`+button('panelPage:1',icon('right'),'step-page',cur+1===pages,'Next page')
 if(findable())left+=button('findRows',icon('search')+'<span>Find</span>','find-menu',false,'Search or filter')
 if(id&&view==='bag'){
  const intent=liveIntent('use',id),starred=liveStars.has(id)
  right+=button('favorite:'+id,icon('star',starred),starred?'gold':'',pending,starred?'Remove favorite':'Add favorite')
  right+=button('readItem:'+id,icon('list')+'<span>Details</span>','info',pending,'Show details')
  if(intent)right+=button('liveUse:'+id,intent.label+' × 1','primary',pending)
 }
 if(view==='craft'||view==='build'){
  left+=button('go:goals',icon('list'),'list-action',false,'Shopping list')
  if(id){
   const pinned=livePins.has(id)
   right+=button('pin:'+id,icon('pin',pinned),pinned?'gold':'',pending,pinned?'Unpin':'Pin')
   const r=find(view==='craft'?state.recipes:state.buildings,id)
   const status=view==='build'&&available(r)?'Place on TV':view==='craft'&&!state.actions?'View only':recipeState(r)
   const craft=view==='craft'&&liveIntent('craft',id)
   right+=button(view+':'+id,craft?'Details':esc(status),'info '+(status==='Missing'?'red':''),pending,'Show details')
   if(craft)right+=button('liveCraft:'+id,'Craft × 1','primary',pending)
  }else if(state[view==='craft'?'recipes':'buildings'].some(r=>r.remembered))
   right+=button('findRows:Last seen',icon('clock')+'Last seen')
  if(view==='craft'&&ownWork().length)left+=button('findRows',icon('clock'),'job-link',false,'Production')
 }
 if(view==='settings')right+=button('preferences','Preferences')
 if(view==='goals'&&livePins.size)right+=button('editPins',icon('pin')+'Edit pins')
 if(!left&&!right)right=button('go:bag',icon('bag')+'Backpack')
 display(area,`<div>${left}</div><div>${right}</div>`)
}
function updatePanel(){
 if(!canShowPanel()){closePanel();return}
 if(document.hidden)return
 const p=panel,rows=panelRows()
 const pages=Math.min(256,Math.max(1,Math.ceil(rows.length/15)))
 if(p.choiceKey!=null){
  const pos=rows.findIndex(i=>i.key===p.choiceKey)
  if(pos>=0){p.page=Math.floor(pos/15);p.item=rows[pos].id}
  else {p.choiceKey=undefined;p.item=-1}
 }
 p.page=Math.min(p.page,pages-1)
 const items=rows.slice(p.page*15,p.page*15+15)
 if(!items.some(i=>i.id===p.item))p.item=-1
 const station=view==='craft'?state.recipes.find(r=>!r.remembered&&r.stations?.[state.seat]>0)?.stations[state.seat]:null
 const key=JSON.stringify([p.page,pages,items,station,state.actions])
 if(!p.paused&&p.key===key){panelCommands();return}
 if(p.paused){p.paused=false;panelTimeout(p)}
 p.key=key;p.pages=pages;p.items=items;p.pending=true;p.displayed=0
 panelCommands()
 const controls=$('.frame-controls')
 controls.hidden=true
 $('.game-frame img').hidden=true
 $('.frame-loading').hidden=false
 controls.innerHTML=`<div class="frame-items">${items.map(i=>button('panelItem:'+i.id,'','',false,i.name)).join('')}</div>
 ${findable()&&items.length?button('readPanel','','frame-read',false,'Show details'):''}`
 controls.setAttribute('aria-label',panelTitles[view]+', page '+(p.page+1)+' of '+pages)
 fetchPanel(p)
}
async function fetchPanel(p){
 clearTimeout(p.refresh)
 p.req?.abort()
 const req=p.req=new AbortController()
 const started=performance.now()
 let url
 try{
  const goals=p.menu===7&&p.items.length?'&goals='+p.items.map(r=>r.ingredient+':'+r.need).join(','):''
  // Backpack-only hosts predate menu numbers and the actions capability.
  const menu=p.menu===0&&state.actions==null?'':'menu='+p.menu+'&'
  const station=p.menu===1&&state.actions===true&&p.items.map(r=>find(state.recipes,r.key))
   .find(r=>r&&!r.remembered&&r.stations?.[state.seat]>0)?.stations[state.seat]
  const shown=station&&p.displayed===station&&performance.now()-p.decoded<1150?'&shown='+station:''
  const res=await fetch('/api/panel?'+menu+'page='+p.page+'&item='+p.item+goals+shown,{
   headers:{Authorization:'Bearer '+token},cache:'no-store',signal:req.signal
  })
  if(res.status!==200||res.headers.get('content-type')?.split(';')[0]!=='image/png')return
  url=URL.createObjectURL(await res.blob())
  const frame=new Image()
  frame.src=url
  await frame.decode()
  if(p!==panel||p.req!==req||frame.naturalWidth!==900||frame.naturalHeight!==400)return
  const img=$('.game-frame img')
  img.src=url;img.hidden=false
  const picked=p.item<0?p.items[0]:p.items.find(i=>i.id===p.item)
  const info=view==='bag'&&picked?item(picked.key):null
  img.alt=['Player '+state.seat,panelTitles[view],picked?.name,info?'In bag '+fmt(info.count):'',info?.description].filter(Boolean).join(' · ')
  $('.frame-loading').hidden=true
  $('.frame-controls').hidden=false
  $('.frame-items .pending')?.classList.remove('pending')
  for(const [index,el] of document.querySelectorAll('.frame-items button').entries()){
   if(view!=='settings'&&view!=='more')el.setAttribute('aria-pressed',String(p.item<0?index===0:p.items[index]?.id===p.item))
  }
  p.displayed=station;p.decoded=performance.now()
  p.pending=false;panelCommands()
  if(p.url)URL.revokeObjectURL(p.url)
  p.url=url;url=null
  panelTimeout(p)
 }catch{
  // Retry a transient network or decode failure until the last frame expires.
 }finally{
  if(url)URL.revokeObjectURL(url)
  if(p===panel&&p.req===req){
   p.req=null
   p.refresh=setTimeout(()=>fetchPanel(p),Math.max(0,400-(performance.now()-started)))
  }
 }
}
function choosePanelItem(id){
 if(!panel||panel.paused||!panel.items.some(i=>i.id===id))return
 if(view==='more')return change(extras[id][0])
 if(view==='settings'){
  if(!id){closePanel();preferences=true;return render(true)}
  return show(id===1?'clearPins':'unpair')
 }
 panel.item=id;panel.choiceKey=panel.items.find(i=>i.id===id)?.key;panel.pending=true;panelCommands()
 $('.frame-items .pending')?.classList.remove('pending')
 $(`[data-act="panelItem:${id}"]`)?.classList.add('pending')
 fetchPanel(panel)
}
function turnPanel(delta){
 if(!panel||panel.paused||panel.page+delta<0||panel.page+delta>=panel.pages)return
 panel.page+=delta;panel.item=-1;panel.choiceKey=undefined
 updatePanel()
}
function backpack(){
 const filters=['All','Favorites',...new Set(state.items.map(i=>i.category))]
 const rows=state.items.filter(i=>(filter==='Favorites'?i.favorite:i.count>0&&(filter==='All'||filter===i.category))&&(!term||i.name.toLowerCase().includes(term.toLowerCase())))
 const pages=Math.max(1,Math.ceil(rows.length/15))
 page=Math.min(page,pages-1)
 const batch=rows.slice(page*15,page*15+15)
 const chosen=find(batch,selected)||batch[0]
 if(chosen)selected=chosen.id
 const slots=batch.map(i=>list?button('select:'+i.id,line(i,i.name,i.category,'× '+fmt(i.count)),'entry'+(i===chosen?' selected':'')):
 button('select:'+i.id,art(i.icon||i.id,42)+`<span class="qty">${fmt(i.count)}</span>`+(i.favorite?`<span class="star">${icon('star',true)}</span>`:''),'slot'+(i===chosen?' selected':''),false,i.name+' × '+i.count)).join('')
 return title('Backpack',square('search',search?'close':'search',search?'Close search':'Search',search)+square('list',list?'more':'list',list?'Grid view':'List view'),rows.length)
 +(search?`<input id="search" aria-label="Find an item" placeholder="Find an item" value="${esc(term)}" type="search" autocomplete="off">`:'')
 +chips(filters)
 +(chosen?`<div id="slots" class="${list?'stack':'grid'}">${slots}</div>
 <div class="pager">${pages>1?button('prev',icon('left'),'clear',page===0,'Previous page')+`<span class="dots" aria-label="Page ${page+1} of ${pages}">${pages<=6?Array.from({length:pages},(_,i)=>`<i class="${page===i?'on':''}"></i>`).join(''):`${page+1} / ${pages}`}</span>`+button('next',icon('right'),'clear',page>=pages-1,'Next page'):''}</div>${detail(chosen)}`:
 blank('No items here',filter==='Favorites'?(state.live?'Star items to find them here during this session.':'Tap the star on a food or healing potion to save it.'):'Try a different filter or search.'))
}


// A station reports the total it can spend, including the bag. Zero is authoritative.
// Buildings, item use and the demo still read the backpack alone.
const recipeStock=r=>state.live&&!r.remembered&&r.stock&&state.recipes.includes(r)?r.stock:undefined
const materialCount=(r,id,stock=recipeStock(r))=>stock?.[id]??item(id)?.count??0
const available=(r,n=1)=>!r.remembered&&Object.entries(r.needs).every(([id,count])=>materialCount(r,id)>=count*n)
const costHeading=stock=>stock?'Bag + storage / needed':'In bag / needed'
function costs(r,n=1,full=false,stock=recipeStock(r)){
 return `<div class="${full?'stack':'costs'}">${Object.entries(r.needs).map(([id,count])=>{
  const i=item(id),name=i?.name||r.ingredientNames?.[id]||'Unknown material',have=materialCount(r,id,stock),want=count*n
  const label=r.remembered||r.unknown?.has(id)?`<span>Need ${fmt(want)}</span>`:
   `<span class="${have<want?'red':'mint'}"><span data-have="${esc(id)}">${fmt(have)}</span> / ${fmt(want)}${full&&have<want?` · <b>Missing ${fmt(want-have)}</b>`:''}</span>`
  if(full)return `<div class="row">${art(i?.icon||i?.id||'backpack',26)}<span class="spread">${esc(name)}</span>${label}</div>`
  // Storage-only ingredients may have a name but no item icon in the bag.
  return `<span class="cost" title="${esc(name)}">${i?art(i.icon||i.id,22):esc(name)}${label}</span>`
 }).join('')}</div>`
}
function jobs(){
 if(state.live)return workshop()
 return state.jobs.length?`<div class="jobs">${state.jobs.map(j=>`<div class="card"><div class="line">${art(j.icon,34)}<div class="spread"><div class="row"><b>${esc(j.name)} × ${j.quantity}</b><b class="mint">${time(j.seconds)}</b></div><small>${esc(j.station)} · P${j.seat}</small>${bar(j.total-j.seconds,j.total)}</div></div></div>`).join('')}</div>`:''
}
function catalogue(){
 const craft=view==='craft',all=craft?state.recipes:state.buildings
 if(state.live&&!all.length)return title(craft?'Craft':'Build')+(craft?workshop():'')+blank(craft?'Visit a station':'Open Build on TV',craft?'Use LT + A at a station. Revealed recipes will stay here after you close the TV panel.':'Use D-pad Right, then browse structures. Their last shown costs stay here for this session.','',craft?'forge':'table')
 const matches=all.filter(r=>filter==='All'||(filter==='Pinned'&&r.pinned)||(filter==='Ingredient'&&selected in r.needs)||
  filter===(state.live?recipeState(r):available(r)?'Ready':'Missing'))
 const filters=['All','Ready','Missing',...(craft||state.live?['Pinned']:[]),...(state.live?['Last seen']:[]),...(filter==='Ingredient'?['Ingredient']:[])]
 return title(craft?'Craft':'Build',craft?square('go:goals','pin','Shopping list'):state.live?'':button('go:lands',art('island',25)+'Land'))
 +chips(filters)+(filter==='Ingredient'?`<div class="kicker">Uses ${esc(item(selected)?.name)}</div>`:'')+jobs()
 +`<div class="stack">${matches.map(r=>button(`${view}:${r.id}`,`${thumb(r)}<span class="spread"><b>${esc(r.name)} ${r.pinned?`<span class="gold">${icon('pin',true)}</span>`:''}</b><small>${craft?esc(r.station)+(r.seconds?' · '+r.seconds+'s':''):esc(r.description)}${r.remembered?' · Last seen':''}</small>${costs(r)}</span>${icon('right')}`,'entry')).join('')||blank('No matches','Choose a different filter.','','forge')}</div>`
}
function skills(){
 const tree=state.skills
 if(state.live&&!tree.length)return title('Skills')+blank('No skills revealed','Check the team skill tree on TV.','','crystal')
 return title('Skills',`<span class="tag">${fmt(state.points)} ${state.points===1?'point':'points'} left</span>`)
 +chips(state.live?['All','Learned']:['All','Available','Learned'])
 +`<div class="stack">${tree.map(s=>{
  const need=find(tree,s.requires),locked=need&&!need.learned
  if((filter==='Learned'&&!s.learned)||(filter==='Available'&&(s.learned||locked)))return ''
  const status=s.learned?'Learned':state.live?'Revealed':locked?'Requires '+need.name:'1 point'
  return button('learn:'+s.id,line(s,s.name,status,s.learned?`<span class="mint">${icon('check')}</span>`:icon('right')),'entry')
 }).join('')||blank('All caught up','No skills in this group.','','crystal')}</div>`
}
function trade(){
 const buy=section==='buy',deposit=section==='deposit',market=view==='market'
 const data=market?state.market.filter(o=>buy||item(o.id).count>0):state.items.filter(i=>i[deposit?'count':'vault']>0)
 return title(market?'Market':'Vault')+`<div class="filters">${(market?['buy','sell']:['deposit','withdraw']).map(k=>button('section:'+k,k[0].toUpperCase()+k.slice(1),k===section?'chosen':'')).join('')}</div>
 <div class="stack">${data.map(o=>{
 const i=item(o.id)
 return button(section+':'+i.id,line(i,i.name,market?`${o.stock} in store · ${i.count} in bag`:`${i.count} in bag · ${i.vault} in vault`,market?coins(o[section]):icon('right')),'entry')
 }).join('')||blank('No stock','There are no items to move.','','vault')}</div>`
}
function team(){
 return title('Party',`<span class="badge">${state.players.length} players</span>`)+
 `<div class="card xp"><div class="row"><b>Level ${fmt(state.level)}</b><span class="lav">${fmt(state.xp)}${state.nextXp?' / '+fmt(state.nextXp):''} XP</span></div>${state.nextXp?bar(state.xp,state.nextXp):''}</div>`+
 '<div class="members">'+state.players.map(p=>`<div class="card"><div class="line">${avatar(p)}<div class="spread"><h3>Player ${p.seat}${p.seat===state.seat?' · You':''}</h3><small>${esc(p.effects.map(e=>e.name).join(' · ')||(state.live?'No effect data':'No active effects'))}</small></div>${local&&p.seat!==seat?button('switch:'+p.seat,'Switch','secondary'):''}</div>${vitals(p)}</div>`).join('')+'</div>'+
 (local?'<p class="kicker">Demo · Switch to try another seat</p>':'')
}
function settings(){
 return (fallback&&state.panels?'<div class="actions">'+button('retryPanel','Retry game menus','primary')+'</div>':'')+title('Settings',androidShell?'<a class="home-link" href="https://preview.invalid/connect.html">Back to home</a>':'')+
 (state.live?`<div class="card"><h3>Player ${state.seat} · Live</h3><p>${state.actions===true?'Confirm one item use or one craft at your open station. Other actions stay on the controller.':'Use your controller for actions. Player 2 can change access in Phones.'}</p>
 <p>To open Phones, hold <b>Select (View) + Start</b> on P2 for <b>3 seconds</b>. Press <b>A</b> to start sharing. Press <b>Y</b> for the Android download.</p></div>`:
 `<div class="kicker">Player ${state.seat} · Demo display</div><div class="stack">${[['phone','Companion','Browse personal menus here.'],['dashboard','Dashboard','View your party here and use menus on TV.'],['tv','TV','Keep personal menus on the TV.']].map(([key,name,note])=>button('mode:'+key,`<div class="spread"><b>${name}</b><small>${note}</small></div>${key===state.mode?icon('check'):''}`,'entry'+(key===state.mode?' selected':''))).join('')}</div>`)
 +`<div class="kicker">Connection</div><div class="card"><h3>${local?'Offline demo':state.live?state.actions===true?'Live · Actions enabled':'Live · Read only':'Shared LAN demo'}</h3><p>${local?'Sample party on this device. Leaving resets demo progress.':state.live?'Stars, pins and last seen costs stay on this screen for the current world and player.':'Everyone paired with this PC shares one simulated inventory. No changes affect your game.'}</p>
 <div class="actions">${state.live?button('askHistory','Clear pins & history'):''}${local?button('demo','Reset demo'):''}${globalThis.offlinePreview||location.hostname==='preview.invalid'||location.protocol==='file:'?'':button(local?'disconnect':'askUnpair',local?'Exit demo':'Unpair phone','red')}</div></div>`
}
function goals(){
 const pinned=state.live?[...livePins.values()]:[...state.recipes,...state.requests].filter(r=>r.pinned)
 const needs={},stock={},unknown=new Set()
 for(const r of pinned){
  const counts=recipeStock(r)
  for(const [id,n] of Object.entries(r.needs)){
   needs[id]=(needs[id]||0)+n
   // The same shared pool can supply multiple goals. Only the costs add up.
   if(counts?.[id]!=null)stock[id]=counts[id]
   if(r.remembered&&state.recipes.includes(r))unknown.add(id)
  }
 }
 for(const id of Object.keys(stock))unknown.delete(id)
 const totals=Object.keys(stock).length?stock:undefined
 const heading=unknown.size===Object.keys(needs).length?'Last seen costs':costHeading(totals)
 return title('Shopping list')+
 (pinned.length?`<div class="card"><div class="kicker">${heading}</div>${state.live&&pinned.some(r=>r.remembered)?'<p>Includes last seen costs. Reopen the TV panel to refresh.</p>':''}${costs({needs,unknown,ingredientNames:Object.assign({},...pinned.map(r=>r.ingredientNames))},1,true,totals)}</div><div class="kicker">Pinned goals</div>
 <div class="stack">${pinned.map(r=>button('pin:'+r.id,line(r,r.name,'Tap to unpin',icon('pin',true)),'entry gold')).join('')}</div>`:blank('Nothing pinned',(state.live?'Pin recipes or structures to track their materials here.':'Pin a recipe or a request to track its materials.'),'','key'))
}
const extras=[
 ['team','Party','p1','Health, stamina and effects'],
 ['goals','Shopping list','key','Materials for pinned goals'],
 ['requests','Requests','flower','Track what the islanders need'],
 ['vault','Vault','vault','Store and retrieve items'],
 ['market','Market','market','Buy and sell goods'],
 ['lands','Land','island','Explore new islands'],
 ['gear','Gear','sword','Tools and equipment'],
 ['feats','Feats','ruby','Shared progress'],
 ['settings','Settings','glove','Display and connection']
]
function extra(){
 if(view==='more')return title('More')+`<div class="stack">${extras.map(([key,name,img,text])=>button('go:'+key,line({icon:img},name,state.live?({requests:'Known requests',vault:'Browse stored items',market:'Browse available offers',lands:'View land prices'})[key]||text:text),'entry')).join('')}</div>`
 if(view==='lands')return title('Land')+`<div class="stack">${state.lands.map(r=>button('land:'+r.id,line(r,r.name,r.owned?'Owned':'Island expansion',r.owned?icon('check'):coins(r.price)),'entry',r.owned)).join('')}</div>`
 if(view==='requests')return title('Requests',square('go:goals','pin','Shopping list'))+'<div class="request-grid">'+state.requests.map(r=>`<div class="card"><div class="line">${thumb(r)}<h3 class="spread">${esc(r.name)}</h3>${button('pin:'+r.id,icon('pin',r.pinned),'square'+(r.pinned?' gold':''),false,r.pinned?'Unpin':'Pin')}</div>${costs(r)}</div>`).join('')+'</div>'
 if(view==='gear'||view==='feats')return title(view==='gear'?'Gear':'Feats')+`<div class="stack">${state[view].map(r=>`<div class="entry">${line(r,r.name,r.description,r.target?`<span class="mint">${r.current}/${r.target}</span>`:'')}</div>`).join('')}</div>`
 return ''
}
function liveList(){
 const rows=state[view]||[],name=panelTitles[view]
 const msg={requests:'Only known requests from loaded islands appear here.',vault:'Open a nearby Vault on TV.',market:'Open a nearby Market on TV.',lands:'Open Build on TV, then press X to view land prices.'}
 if(!rows.length)return title(name)+blank('No entries yet',msg[view]||'Reveal more on TV.','',extras.find(r=>r[0]===view)?.[2])
 return title(name)+`<div class="stack">${rows.map(r=>`<div class="entry">${line(r,r.name,r.description,r.target?`<span class="mint">${fmt(r.current)}/${fmt(r.target)}</span>`:'')}</div>`).join('')}</div>`
}
function content(){
 if(state.blocked){
  if(view==='settings'&&state.live)return settings()
  if(state.blocked==='settings')return blank('Player '+state.seat+' paired','Player 2 can press B to return to play. If Phones was opened from Settings, press B twice. Your menus will open here.','','p'+state.seat)
  if(state.blocked==='placement')return blank('Place on TV','Use your controller to choose the location. The demo only previews this handoff.',button('cancelPlacement','Cancel placement'),'bridge')
  return blank('Continue on TV',state.blocked==='boss'?'Personal menus will return after the fight.':'Your party is in a shared scene.','','island')
 }
 if(state.mode!=='phone'&&view!=='settings')return (state.mode==='dashboard'?team()+jobs():blank('Menus on TV','Your controller has all personal menus.','','p'+state.seat))+`<div class="actions">${button('mode:phone','Use phone menus','primary')}</div>`
 if(state.live&&['requests','vault','market','lands','gear','feats'].includes(view))return liveList()
 return ({bag:backpack,craft:catalogue,build:catalogue,skills,market:trade,vault:trade,team,goals,settings}[view]||extra)()
}
function render(force=false){
 if(!state||offline)return
 if(panel&&!canShowPanel())closePanel()
 if(state.waiting||!me()){
  if(stamp==='waiting'&&!force)return
  dismiss();display(head,'');display(nav,'');stamp='waiting'
  main.dataset.view='connection'
  main.innerHTML=blank('Waiting for Player '+state.seat,'The PC is connected. Join the game with your controller to bring up your menus.',button('disconnect','Unpair phone'),'p'+state.seat)
  return
 }
 if(state.live&&!state.blocked&&(!follow||follow.manual)&&get('liveTab')!==view)save('liveTab',view)
 if(modal?.intent&&!liveStillValid())cancelStale()
 if(modal&&(modal.revision!==state.revision&&!state.live||state.blocked&&!['unpair','history','checkAction'].includes(modal.type))){dismiss();toast('Party updated. Review your selection.')}
 if(modal?.type==='finder')refreshFinder()
 if(panel&&modal?.type==='status')sheet()
 if(panel&&modal&&['craft','build','readItem','editPins'].includes(modal.type)){
  const mark=JSON.stringify([modal.type,state.items,state.actions,state.recipes,state.buildings])
  if(mark!==modal.liveMark){modal.liveMark=mark;sheet()}
 }
 if(!panel&&!document.hidden&&canShowPanel()&&preferGame())return openPanel()
 display(head,header());display(nav,state.blocked||state.mode!=='phone'?'':navigation())
 for(const el of nav.children)el.setAttribute('aria-current',el.classList.contains('active')?'page':'false')
 if(panel){
  if(stamp!=='game-panel'){
   stamp='game-panel';main.dataset.view='game-panel';main.innerHTML=nativePanel()
  }
  updatePanel();return
 }
 // Keep touches, focus and list position stable as each clock ticks.
 const liveSlice={
  bag:[state.items,state.recipes],craft:[state.items,state.recipes],build:[state.items,state.buildings],
  team:[state.players,state.xp,state.level],skills:[state.skills,state.points],gear:state.gear,feats:state.feats,
  goals:[state.items,state.recipes,state.buildings],more:[state.gear?.length,state.feats?.length]
 }
 const key=[state.live?JSON.stringify(liveSlice[view]??state[view]):state.revision,view,state.mode,state.seat,state.blocked,state.actions,me().downed,me().hp<=0,
  view==='craft'||view==='build'||state.mode==='dashboard'?JSON.stringify(state.jobs):'',
  view==='team'||state.mode==='dashboard'?JSON.stringify(state.players):''].join('|')
 if(!force&&stamp===key)return
 stamp=key
 const input=$('#search'),typing=document.activeElement===input
 const scroll=main.dataset.view===view?$('.filters')?.scrollLeft||0:0
 const listOffset=main.dataset.view===view&&main.dataset.page===String(page)&&main.dataset.filter===filter?$('#slots.stack')?.scrollTop||0:0
 main.dataset.page=page;main.dataset.filter=filter
 main.dataset.view=view
 const next=content()
 // Leave the actual search control in place while the Android keyboard is open.
 if(typing&&view==='bag'&&search&&!state.blocked&&state.mode==='phone'){
  const updated=document.createElement('template')
  updated.innerHTML=next
  const heading=updated.content.querySelector('.title')
  if(heading&&updated.content.querySelector('#search')){
   main.querySelector('.title').replaceWith(heading)
   updated.content.querySelector('#search').remove()
   while(input.nextSibling)input.nextSibling.remove()
   main.append(updated.content)
  }else main.innerHTML=next
 }else main.innerHTML=next
 if($('.filters'))$('.filters').scrollLeft=scroll
 if($('#slots.stack'))$('#slots.stack').scrollTop=listOffset

 if(state.live&&modal&&modal.type!=='finder'&&!modal.intent&&!['unpair','history'].includes(modal.type)){if(modal.type==='learn'&&!find(state.skills,modal.id))dismiss();else sheet()}
}


function show(type,id){
 modal={type,id,revision:state.revision};qty=1;sheet()
 dialog.showModal();dialog.scrollTop=0
}
function sheet(){
 const {type,id}=modal
 if(type==='status'){
  const p=state.players.find(r=>r.seat===Number(id))
  if(!p)return dismiss()
  dialog.dataset.type='status'
  dialog.innerHTML=`<div class="title">${avatar(p)}<h2 class="spread" id="modalName">Player ${p.seat}</h2>${square('dismiss','close','Back to menu')}</div>
   <div class="stack"><div class="entry">${art('heart',24)} ${fmt(p.hp)} / ${fmt(p.maxHp)} ${art('bolt',24)} ${fmt(p.energy)} / ${fmt(p.maxEnergy)}</div>
   ${p.effects.map(e=>`<div class="entry">${art(e.icon,25)}<b class="spread">${esc(e.name)}</b>${e.seconds!=null?time(e.seconds):''}</div>`).join('')}</div>`
  return
 }
 if(type==='readItem'||type==='editPins'){
  const picked=type==='readItem'?item(id):null
  if(type==='readItem'&&!picked)return dismiss()
  dialog.dataset.type=type
  dialog.innerHTML=`<div class="title"><h2 id="modalName">${picked?'Shared supplies':'Shopping list'}</h2>${square('dismiss','close','Back to menu')}</div>${picked?detail(picked):goals()}`
  return
 }
 if(type==='checkAction'){
  dialog.dataset.type=type
  dialog.innerHTML=`<div class="title"><h2 id="modalName">Check the game</h2>${square('dismiss','close','Close')}</div>
   <p>${checkGame}</p><div class="actions">${button('dismiss','Cancel')}${button('checkedAction','I checked the TV','primary')}</div>`
  return
 }
 if(type==='liveAction'||type==='clearPins'||type==='unpair'||type==='history'){
  const a=modal.intent
  const name=a?a.row.name:type==='clearPins'?'Clear pins?':type==='history'?'Clear history?':'Unpair phone?'
  const description=a?(a.type==='use'?`Player ${state.seat} · ${fmt(a.expected)} in the shared backpack`:`Player ${state.seat} · ${esc(a.row.station)} · ${recipeStock(a.row)?'Uses bag and storage':'Uses shared materials'}`):
   type==='clearPins'?'This removes all shopping list pins on this phone.':type==='history'?'This clears local stars, pins and last seen costs.':'Pair again on the PC to return to this player.'
  const action=a?`Confirm ${a.label.toLowerCase()} × 1`:type==='clearPins'?'Clear pins':type==='history'?'Clear history':'Unpair'
  dialog.dataset.type=type
  dialog.innerHTML=`<div class="title">${a?thumb(a.row):''}<h2 class="spread" id="modalName">${esc(name)}</h2>${square('dismiss','close','Close')}</div>
   <p>${description}</p>${a?.type==='craft'?costs(a.row):''}
   <div class="actions">${button('dismiss','Cancel')}${button(a?'commitLive':type==='clearPins'?'resetPins':type==='history'?'clearBooks':'disconnect',action,'primary')}</div>`
  return
 }
 let r=item(id),body='',confirm='',no=false,price=0
 const quantity=(limit=999)=>`<div class="amount"><b>Quantity</b><div class="tight">${button('less',icon('minus'),'square',qty===1,'Decrease quantity')}<strong>${qty}</strong>${button('more',icon('plus'),'square',qty>=limit,'Increase quantity')}</div></div>`
 const amount=()=>`<div class="row"><b>Total</b>${coins(price*qty)}</div>`
 if(type==='give'){
  body=`<p>Choose who receives one serving.</p><div class="stack">${state.players.filter(p=>p.seat!==state.seat).map(p=>button('target:'+p.seat,`${avatar(p)}<div class="spread">Player ${p.seat}${vitals(p)}</div>`,'entry')).join('')}</div>`
 }else if(type==='craft'||type==='build'){
  const craft=type==='craft'
  r=find(craft?state.recipes:state.buildings,id)
  if(!r)return dismiss()
  const running=craft&&state.jobs.some(j=>j.station===r.station)
  const pin=craft||state.live?button('pin:'+id,icon('pin',r.pinned)+(r.pinned?' Pinned':' Pin'),r.pinned?'gold':''):''
  body=`<div class="row"><p>${craft?esc(r.station)+(r.seconds?' · '+time(r.seconds*qty):''):esc(r.description)}</p>${pin}</div>`+(craft&&!state.live?quantity():'')+
   `<div class="card"><div class="kicker">${r.remembered?'Last seen cost':costHeading(recipeStock(r))}</div>${costs(r,qty,true)}</div>`
  no=!!running||!available(r,qty)
  if(state.live&&r.remembered)body+='<p class="gold">Reopen on TV to refresh availability.</p>'
  else if(state.live)body+='<p>'+(!craft?'Place on TV':state.actions!==true?'View only':!r.stations?.[state.seat]?'Open station with LT + A':available(r)?'Ready':'Missing')+'</p>'
  else confirm=running?'Station busy':no?'Missing materials':craft?`Craft × ${qty}`:'Place on TV'
 }else if(type==='learn'){
  r=find(state.skills,id)
  const need=find(state.skills,r.requires)
  body=`<p>${esc(r.description)}</p><p>${fmt(state.points)} shared skill ${state.points===1?'point':'points'} available.</p>`
  no=r.learned||!state.points||(need&&!need.learned)
  if(state.live)body+='<p>Use the controller to learn skills.</p>'
  else confirm=r.learned?'Learned':need&&!need.learned?'Requires '+need.name:'Learn for 1 point'
 }else if(type==='land'){
  r=find(state.lands,id);price=r.price
  body=`<p>Buy this island with shared coins?</p>${amount()}`
  no=state.coins<price;confirm=no?'Not enough coins':'Buy island'
 }else{
  const buy=type==='buy',sell=type==='sell'
  const offer=find(state.market,id)
  const max=buy?offer.stock:type==='withdraw'?r.vault:r.count
  body=`<p>${r.count} in bag · ${buy||sell?offer.stock+' in store':r.vault+' in vault'}</p>${quantity(max)}`
  if(buy||sell){price=offer[type];body+=amount()}
  no=qty>max||(buy&&price*qty>state.coins)
  confirm=no?'Insufficient funds or stock':type[0].toUpperCase()+type.slice(1)+' × '+qty
 }
 const liveCraft=type==='craft'&&liveIntent('craft',id)
 const held=['buy','sell','deposit','withdraw','land','learn'].includes(type)
 dialog.dataset.type=type
 dialog.innerHTML=`<div class="title">${thumb(r)}<h2 class="spread" id="modalName">${esc(r.name)}</h2>${square('dismiss','close','Close')}</div>
 <div class="stack">${body}</div>${liveCraft?`<div class="actions">${button('liveCraft:'+id,'Craft × 1','primary')}</div>`:confirm?`<div class="actions">${button(held?'hold':'confirm',esc((held&&!no?'Hold 1s · ':'')+confirm),'primary'+(held?' hold':''),no)}</div>`:''}`
}
function beginHold(el){
 if(!modal||busy||hold||el.disabled)return
 el.classList.add('holding')
 hold={el,timer:setTimeout(()=>{
  if(!modal||document.hidden||!document.hasFocus()||!el.isConnected)return stopHold()
  stopHold();send(modal.type,modal.id,{quantity:qty})
 },1000)}
}
document.addEventListener('pointerdown',e=>{
 const el=e.target.closest('.hold')
 if(el&&e.isPrimary&&e.button===0){el.setPointerCapture(e.pointerId);beginHold(el)}
})
document.addEventListener('pointermove',e=>{
 if(!hold)return
 const r=hold.el.getBoundingClientRect()
 if(e.clientX<r.left||e.clientX>r.right||e.clientY<r.top||e.clientY>r.bottom)stopHold()
})
document.addEventListener('keydown',e=>{
 if(e.target.matches('.hold')&&[' ','Enter'].includes(e.key)&&!e.repeat)beginHold(e.target)
})
for(const event of ['pointerup','pointercancel','lostpointercapture','keyup','blur'])window.addEventListener(event,stopHold)
document.addEventListener('contextmenu',e=>{if(e.target.closest('.hold'))e.preventDefault()})
dialog.addEventListener('cancel',dismiss)
dialog.addEventListener('click',e=>{if(e.target===dialog&&e.clientY<dialog.getBoundingClientRect().top)dismiss()})
// Retire an in-flight read before reconnecting. A delayed pre-loss response
// must never restore the old confirmation or replace the new player's menu.
// Action requests have their own epoch and are never retried here.
function suspendLive(){
 if(!token||local)return
 polling=false
 if(activeAction){
  activeAction.abort();activeAction=null;busy=false;epoch++
 }
 lost({})
}
window.addEventListener('offline',suspendLive)
window.addEventListener('online',()=>{if(token&&!local)poll()})
document.addEventListener('visibilitychange',()=>{
 stopHold()
 if(document.hidden){
  if(token&&!local)suspendLive()
  else{pausePanel();if(modal?.intent)dismiss()}
 }else poll()
})
document.addEventListener('click',e=>{
 const btn=e.target.closest('[data-act]')
 if(!btn||btn.disabled||busy)return
 const [type,id]=btn.dataset.act.split(':')
 switch(type){
  case 'status':return show('status',id)
  case 'findRows':return openFinder(id||'All')
  case 'findFilter':modal.kind=id;refreshFinder();$('.find-results').scrollTop=0;return
  case 'findRow':return goToRow(id)
  case 'readPanel':{
   const key=activeSlot()?.key
   if(!panel?.pending&&key&&findable())return show(view==='bag'?'readItem':view,key)
   return
  }
  case 'readItem':case 'editPins':return show(type,id)
  case 'preferences':closePanel();preferences=true;return render(true)
  case 'liveUse':return askLive('use',id)
  case 'liveCraft':return askLive('craft',id)
  case 'commitLive':return commitLive()
  case 'resetPins':livePins.clear();dismiss();prepareLive(state);render(true);return toast('Cleared pins on this phone.')
  case 'retryPanel':fallback=false;return change('bag')
  case 'panelItem':return choosePanelItem(Number(id))
  case 'panelPage':return turnPanel(Number(id))
  case 'askHistory':return show('history')
  case 'askUnpair':return show('unpair')
  case 'clearBooks':
   dismiss()
   clearBooks()
   for(const key of Object.keys(books))state[key]=state[key].filter(r=>!r.remembered)
   prepareLive(state);toast('Cleared local history.');break
  case 'demo':return startDemo()
  case 'disconnect':return disconnect()
  case 'dismiss':return dismiss()
  case 'checkedAction':
   unconfirmed=false;save('unconfirmed',null);return dismiss()
  case 'go':return change(id)
  case 'switch':seat=Number(id);state=local.snapshot(seat);return change('bag')
  case 'mode':view='bag';return send('mode',null,{mode:id})
  case 'filter':filter=id;page=0;break
  case 'section':section=id;break
  case 'list':list=!list;break
  case 'search':search=!search;term='';page=0;render(true);if(search)$('#search').focus();return
  case 'next':page++;break
  case 'prev':page=Math.max(0,page-1);break
  case 'select':selected=id;render(true);if(!mounted.matches&&(list||$('.detail').getBoundingClientRect().bottom>innerHeight-nav.offsetHeight)) $('.detail').scrollIntoView({block:'end',behavior:'smooth'});return
  case 'recipes':selected=id;change('craft');if(panel)return openFinder('Ingredient',id);filter='Ingredient';break
  case 'pin':case 'favorite':case 'use':case 'cancelPlacement':return send(type,id)
  case 'target':return send('use',modal.id,{target:Number(id)})
  case 'give':case 'craft':case 'build':case 'learn':case 'land':
  case 'buy':case 'sell':case 'deposit':case 'withdraw':return show(type,id)
  case 'less':case 'more':qty+=type==='less'?-1:1;return sheet()
  case 'confirm':return send(modal.type,modal.id,{quantity:qty})
  default:return
 }
 render(true)
 if(type==='filter')$('.chosen')?.scrollIntoView({block:'nearest',inline:'nearest'})
})
document.addEventListener('input',e=>{
 if(e.target.id==='findTerm'&&modal?.type==='finder'){
  modal.query=e.target.value.trim().toLowerCase();refreshFinder();$('.find-results').scrollTop=0;return
 }
 if(e.target.id==='search'){term=e.target.value;page=0;render(true)}})
document.addEventListener('paste',e=>{
 if(e.target.id!=='pairCode')return
 const digits=e.clipboardData?.getData('text').trim().replace(/[\s-]/g,'')
 if(/^\d{6}$/.test(digits)){e.preventDefault();e.target.value=digits}
})
document.addEventListener('submit',e=>{e.preventDefault();if(e.target.id==='pair')pair({code:e.target.elements.code.value})})
let swipe
document.addEventListener('touchstart',e=>{
 const target=e.target.closest('.grid,.game-frame')
 swipe=target&&e.touches.length===1?{target,point:e.touches[0]}:null
},{passive:true})
document.addEventListener('touchcancel',()=>{swipe=null},{passive:true})
document.addEventListener('touchend',e=>{
 if(!swipe)return
 const {target,point}=swipe
 swipe=null
 if(!target.isConnected||busy||modal||!e.changedTouches.length)return
 const dx=e.changedTouches[0].clientX-point.clientX,dy=e.changedTouches[0].clientY-point.clientY
 if(Math.abs(dx)<48||Math.abs(dx)<2*Math.abs(dy))return
 if(e.cancelable)e.preventDefault()
 if(panel)turnPanel(dx<0?1:-1)
 else $(`[data-act="${dx<0?'next':'prev'}"]`)?.click()
},{passive:false})
function companionBack(){
 if(busy)return true
 if(modal){dismiss();return true}
 if(!state||offline||state.waiting)return false
 if(preferences){preferences=false;render(true);return true}
 if(!panel&&view==='bag'&&search){search=false;term='';render(true);return true}
 if(view!=='bag'){
  change(!tabs[view]&&view!=='team'&&view!=='settings'?'more':'bag')
  return true
 }
 return false
}
if(androidShell)window.companionBack=companionBack
mounted.addEventListener('change',()=>{stopHold();window.scrollTo(0,0);main.scrollTop=0})
function acceptInvite(){
 const invite=new URLSearchParams(location.hash.slice(1)).get('pair')
 if(!invite)return false
 history.replaceState(null,'',location.pathname)
 pair({token:invite})
 return true
}
// Scanning from the open pairing page may only change the URL fragment.
window.addEventListener('hashchange',()=>{if(!token&&!state&&!busy)acceptInvite()})
if(!acceptInvite()){
 if(demoPage)startDemo()
 else if(token)poll()
 else welcome()
}
setInterval(poll,600)
