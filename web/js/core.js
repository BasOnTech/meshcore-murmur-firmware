const originalHtml='<!doctype html>'+document.documentElement.outerHTML;
// Translation: the English text is the key of i18n/web/<lang>.json. L('text'), L`text ${x}` (the key has
// {0}, {1}… for the values), plural(n,'{n} message','{n} messages') takes its forms from the key "{n} message|{n} messages".
const LANG=globalThis.MeshMeshLang||'en',DICT=LANG==='en'?null:globalThis.MeshMeshWebDict||null,PLURAL=new Intl.PluralRules(LANG);
function L(s,...v){
 if(!Array.isArray(s)){const t=DICT&&DICT[s];return typeof t==='string'&&t?t:s}
 let key=s[0];for(let i=1;i<s.length;i++)key+='{'+(i-1)+'}'+s[i];
 const t=DICT&&DICT[key];return (typeof t==='string'&&t?t:key).replace(/\{(\d+)\}/g,(m,i)=>i<v.length?v[i]:m)}
// The markup written in this file: its text, readable attributes and the default map name.
(()=>{if(!DICT)return;
 const tx=s=>{const m=/^(\s*)([\s\S]*?)(\s*)$/.exec(s),t=m[2]&&DICT[m[2]];return typeof t==='string'&&t?m[1]+t+m[3]:s};
 document.title=tx(document.title);
 const w=document.createTreeWalker(document.body,NodeFilter.SHOW_TEXT|NodeFilter.SHOW_ELEMENT);
 for(let n=w.nextNode();n;n=w.nextNode()){
  if(n.nodeType===3){if(!n.parentElement.closest('script,style,textarea'))n.data=tx(n.data);continue}
  for(const a of ['title','placeholder','aria-label','value'])if(n.hasAttribute(a))n.setAttribute(a,tx(n.getAttribute(a)))}})();
const $=id=>document.getElementById(id);
let auth='',status={},config={},history=[],peers=[],mapInfo={},navInfo={},areas=[],conn=null,radarData=null;
let route='home',param='',fetchedAt=Date.now(),clockBase={unix:0,at:0},refreshing=false,timer=null,uploading=false,standaloneMode=false;
let recipient='ALL',eventSeen=null,readInit=false,trackAt=0,deleteArmed='',wifiArmed=0,scopeRef=null,scopeManual=false,radarTimer=null,radarBusy=false;
let chans=null,chTab='tag',probeTimer=0;
let mapState={lat:0,lon:0,z:14,center:false,follow:false};const tileCache=new Map(),tilePending=new Set(),drafts=new Map(),cameFrom={};let chatRows=[],replyTo=null;
const HUES=['#2f7d6f','#3f6fb5','#8a5cc2','#b5693f','#4f8a3a','#a8466a','#3a8aa0','#8f7a2e'];
// Board family: 'compact' (128x64 screen, one button) or 'full' (320x240 screen and keyboard). Older firmware: board only.
const heltec=()=>status.family?status.family==='compact':status.board==='heltec_v4';
const noWifi=()=>status.wifi_radio===false;
const extGps=()=>status.board==='heltec_v4',boardName=()=>status.board_name||(heltec()?'Heltec V4':'ThinkNode M9');

// Helpers: storage (per browser, may be unavailable), escaping, icons, plurals.
function store(key,value){try{if(value===undefined)return JSON.parse(localStorage.getItem('mm-'+key));localStorage.setItem('mm-'+key,JSON.stringify(value))}catch{return null}}
const esc=s=>String(s??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const ic=(name,cls='')=>`<svg class="ic ${cls}"><use href="#i-${name}"/></svg>`;
function plural(n,one,other){
 const f=DICT&&DICT[one+'|'+other];
 const r=f&&(typeof f==='string'?f:f[PLURAL.select(n)]||f.other);
 if(r)return r.includes('{n}')?r.replace('{n}',n):n+' '+r;
 const w=n===1?one:other;return w.includes('{n}')?w.replace('{n}',n):n+' '+w}
const bytes=s=>new TextEncoder().encode(s).length;
function notify(text,tone='accent',kind='action'){
 const prefs=typeof alerts==='undefined'?{}:alerts,show=kind==='incoming'?prefs.banners!=='off'&&(prefs.banners!=='mention'||tone==='warn'):prefs.actions!=='off'&&(prefs.actions!=='errors'||tone==='bad');
 if(!show){if(tone==='bad'){const page=document.querySelector('.page:not([hidden])')||$('login');let e=page.querySelector('.inline-error');if(!e){e=document.createElement('p');e.className='inline-error bad small';e.setAttribute('role','alert');page.prepend(e)}e.textContent=text}return}
 const n=$('notice');n.textContent=text;n.style.setProperty('--tone',`var(--${tone})`);clearTimeout(notify.timer);notify.timer=setTimeout(()=>n.textContent='',4000)}
async function request(path,data){const r=await fetch(path,{method:data===undefined?'GET':'POST',headers:{Authorization:auth,'Content-Type':data instanceof Uint8Array?'application/octet-stream':'application/json'},body:data===undefined?undefined:data instanceof Uint8Array?data:JSON.stringify(data)});const text=await r.text();if(!r.ok)throw Error(text||r.status);try{return JSON.parse(text)}catch{return text}}
async function command(line){const r=await request('/api/command',{command:line});if(typeof r==='string'&&r.startsWith('ERR'))throw Error(r);return r}
async function run(line,ok,tone='ok'){try{const r=await command(line);notify(ok||r,tone);await refresh()}catch(e){notify(e.message,'bad')}}

// Time: the device clock and its UTC offset, as on the status bar.
function deviceNow(){return clockBase.unix?clockBase.unix+(Date.now()-clockBase.at)/1000:0}
// The board's local time as a Date whose UTC fields read local: its time zone (config.time_zone, an IANA name of
// core/TimeZone.h) with the browser's zone data, summer time included; "" - the fixed UTC offset.
const zoneFormats={};
function zoneOffset(unix,zone){try{const f=zoneFormats[zone]||(zoneFormats[zone]=new Intl.DateTimeFormat('en-US',{timeZone:zone,hourCycle:'h23',year:'numeric',month:'2-digit',day:'2-digit',hour:'2-digit',minute:'2-digit',second:'2-digit'}));
 const p=Object.fromEntries(f.formatToParts(new Date(unix*1000)).map(x=>[x.type,x.value]));return Math.round((Date.UTC(+p.year,p.month-1,+p.day,+p.hour,+p.minute,+p.second)/1000-Math.floor(unix))/60)}catch{return null}}
function local(unix){if(!unix||unix<1700000000)return null;const z=config.time_zone?zoneOffset(unix,config.time_zone):null;return new Date((unix+(z??config.utc_offset??0)*60)*1000)}
const two=n=>String(n).padStart(2,'0');
// An hour and minute in the board's format (config.time_format, ui/TimeText.h): "21:05" or "9:05 PM"; s - the seconds too.
function hourText(h,m,s){const tail=':'+two(m)+(s===undefined?'':':'+two(s));return config.time_format==='12h'?(h+11)%12+1+tail+' '+(h<12?L('AM'):L('PM')):h+tail}
const utcHour=d=>hourText(d.getUTCHours(),d.getUTCMinutes());
function clockText(){const d=local(deviceNow());return d?utcHour(d):'--:--'}
function timeText(at){const d=local(at),now=local(deviceNow());if(!d)return'';return now&&d.toISOString().slice(0,10)!==now.toISOString().slice(0,10)?two(d.getUTCDate())+'-'+two(d.getUTCMonth()+1):utcHour(d)}
// In a bubble: the time of reception (of sending for our own), with the date when it is not today.
function stampText(at){const d=local(at),now=local(deviceNow());if(!d)return'';const hm=utcHour(d),day=d.toISOString().slice(0,10);return !now||day===now.toISOString().slice(0,10)?hm:two(d.getUTCDate())+'-'+two(d.getUTCMonth()+1)+(day.slice(0,4)===now.toISOString().slice(0,4)?'':'-'+day.slice(2,4))+' '+hm}
function ago(s){s=Math.max(0,s|0);return s<60?L('now'):s<3600?L`${s/60|0} min`:s<86400?L`${s/3600|0} h`:L`${s/86400|0} d`}
const age=p=>p.age_seconds+(Date.now()-fetchedAt)/1000;

// Conversations: the same filters as the screen (src/ui/Ui.cpp belongs()).
// Group channels (/api/channels, src/mesh/Channels.cpp): Public is "ALL", the others "FF" and 14 hex digits; node IDs never start with FF.
const isChan=id=>id==='ALL'||/^FF[0-9A-F]{14}$/.test(id),dest=m=>m.destination==='FFFFFFFFFFFFFFFF'?'ALL':m.destination,chan=id=>chans?.channels?.find(c=>c.id===id);
function matches(m,id){const d=dest(m);return isChan(id)||isChan(d)?d===id:m.outgoing?d===id:m.source===id&&(d===status.node||m.protocol===1)}
function other(m){const d=dest(m);return isChan(d)||m.outgoing?d:m.source}
const peer=id=>peers.find(p=>p.id===id);
function nodeName(id){return id==='ALL'?'Public':isChan(id)?chan(id)?.name||L('Channel'):peer(id)?.name||history.find(m=>m.source===id)?.name||id}
// Public, the joined channels, then direct conversations; a removed channel keeps its history out of sight.
function conversationIds(){const ids=['ALL',...(chans?.channels||[]).map(c=>c.id).filter(id=>id!=='ALL'),...new Set([...[...history,...outbox].reverse().map(other).filter(id=>!isChan(id)),...peers.filter(p=>p.favourite&&p.type===1).map(p=>p.id)])];if(route==='chat'&&!ids.includes(recipient))ids.push(recipient);return ids}
let readMarks=store('read')||{};
function unread(id){const at=readMarks[id]||0;return history.filter(m=>matches(m,id)&&!m.outgoing&&m.time>at).length}
function unreadTotal(){return conversationIds().reduce((n,id)=>{const a=alertMode(id);return n+(a==='off'?0:a==='mention'?unreadMentions(id):unread(id))},0)}
function unreadMentions(id){const at=readMarks[id]||0;return history.filter(m=>matches(m,id)&&!m.outgoing&&m.time>at&&mentioned(m)).length}
function markRead(id=recipient){let at=0;for(const m of history)if(matches(m,id)&&!m.outgoing)at=Math.max(at,m.time);if(at>(readMarks[id]||0)){readMarks[id]=at;store('read',readMarks)}}
function messageLimit(){return isChan(recipient)?(status.public_message_limit||134):151}

// Notifications of the page: per kind (direct, channels, Public) "all", "mention" (the "@[name]" of
// MeshCore apps or a keyword) or "off", a conversation may override its kind. Kept in this browser.
const ALERT_DEFAULT={banners:'all',actions:'all',dm:'all',chan:'all',pub:'mention',chess:true,nodes:false,sound:true,system:false,words:[],quiet:false,from:'23:00',to:'07:00',per:{}};
let alerts={...ALERT_DEFAULT,...store('alerts')};alerts.per={...alerts.per};alerts.words=[...alerts.words];let alertSeen=null,peersSeen=null,alertTab='feed',alertFilter='all',alertSort='new',alertLog=store('alert-log')||[];
const ALERT_MODES={all:L('All'),mention:L('Mentions'),off:L('Off')},alertKind=id=>id==='ALL'?'pub':isChan(id)?'chan':'dm';
function saveAlerts(){store('alerts',alerts)}
const alertMode=id=>alerts.per[id]||alerts[alertKind(id)];
function mentioned(m){const t=String(m.text).toLowerCase(),n=String(config.name||status.name||'').toLowerCase();return !!n&&t.includes('@['+n+']')||alerts.words.some(w=>w&&t.includes(w.toLowerCase()))}
// A received message: 'mention', 'message' or null (no notification).
function alertFor(m){const a=alertMode(other(m));return a==='off'?null:mentioned(m)?'mention':a==='all'?'message':null}
function quietNow(){if(!alerts.quiet)return false;const d=new Date(),n=d.getHours()*60+d.getMinutes(),p=s=>{const [h,m]=String(s).split(':').map(Number);return (h||0)*60+(m||0)},a=p(alerts.from),b=p(alerts.to);return a<=b?n>=a&&n<b:n>=a||n<b}
const sysAlertsUsable=typeof Notification!=='undefined'&&window.isSecureContext;
function alertCue(strong){if(!alerts.sound||quietNow())return;
 chessBeep();try{navigator.vibrate?.(strong?[150,80,150,80,150]:[120])}catch{}}
function systemAlert(title,body,to,tag){if(!sysAlertsUsable||!alerts.system||!document.hidden||Notification.permission!=='granted')return;try{const n=new Notification(title,{body,tag,silent:!alerts.sound||quietNow()});n.onclick=()=>{window.focus();go(to);n.close()}}catch{}}
function logAlert(kind,title,text,to,icon){alertLog.push({kind,title,text,go:to,...icon?{ic:icon}:{},t:Math.floor(deviceNow())||Math.floor(Date.now()/1000)});alertLog=alertLog.slice(-40);store('alert-log',alertLog)}
// After each refresh: new incoming messages (at most 5 at once) and, when enabled, nodes heard for the first time.
function alertScan(){const inc=history.filter(m=>!m.outgoing),keys=inc.map(m=>msgKey(m)+'.'+m.text.length);
 if(alertSeen)for(const m of inc.filter((m,i)=>!alertSeen.has(keys[i])).slice(-5)){const id=other(m),how=alertFor(m);if(!how||route==='chat'&&recipient===id&&!document.hidden)continue;
  const title=(how==='mention'?'@ ':'')+(isChan(id)?nodeName(id)+' · '+m.name:m.name||nodeName(id));notify(title+': '+cutBytes(m.text,90),how==='mention'?'warn':'accent','incoming');alertCue(how==='mention');systemAlert(title,m.text,'chat/'+id,'mm-'+id)}
 alertSeen=new Set(keys);
 const ids=peers.map(p=>p.id);if(peersSeen&&alerts.nodes)for(const p of peers.filter(p=>!peersSeen.has(p.id))){const t=L`New node: ${p.name}`;notify(t,'info');logAlert('node',t,typeText(p.type),'node/'+p.id);systemAlert(L('New node'),p.name,'node/'+p.id,'mm-node')}
 peersSeen=new Set(ids);const n=unreadTotal()+gamesWaiting();document.title=(n?`(${n}) `:'')+'Murmur'} // unread messages and games waiting for a move
function alertSelect(attr,value,modes,extra=''){return `<select ${attr}>${extra}${modes.map(k=>`<option value="${k}"${k===value?' selected':''}>${ALERT_MODES[k]}</option>`).join('')}</select>`}
const alertModesFor=id=>alertKind(id)==='dm'?['all','off']:['all','mention','off'];
// One row for a conversation's own mode (channel card, node card, the settings list).
function alertRow(id,name){return `<div class="set"><span class="name">${name||L('Notifications')}<small>${alerts.per[id]?L('Custom'):L`Default: ${ALERT_MODES[alerts[alertKind(id)]].toLowerCase()}`}</small></span>${alertSelect(`data-alper="${esc(id)}"`,alerts.per[id]||'',alertModesFor(id),`<option value=""${alerts.per[id]?'':' selected'}>${L`Default`}</option>`)}</div>`}
function feedItems(){const f=alertFilter,items=[];
 for(const m of history){if(m.outgoing)continue;const id=other(m),how=alertFor(m);if(!how)continue;const k=alertKind(id);
  if(f==='mention'&&how!=='mention'||f==='dm'&&k!=='dm'||f==='chan'&&k==='dm'||f==='chess'||f==='node')continue;
  items.push({id,t:m.time||0,title:isChan(id)?nodeName(id)+' · '+m.name:m.name||nodeName(id),text:m.text,go:'chat/'+id,at:how==='mention',fresh:m.time>(readMarks[id]||0)})}
 for(const e of alertLog)if(f==='all'||f===e.kind)items.push({id:e.kind,t:e.t,title:e.title,text:e.text,go:e.go,log:e.kind,ic:e.ic});
 return items}
function feedRow(x){return `<button class="row" data-go="${esc(x.go)}">${x.log?`<span class="av" style="--s:36px;background:var(--card)">${ic(x.ic||(x.log==='chess'?'chess':'mesh'),'acc')}</span>`:avatar(x.id,nodeName(x.id),peer(x.id)?.type??-1)}<span class="main"><b>${esc(x.title)}</b><small class="${x.fresh?'new':''}">${esc(String(x.text).replace(/\n/g,' '))}</small></span><span class="side"><span>${timeText(x.t)}</span>${x.at?'<span class="pill at">@</span>':''}</span></button>`}
function renderAlerts(){for(const b of document.querySelectorAll('[data-altab]'))b.classList.toggle('on',b.dataset.altab===alertTab);const v=$('alertsView');
 if(alertTab==='feed'){let items=feedItems(),h=`<div class="chips">${[['all',L('All')],['mention',L('Mentions')],['dm',L('Direct')],['chan',L('Channels')],['chess',L('Games')],['node',L('Nodes')]].map(([k,t])=>`<button data-alf="${k}" class="${alertFilter===k?'on':''}">${t}</button>`).join('')}</div>
  <div class="set" style="padding:0 4px;min-height:40px"><span class="name small muted">${L`Order`}</span><select id="alertSort">${[['new',L('Newest first')],['old',L('Oldest first')],['chat',L('By chat')]].map(([k,t])=>`<option value="${k}"${alertSort===k?' selected':''}>${t}</option>`).join('')}</select></div>`;
  items.sort((a,b)=>alertSort==='old'?a.t-b.t:b.t-a.t);
  if(alertSort==='chat'){const g=new Map();for(const x of items){if(!g.has(x.id))g.set(x.id,[]);g.get(x.id).push(x)}
   h+=[...g].map(([id,l])=>`<div class="feedhead"><span>${esc(l[0].log?{chess:L('Games'),node:L('Nodes')}[l[0].log]:nodeName(id))}</span><span>${l.length}</span></div><div class="list">${l.slice(0,20).map(feedRow).join('')}</div>`).join('')}
  else h+=`<div class="list">${items.slice(0,100).map(feedRow).join('')}</div>`;
  if(!items.length)h+=`<div class="empty">${L`${ic('bell')}No notifications`}<small>${alertFilter==='mention'?L('A mention is “@[name]” in a channel or one of your keywords'):L('Messages you are notified about will appear here')}</small></div>`;
  setHtml(v,h);return}
 if(['alertWords','alertFrom','alertTo'].includes(document.activeElement?.id)&&v._h)return; // a refresh does not disturb typing
 const sw=(k,name,hint)=>`<div class="set"><span class="name">${name}${hint?`<small>${hint}</small>`:''}</span><button type="button" class="sw${alerts[k]?' on':''}" data-alsw="${k}" role="switch" aria-checked="${!!alerts[k]}" aria-label="${name}"></button></div>`;
 const kind=(k,name,hint)=>`<div class="set"><span class="name">${name}<small>${hint}</small></span>${alertSelect(`data-al="${k}"`,alerts[k],k==='dm'?['all','off']:['all','mention','off'])}</div>`;
 const own=Object.keys(alerts.per).filter(id=>alerts.per[id]),me=config.name||status.name||'';
 let h=`<h3>${L`Messages`}</h3><div class="card" style="padding:4px 0">${kind('dm',L('Direct'),L('Messages to you'))}${kind('chan',L('Channels'),L('Hashtags and private channels'))}${kind('pub','Public',L('Public MeshCore channel'))}</div>
  <h3>${L`Mentions`}</h3><div class="card pad"><p class="small muted" style="margin:0 0 8px">${me?L`A mention is “@[${esc(me)}]” (this is how MeshCore apps reply) or one of the words below, case-insensitive. It notifies in “Mentions” mode too.`:L('Keywords count as mentions.')}</p><input id="alertWords" placeholder="${L('Comma-separated words')}" value="${esc(alerts.words.join(', '))}" autocomplete="off" autocapitalize="none"></div>
  <h3>${L`Pop-up messages`}</h3><div class="card" style="padding:4px 0"><div class="set"><span class="name">${L`Incoming messages`}<small>${L`Sound and system notifications are set separately`}</small></span>${alertSelect('data-al="banners"',alerts.banners,['all','mention','off'])}</div><div class="set"><span class="name">${L`Action results`}<small>${L`With banners off, errors stay on the page`}</small></span><select data-al="actions">${[['all',L('All')],['errors',L('Errors only')],['off',L('Off')]].map(([k,v])=>`<option value="${k}"${alerts.actions===k?' selected':''}>${v}</option>`).join('')}</select></div></div>
  <h3>${L`Other`}</h3><div class="card style="padding:4px 0">${sw('chess',L('Games'),L('Chess, checkers, sea battle: challenges, opponent\'s moves, results'))}${sw('nodes',L('New nodes'),L('A node heard for the first time'))}${sw('sound',L('Sound and vibration'),L('Sound on this page'))}${sysAlertsUsable?sw('system',L('Browser notifications'),Notification.permission==='denied'?L('Blocked in browser settings'):L('When the tab is in the background')):''}</div>
  <h3>${L`Quiet hours`}</h3><div class="card" style="padding:4px 0">${sw('quiet',L('No sound or vibration'),L('By phone or computer time'))}<div class="set"><span class="name">${L`Start`}</span><input type="time" id="alertFrom" value="${esc(alerts.from)}"></div><div class="set"><span class="name">${L`End`}</span><input type="time" id="alertTo" value="${esc(alerts.to)}"></div></div>
  <h3>${L`Individual chats`}</h3><div class="card" style="padding:4px 0">${conversationIds().map(id=>alertRow(id,esc(nodeName(id)))).join('')}</div>
  ${own.length?`<button class="btn" id="alertReset" style="width:100%;margin-top:10px">${L`Reset chat settings (${own.length})`}</button>`:''}
  <p class="small faint" style="margin:10px 4px">${L('Settings are stored in this browser. The page reports events while open; in the background only via browser notifications, if available.')}</p>`;
 const keep=document.activeElement?.id;setHtml(v,h);if(keep&&$(keep))$(keep).focus()}
async function alertSet(k,v){if(k==='system'&&v){if(Notification.permission!=='granted'&&await Notification.requestPermission()!=='granted'){notify(L('The browser did not allow notifications'),'warn');v=false}}
 alerts[k]=v;saveAlerts();if(k==='sound'&&v)alertCue(false);render()}
function alertPer(id,v){if(v)alerts.per[id]=v;else delete alerts.per[id];saveAlerts();notify(L`Notifications “${nodeName(id)}”: ${(v?ALERT_MODES[v]:L('default')).toLowerCase()}`,'muted');render()}
document.addEventListener('click',e=>{const t=e.target.closest('[data-altab],[data-alf],[data-alsw],#alertReset');if(!t)return;const d=t.dataset;
 if(d.altab){alertTab=d.altab;renderAlerts()}else if(d.alf){alertFilter=d.alf;renderAlerts()}else if(d.alsw)alertSet(d.alsw,!alerts[d.alsw]);
 else{alerts.per={};saveAlerts();notify(L('All chats use the general settings'),'muted');render()}});
document.addEventListener('change',e=>{const t=e.target,d=t.dataset;
 if(d.al){alerts[d.al]=t.value;saveAlerts();render()}else if(d.alper!==undefined)alertPer(d.alper,t.value);else if(t.id==='alertSort'){alertSort=t.value;renderAlerts()}
 else if(t.id==='alertWords'){alerts.words=[...new Set(t.value.split(/[,;\n]+/).map(w=>w.trim()).filter(Boolean))].slice(0,20);saveAlerts();t.blur();render()}
 else if(t.id==='alertFrom'||t.id==='alertTo'){if(/^\d\d:\d\d$/.test(t.value)){alerts[t.id==='alertFrom'?'from':'to']=t.value;saveAlerts()}}});

// Avatars, signal and node labels.
function hue(id){try{const v=BigInt('0x'+id);return HUES[Number((v^(v>>17n)^(v>>41n))%8n)]}catch{return HUES[0]}}
function lighten(hex){return '#'+[1,3,5].map(i=>(parseInt(hex.slice(i,i+2),16)|64).toString(16).padStart(2,'0')).join('')}
function initial(name){const c=[...String(name||'')][0];return !c||c.codePointAt(0)>=0x800?'?':c.toUpperCase()}
function avatar(id,name,type,size=36){
 if(isChan(id))return `<span class="av" style="--s:${size}px;background:${id==='ALL'?'var(--deep);color:var(--accent)':hue(id)}">${ic(chan(id)?.policy?.paused?'pause':chan(id)?.kind==='private'?'lock':'hash')}</span>`;
 if(type>1){const c=type===2?'violet':type===3?'warn':'info';return `<span class="av ring ${c}" style="--s:${size}px">${ic(type===2?'tower':type===3?'room':'sensor')}</span>`}
 return `<span class="av" style="--s:${size}px;background:${hue(id)}">${esc(initial(name))}</span>`}
const snrLevel=s=>s>=5?4:s>=0?3:s>=-5?2:s>=-10?1:0;
function bars(level,color='var(--ok)'){return `<span class="bars">${[5,7,9,11].map((h,k)=>`<span style="height:${h}px;${k<level?'background:'+color:''}"></span>`).join('')}</span>`}
const typeText=t=>({1:L('Chat node'),2:L('Repeater'),3:L('Room server'),4:L('Sensor')}[t]||L('Node'));
const typeClass=t=>t===2?'violet':t===3?'warn':t===4?'info':'acc';
function pathText(p){if(p.path_length===255)return L('path unknown');const n=p.path_length&63;return n?plural(n,'{n} hop','{n} hops'):L('direct')}
// A distance in the board's units (config.units, ui/Units.h): "120 m", "2.4 km" or "390 ft", "1.5 mi".
function lengthText(m){if(config.units==='imperial'){const ft=m*3.28084;if(ft<1000)return L`${Math.floor(ft/10)*10} ft`;const mi=m/1609.344;return L`${mi.toFixed(mi<10?1:0)} mi`}
 return m<1000?L`${Math.floor(m/10)*10} m`:L`${(m/1000).toFixed(m<10000?1:0)} km`}
function distance(p){if(!p.position||!status.gps_fix)return null;const r=Math.PI/180,la1=status.latitude*r,la2=p.latitude*r,dl=(p.longitude-status.longitude)*r,a=Math.sin((la2-la1)/2)**2+Math.cos(la1)*Math.cos(la2)*Math.sin(dl/2)**2,m=12742000*Math.atan2(Math.sqrt(a),Math.sqrt(1-a)),b=(Math.atan2(Math.sin(dl)*Math.cos(la2),Math.cos(la1)*Math.sin(la2)-Math.sin(la1)*Math.cos(la2)*Math.cos(dl))/r+360)%360;return lengthText(m)+' '+[L('N'),L('NE'),L('E'),L('SE'),L('S'),L('SW'),L('W'),L('NW')][Math.floor((b+22.5)/45)%8]}
function batteryPercent(v){const mv=[3500,3650,3700,3750,3800,3850,3900,4000,4100,4200,4300],pc=[0,3,7,15,33,46,55,67,78,88,100];if(v<=mv[0])return 0;for(let i=1;i<mv.length;i++)if(v<=mv[i])return Math.round(pc[i-1]+(pc[i]-pc[i-1])*(v-mv[i-1])/(mv[i]-mv[i-1]));return 100}
function moduleStates(){return [status.radio,status.keyboard,status.sd,status.storage,status.rtc_valid,status.gps_sentences>0,status.compass_sample,status.imu_sample]}
const absent=i=>(status.absent||(heltec()?[1,2,4,6,7]:[])).includes(i);
const gpsOff=i=>i===5&&status.gps_on===false; // switched off in the settings: not a fault (older firmware does not say)
function faults(){return moduleStates().filter((s,i)=>!s&&!absent(i)&&!gpsOff(i)&&!(extGps()&&i===5)).length}
function eventLabel(v){if(v.startsWith('New message from '))return L`Message from ${v.slice(17)}`;if(v.startsWith('Delivered to '))return L`Delivered: ${v.slice(13)}`;return {'Queued: waiting for delivery':L('Waiting for confirmation'),'Queued: broadcast':L('Message to the public chat is being sent'),'No delivery ACK':L('The recipient did not confirm delivery'),'Settings saved':L('Settings saved')}[v]||(/^Radio TX error|^TX failed/.test(v)?L('Radio transmission error'):v)}

