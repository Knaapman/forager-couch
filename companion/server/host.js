const find = id => document.getElementById(id);
const colours = ['#fff4ce','#71e9fb','#ff46c7','#ff7820'];
const menus = ['Backpack','Craft','Build','Skills','Gear','Feats','Party','Goals','More','Settings','Requests','Vault','Market','Land'];
let showing = '', installing = false, posting = false, polling = false;
let revision = 0, stopped = false, last, sprite;
const player = seat => 'Player '+seat;
const permission = allowed => allowed ? 'Use & craft' : 'View only';
const cards = new Map();

// Recolour the local pixel avatar with the colour assigned by the TV.
function avatar(card,colour) {
  const img = card.querySelector('img');
  card.style.setProperty('--player',colour);
  if (!sprite || img.dataset.colour===colour) return;
  const shade = colour.replace(/[0-9a-f]{2}/gi,hex =>
    Math.round(parseInt(hex,16)*0.76).toString(16).padStart(2,'0'));
  img.src='data:image/svg+xml;charset=utf-8,'+encodeURIComponent(
    sprite.replaceAll('#00f6ff',colour).replaceAll('#19b8db',shade));
  img.dataset.colour=colour;
}
fetch('/art/p2.svg').then(r=>r.ok ? r.text() : null).then(svg=>{
  if(svg?.startsWith('<svg')){sprite=svg;if(last) render(last);}
}).catch(()=>{});

function confirmChoice(title,text,label,accept) {
  const dialog = document.querySelector('dialog');
  find('dialogTitle').textContent = title;
  find('dialogText').textContent = text;
  find('confirm').textContent = label;
  dialog.returnValue = '';
  dialog.onclose = () => { if (dialog.returnValue === 'yes') accept(); };
  dialog.showModal();
}
function allowActions(seat,perform) {
  confirmChoice('Allow actions for '+player(seat)+'?',
    'This phone can spend shared supplies to use items and craft one recipe at a time. Only enable this for a trusted player.',
    'Allow actions',perform);
}
for (let seat=1;seat<=4;seat++) {
  const card=find('player').content.firstElementChild.cloneNode(true);
  cards.set(seat,card);
  card.id='player-'+seat;
  card.querySelector('img').src='/art/p'+seat+'.svg';
  card.querySelector('.primary').onclick = () => {
    installing=false;
    const {pairId,inviteId,actions} = card;
    if(pairId) update('revoke',{seat,pairId});
    else if(inviteId) update('cancel',{seat,inviteId});
    else update('invite',{seat,allow:actions});
  };
  for (const allow of [false,true]) {
    const button=card.querySelector(allow?'.craft':'.view');
    button.onclick=()=>{
      if(card.actions===allow || posting)return;
      const {pairId} = card;
      const perform=()=>{
        if(pairId)return update('access',{seat,pairId,allow});
        card.choice=allow;
        render(last);
      };
      if(allow)allowActions(seat,perform);else perform();
    };
  }
  find('roster').append(card);
}
find('install').onclick=()=>{installing=!installing; if(last) render(last);};
find('stop').onclick=()=>confirmChoice('Stop sharing?',
  'All phones will disconnect. The game and TV controls will keep working.',
  'Stop sharing',()=>update('stop',{}));
find('tips').onclick=()=>{
  find('help').hidden=!find('help').hidden;
  find('tips').setAttribute('aria-expanded',!find('help').hidden);
  if(!find('help').hidden)find('help').scrollIntoView({block:'nearest'});
};

function diagnostics({lan,live,source}) {
  const connected=!live || source?.health==='ready';
  const fallback={
    waiting:'Waiting for a co-op world',
    stale:'Waiting for fresh game data',
    incompatible:'Waiting for this game instance',
    invalid:'Cannot read game data',
    stopped:'Sharing has stopped'
  };
  find('connection').dataset.warn=!connected;
  const count=source?.joined??0;
  find('diagnosis').textContent=!live?'Simulated party':!connected?
    fallback[source?.health]||'Connecting…':(source.panels?'Game view':'Dashboard')+
    ' · '+count+(count===1?' player':' players');
  find('phoneHelp').textContent=lan?
    'Use the same home network. Open the phone address manually if scanning fails. Guest Wi-Fi and VPNs may block local connections. On Windows, check that the host can use your private network.':
    'This session is limited to this PC. Restart the host with --lan to connect phones over home Wi-Fi.';
  find('gameHelp').textContent=!live?'This demo uses sample items. In a co-op world, have Player 2 hold Select (View) + Start for 3 seconds, then press A to start sharing.':!connected?
    'Load a co-op world. If the game stays disconnected, stop sharing. On Player 2’s controller, hold Select (View) + Start for 3 seconds, then press A.':
    'Player 2 can hold Select (View) + Start for 3 seconds to manage phones on the TV. Press Y for the Android download. Phones can reconnect for 15 minutes.';
}

function renderPlayer({live,invitation,source},{seat,status,waiting,pairId,actions,lastSeen,color,activity,job}) {
  const card=cards.get(seat);
  const primary=card.querySelector('.primary');
  const pending=invitation?.seat===seat, free=status==='free';
  if(card.pairId!==pairId || card.inviteId!== (pending ? invitation.inviteId : undefined)) card.choice=undefined;
  card.pairId=pairId;
  card.inviteId=pending ? invitation.inviteId : undefined;
  card.actions=pending ? invitation.allow : free ? card.choice??false : !!actions;
  card.dataset.active=pending && !installing;
  card.dataset.status=status;
  avatar(card,color||colours[seat-1]);
  card.querySelector('h2').textContent=player(seat);
  const elapsed=lastSeen<60 ? lastSeen+'s' : Math.floor(lastSeen/60)+'m';
  card.querySelector('.presence').textContent=pending?'Code ready':
    free?(waiting?'Waiting for player':'TV only'):
    status==='online'?'Connected':'Offline for '+elapsed;
  let note='Choose access before pairing';
  if(!live) note='Demo inventory';
  if(pending) note='Waiting for phone';
  if(!free) {
    note=status==='away'?'Reconnect or unpair':
      waiting?'Join the game on the TV':
      source?.blocked?'Continue on TV':
      Number.isInteger(activity)?menus[activity]:
      job?.queued?'Queued':
      job?.free?'Station free':
      job?'Crafting'+(job.percent==null?'':' · '+job.percent+'%'):
      'Phone connected';
  }
  card.querySelector('.activity').textContent=note;
  card.querySelector('.access').hidden=!live;
  card.querySelector('.access').setAttribute('aria-label',player(seat));
  for (const allow of [false,true]) {
    const button=card.querySelector(allow?'.craft':'.view');
    button.textContent=permission(allow);
    button.disabled=pending || (allow && source?.health==='ready' && !source?.actions);
    button.setAttribute('aria-pressed',String(card.actions===allow));
    button.setAttribute('aria-label',player(seat)+' · '+permission(allow));
  }
  primary.textContent=pending?'Cancel code':free?'Pair':'Unpair';
  primary.className=pending||!free?'primary quiet':'primary';
  primary.setAttribute('aria-label',primary.textContent+' '+player(seat).toLowerCase());
}

function render(data) {
  last=data;
  const {lan,phoneUrl,invitation,seats,live,apk,managed,source}=data;
  const count=seats.filter(s=>s.status==='online').length;
  const paired=seats.filter(s=>s.status!=='free').length;
  find('mode').textContent=live?count+' of 4 connected':'Family demo';
  find('mode').dataset.warn=!live;
  find('guide').textContent=!live?'Practice together with sample items. Your save stays untouched.':
    'Match the player numbers on the TV. Players without a phone can keep using their controller.';
  find('stop').hidden=!managed;
  find('heading').textContent=count?count+(count===1?' phone connected':
    ' phones connected'):'Ready to pair';
  find('instructions').textContent=paired===4?'Every player has a phone. Unpair one to switch devices.':lan?
    'Use the same home Wi-Fi. Select Pair and scan the code with the phone camera.':
    'Select Pair to test a player in a new tab. Restart with --lan to connect real phones.';
  find('network').textContent=lan?'Phone address':'This PC only';
  find('address').href=find('address').textContent=phoneUrl;
  find('notice').textContent=(live?'Use & craft spends shared supplies. ':'')+
    (lan?'Use only on a trusted network. Local HTTP is unencrypted. Keep codes private.':
      'Only this computer can connect.');
  diagnostics(data);
  find('install').hidden=!apk;
  if(!apk)installing=false;
  find('install').textContent=installing?'Back to pairing':'Android app';
  for(const seat of seats)renderPlayer(data,seat);
  const key=installing?'install':invitation?.url??'';
  find('empty').hidden=!!key;
  find('invite').hidden=!key;
  document.querySelector('aside').classList.toggle('showing',!!key);
  if(key){
    find('which').textContent=installing?'Get the Android app':
      (lan?'Scan for ':'Connect ')+player(invitation.seat);
    find('scope').textContent=installing?'Also available with Y on the TV':
      live?permission(invitation.allow):'Family demo';
    if(key!==showing) find('qr').src=installing?'/host/qr.svg?install':'/host/qr.svg?'+Date.now();
    find('manual').hidden=installing;
    find('code').textContent=invitation?.code||'';
    find('alternative').textContent=(lan?'Or enter this code at ':
      'Enter this code at ')+phoneUrl;
    find('copy').href=installing?'/CouchCompanion.apk':invitation.url;
    find('copy').textContent=installing?'Download APK':'Open on this PC';
    find('copy').hidden=!installing&&lan;
    find('qr').hidden=!lan;
  }
  showing=key;
  if(invitation)find('expiry').textContent='Expires in '+invitation.seconds+'s';
}

async function update(action,body) {
  if(posting || stopped || (!action && polling))return;
  const id=++revision;
  if(action)posting=true;else polling=true;
  try {
    const res=await fetch('/host/'+(action||'panel'), {
      ...(action?{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)}:{}),
      signal:AbortSignal.timeout(3500),cache:'no-store'
    });
    const data=await res.json();
    if(id!==revision)return;
    if(!res.ok)throw new Error(data.message);
    find('error').hidden=true;
    if(action==='stop'){
      stopped=true;
      find('page').hidden=find('mode').hidden=find('stop').hidden=true;
      find('closed').hidden=false;
      return;
    }
    render(data);
  } catch(e) {
    if(id!==revision)return;
    find('error').textContent=e instanceof TypeError || e.name==='TimeoutError'?
      'Host unavailable. On Player 2’s controller, hold Select (View) + Start for 3 seconds, then press A to start sharing.':
      'Pairing changed. Check the player and try again.';
    find('error').hidden=false;
    find('invite').hidden=true;
    showing='';
  } finally {if(action) posting=false;else polling=false;}
}
update();
setInterval(()=>update(),1000);
