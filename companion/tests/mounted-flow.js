async page=>{
 await page.unrouteAll({behavior:'wait'})
 const url='http://127.0.0.1:4378'
 const info=await (await page.request.get(url+'/host/panel')).json()
 if(info.live!==false||info.lan!==false)throw Error('Requires the disposable loopback demo on port 4378')
 await page.addInitScript(origin=>{
  if(location.origin!==origin)return
  sessionStorage.clear()
  Object.defineProperties(navigator,{language:{value:'nl-NL',configurable:true},languages:{value:['nl-NL','nl'],configurable:true}})
 },url)
 await page.goto(url)
 const mock=await page.context().newPage()
 await mock.setViewportSize({width:900,height:400})
 await mock.setContent('<style>body{background:#2d2843;color:white;font:21px monospace}b{position:absolute;background:#5b576f;display:grid;place-items:center;box-sizing:border-box;border:3px solid #6a6383}aside{position:absolute;left:534px;top:62px;width:346px;height:322px;background:#433d59}</style>Panel test • simulated objects'+Array.from({length:15},(_,i)=>'<b style="left:'+(24+100*(i%5))+'px;top:'+(62+100*Math.floor(i/5))+'px;width:92px;height:92px">'+(i+1)+'</b>').join('')+'<aside>Details</aside>')
 const png=await mock.screenshot();await mock.close()
 let blocked=null,disabled=false,actions=true,count=18,station=0,rev=12,last=null,requests=[],writes=[],errors=[],jobs=[]
 let stored=8242,recipesOpen=true,recovered=null,receiptReads=0
 page.on('pageerror',e=>errors.push(String(e)))
 await page.route('**/api/state*',async route=>{
  const response=await route.fetch()
  const data=await response.json()
  Object.assign(data,{live:true,panels:true,blocked,revision:++rev,actions,jobs,worldSession:'1'.repeat(32)})
  data.players[0].generation=11
  data.players[0].effects=[{name:'Magic Potion',icon:'potion'},{name:'Shield',icon:'shield',seconds:45}]
  data.items=Array.from({length:27},(_,i)=>({id:'item-'+(54+i),useKind:i===0?1:i===1?2:0,icon:i===0?'berry':'wood',name:i===0?'Berries':i===1?'Potion':'Sample '+i,count:i===2?0:count,category:i<2?'Food':'Materials',description:'Replenishes energy.'}))
  data.recipes=Array.from({length:19},(_,i)=>({id:'item-'+(123+i),icon:'brick',name:i===17?'Brick':'Recipe '+i,station:i>=17?'Furnace':'Workshop',stations:[0,i>=17?station:0,900,0,0],needs:{'item-55':i===18?23:2,'item-54':1}}))
  // The bag has no item-25 row. Two recipes share one vault balance.
  const brick=data.recipes[17]
  Object.assign(brick,{needs:{'item-25':2},stock:{'item-25':stored},ingredientNames:{'item-25':'Clay'}})
  data.recipes.push({...brick,id:'item-142',name:'Tile',needs:{...brick.needs,'item-55':1},stock:{...brick.stock,'item-55':0}})
  if(!recipesOpen)data.recipes=[]
  data.buildings=[{id:'structure-3',name:'Furnace',description:'Use heat',needs:{'item-55':3,'item-54':2}}]
  for(let key of ['gear','feats','requests','vault','lands','market'])data[key]=[{name:'Visible '+key,description:'Sample text',icon:'brick'}]
  data.skills=[]
  const receipt=new URL(route.request().url()).searchParams.get('receipt')
  if(receipt){
   ++receiptReads
   data.actionReceipt=receipt===recovered?{id:receipt,ok:true,message:'Fruit used once.'}:
    {id:receipt,uncertain:true,message:'No confirmation.'}
  }
  last=data
  await route.fulfill({response,json:data})
 })
 await page.route('**/api/action',async route=>{
  writes.push(route.request().postDataJSON())
  await route.fulfill({status:200,json:{ok:true,message:'Confirmed'}})
 })
 await page.route('**/api/panel?*',async route=>{
  requests.push(route.request().url().split('?')[1])
  await route.fulfill(disabled?{status:204}:{status:200,body:png,contentType:'image/png'})
 })
 await page.request.post(url+'/host/revoke',{data:{seat:1}})
 const invite=(await (await page.request.post(url+'/host/invite',{data:{seat:1}})).json()).invitation
 const img=page.locator('.game-frame img')
 const visible=async()=>await img.waitFor({state:'visible',timeout:3300})
 const act=async key=>await page.locator('[data-act="'+key+'"]').first().click({timeout:2600})
 const click=async name=>page.getByRole('button',{name,exact:true}).first().click({timeout:2600})
 const shot=async()=>{await page.waitForTimeout(170)}
 await page.setViewportSize({width:640,height:300})
 if(!await page.evaluate(()=>navigator.language==='nl-NL'&&document.documentElement.lang==='en'&&document.querySelector('.intro h1')?.textContent==='Join your party'))throw Error('Pairing should always open in English')
 await page.getByRole('textbox').fill(invite.code)
 await click('Pair phone');await visible();await shot('joined')
 const issues=[]
 for(const [width,height]of [[640,300],[915,412],[568,320],[500,270],[1280,720],[412,800],[800,380]]){
  await page.setViewportSize({width,height})
  const english=await page.evaluate(()=>document.documentElement.lang==='en'&&
   document.querySelector('nav [data-act="go:bag"]')?.textContent.trim()==='Backpack'&&
   document.querySelector('[data-act="findRows"]')?.getAttribute('aria-label')==='Search or filter')
  if(!english)throw Error('Expected English menus at '+width+'×'+height)
  const bounds=await img.boundingBox()
  if(!bounds||bounds.x<0||bounds.y<0||bounds.x+bounds.width>width+.1||bounds.y+bounds.height>height+.1||Math.abs(bounds.width/bounds.height-2.25)>.02) throw Error('Bad fit '+JSON.stringify(bounds))
  const sizes=await page.evaluate(()=>[...document.querySelectorAll('header,nav,main,.panel-commands,.frame-items button:first-child')].map(el=>[el.tagName,el.scrollWidth-el.clientWidth,el.scrollHeight-el.clientHeight,el.offsetWidth,el.offsetHeight]))
  if(sizes.some(([tag,x,y,w,h])=>x>1||y>1||tag==='BUTTON'&&(w<44||h<44)))issues.push([width,sizes])
  if(width===500)await shot('small')
 }
 await act('status:1');await shot('status');await act('dismiss');await act('favorite:item-54')
 await act('findRows');await act('findFilter:Favorites');await shot('starred')
 await act('findRow:item-54');await visible()
 await act('readPanel');await shot('read');await act('dismiss')
 await click('Eat × 1')
 let release
 const held=new Promise(resolve=>{release=resolve})
 let started
 const beforeLoss=new Promise(resolve=>{started=resolve})
 await page.route('**/api/state',async route=>{
  started()
  await held
  await route.fulfill({status:401,json:{message:'Retired read'}})
 },{times:1})
 await beforeLoss
 await page.evaluate(()=>window.dispatchEvent(new Event('offline')))
 if(await page.locator('dialog[open]').count()||writes.length)throw Error('Stale action survived connection loss')
 await page.evaluate(()=>window.dispatchEvent(new Event('online')))
 await visible()
 release()
 await page.waitForTimeout(200)
 if(await page.locator('#pair,dialog[open]').count()||writes.length)throw Error('Stale read invalidated reconnection')
 await click('Eat × 1');await click('Cancel');await click('Eat × 1')
 let releaseAction,startAction
 const actionHeld=new Promise(resolve=>{releaseAction=resolve})
 const actionSent=new Promise(resolve=>{startAction=resolve})
 await page.route('**/api/action',async route=>{
  writes.push(route.request().postDataJSON())
  recovered=writes.at(-1).requestId
  count--
  startAction()
  await actionHeld
  await route.fulfill({status:401,json:{message:'Retired action response'}})
 },{times:1})
 // Simulate a response already queued for delivery when the old fetch is aborted.
 await page.evaluate(()=>{
  const fetchRequest=window.fetch
  window.fetch=(url,options)=>{
   if(url!=='/api/action')return fetchRequest(url,options)
   window.fetch=fetchRequest
   return fetchRequest(url,{...options,signal:undefined})
  }
 })
 await page.locator('[data-act="commitLive"]').evaluate(button=>{button.click();button.click()})
 await actionSent
 await page.evaluate(()=>{
  Object.defineProperty(document,'hidden',{value:true,configurable:true})
  document.dispatchEvent(new Event('visibilitychange'))
 })
 if(await page.locator('dialog[open]').count())throw Error('Confirm survived phone sleep')
 await page.evaluate(()=>{delete document.hidden;document.dispatchEvent(new Event('visibilitychange'))})
 await page.getByText('Fruit used once.',{exact:true}).waitFor({timeout:2600})
 await visible()
 releaseAction()
 await page.waitForTimeout(200)
 if(await page.locator('#pair,dialog[open]').count()||writes.length!==1||receiptReads!==1)
  throw Error('Late action response interrupted recovery or resent the confirmation')
 await act('findRows');await page.locator('#findTerm').fill('Sample 23');await act('findRow:item-77')
 await visible()
 if(!requests.at(-1).includes('page=1&item=77'))throw Error('wrong item '+requests.at(-1))
 station=451
 await page.locator('[data-act="liveCraft:item-140"]').waitFor({timeout:2500})
 await visible();await shot('craft')
 if(!requests.at(-1).includes('menu=1&page=1&item=17'))throw Error('did not focus own station '+requests.at(-1))
 await act('pin:item-140')
 await act('findRows');await act('findFilter:At my station');await shot('recipes')
 await act('findFilter:Ready')
 if(!await page.locator('[data-act="findRow:item-140"]').count())throw Error('Vault-only recipe missing from Ready')
 await act('findFilter:Missing')
 if(await page.locator('[data-act="findRow:item-140"]').count()||
    !await page.locator('[data-act="findRow:item-142"]').getByText('1 Potion',{exact:true}).count())throw Error('Missing filter ignored inclusive stock or explicit zero')
 // A recipe with no stock field still uses bag counts from an older host.
 await act('findRow:item-141');await visible();await act('craft:item-141')
 if(!await page.getByText('Missing 6',{exact:true}).count())throw Error('missing deficit after recovered use')
 await shot('shortage');await act('dismiss');await act('panelItem:19');await act('pin:item-142')
 await act('panelItem:17');await act('craft:item-140')
 const sheet=page.locator('dialog[open]')
 if(!await sheet.getByText('Clay',{exact:true}).count()||!await sheet.getByText('8,242 / 2',{exact:true}).count())throw Error('Vault stock missing from recipe details')
 await act('dismiss');await click('Craft × 1')
 if(!await sheet.getByText('8,242 / 2',{exact:true}).count())throw Error('Vault stock missing from confirmation')
 const confirmCraft=sheet.getByRole('button',{name:'Confirm craft × 1',exact:true})
 await confirmCraft.focus()
 const originalButton=await confirmCraft.elementHandle()
 stored+=2
 await sheet.getByText('8,244 / 2',{exact:true}).waitFor({timeout:2500})
 await page.waitForTimeout(1300)
 if(writes.length!==1||!await originalButton.evaluate(el=>el.isConnected&&document.activeElement===el))throw Error('Passive production changed the focused craft review or committed it')
 // Still above the initial balance, but lower than the amount just displayed.
 stored--
 await page.locator('dialog').waitFor({state:'hidden',timeout:2500})
 if(writes.length!==1)throw Error('Stock changed but a stale craft was sent')
 // Closing with B during review must abandon the action AND restore the previous bag page.
 await click('Craft × 1')
 await confirmCraft.waitFor({timeout:2000})
 station=0
 await sheet.waitFor({state:'hidden',timeout:2500})
 await page.locator('[data-act="favorite:item-77"]').waitFor({timeout:2500});await visible()
 if(writes.length!==1)throw Error('Closing a station during review sent an action')
 station=451
 await page.locator('[data-act="liveCraft:item-140"]').waitFor({timeout:2500});await visible()
 await act('findRows')
 station=0
 await sheet.locator('[data-act="findRow:item-140"]').getByText('View only',{exact:true}).waitFor({timeout:2500})
 await act('dismiss')
 await page.locator('[data-act="favorite:item-77"]').waitFor({timeout:2500});await visible()
 station=451
 await page.locator('[data-act="liveCraft:item-140"]').waitFor({timeout:2500});await visible()
 await click('Craft × 1');await click('Confirm craft × 1');await visible()
 if(writes[1]?.type!=='craft'||writes[1].id!=='item-140'||writes[1].expected!==451)throw Error('Vault-only craft did not reach the right station')
 jobs=[
  {seat:1,stationId:451,name:'Tile',station:'Furnace',quantity:2,percent:-1,free:false,queued:true},
  {seat:1,stationId:451,name:'Brick',station:'Furnace',quantity:1,percent:45,free:false},
  {seat:1,stationId:451,name:'Brick',station:'Furnace',quantity:0,percent:-1,free:true},
  {seat:2,stationId:451,name:'Other player order',station:'Furnace',quantity:1,percent:-1,free:false,queued:true}
 ];station=0
 await page.locator('[data-act="favorite:item-77"]').waitFor({timeout:2500});await visible()
 await shot('work')
 await act('findRows');await page.getByRole('heading',{name:'Find an item',exact:true}).waitFor({timeout:2000});await act('dismiss')
 await page.setViewportSize({width:500,height:270});await act('go:craft');await visible();await shot('small-craft')
 await act('findRows');await sheet.getByRole('heading',{name:'Find a recipe',exact:true}).waitFor({timeout:2000})
 const production=sheet.locator('.production'),queued=production.locator('.work-order.queued')
 if(!await queued.getByText('Tile × 2 · Furnace',{exact:true}).count()||
    !await queued.getByText('Queued',{exact:true}).count()||
    !await queued.getByText('X on TV',{exact:false}).count()||
    await queued.locator('.bar,button').count()||
    await production.getByText(/Other player order|Station free/).count()||
    !await production.locator('.work-order:not(.queued) .bar').count()||
    !await production.getByText('45%',{exact:true}).count()||writes.length!==2)
  throw Error('Queued work must stay private, read-only and separate from progress')
 await act('dismiss')
 await page.setViewportSize({width:800,height:380})
 if(await page.getByText('Craft × 1').count())throw Error('foreign station craft')
 await act('go:goals');await visible();await act('editPins');await shot('pins')
 if(!await sheet.getByText('8,243 / 4',{exact:true}).count())throw Error('Shared storage should only be counted once across pins')
 recipesOpen=false
 await sheet.getByText('Need 4',{exact:true}).waitFor({timeout:2500})
 if(await sheet.getByText(/8,243|Missing/).count())throw Error('Remembered recipe kept stale availability')
 await act('dismiss')
 for(let n=0;n<9;n++){
  await act('go:more');await visible();await act('panelItem:'+n);await visible()
 }
 await act('panelItem:0')
 await page.getByText('Player 1 · Live').waitFor({timeout:1600})
 await act('go:bag');await visible()
 await act('findRows');await act('findRow:item-54');await visible()
 await click('Eat × 1');actions=false
 await page.locator('dialog').waitFor({state:'hidden',timeout:2400})
 if(await page.getByText('Eat × 1').count())throw Error('Read-only access retained a spend button')
 blocked='settings'
 await page.getByText('Player 1 paired').waitFor({timeout:2600})
 if(!await page.getByText('If Phones was opened from Settings, press B twice.',{exact:false}).count())throw Error('Missing direct and Settings return guidance')
 blocked=null;await visible()
 disabled=true
 await page.locator('#slots').waitFor({timeout:5300})
 actions=true;recipesOpen=true;station=451
 await page.locator('[data-act="craft:item-140"]').waitFor({timeout:2500})
 await act('filter:Ready');await act('craft:item-140')
 if(!await sheet.getByText('8,243 / 2',{exact:true}).count()||!await sheet.getByText('Craft × 1',{exact:true}).count())throw Error('Compact view dropped vault-only craft')
 await act('dismiss')
 await page.route('**/api/action',async route=>{
  writes.push(route.request().postDataJSON())
  await route.abort('failed')
 },{times:1})
 await act('craft:item-140');await click('Craft × 1');await click('Confirm craft × 1')
 await page.getByText('No confirmation. Check the game before issuing another command.',{exact:true}).waitFor({timeout:3800})
 await act('craft:item-140');await click('Craft × 1')
 await sheet.getByText('Check the game',{exact:true}).waitFor({timeout:2000})
 await click('I checked the TV')
 if(await page.locator('dialog[open]').count()||writes.length!==3)throw Error('Acknowledging an uncertain outcome sent another action')
 if(issues.length)throw Error('Layout overflow or small tap target '+JSON.stringify(issues))
 if(writes.length!==3||errors.length)throw Error(JSON.stringify({writes,errors}))
 return {issues,requests:requests.length,writes:writes.map(x=>x.type),errors}
}
