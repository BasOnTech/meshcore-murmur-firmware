// Pages: a hash per screen; BACK goes where the device's BACK key would.
const PAGES={home:['Murmur'],chats:[L('Chats'),'home'],chat:[null,'chats'],addch:[L('New channel'),'chats'],chinfo:[L('Channel'),'chats'],alerts:[L('Notifications'),'chats'],msg:[L('Packet path'),'chats'],map:[L('Map'),'home'],library:[L('Saved maps'),'map'],nodes:[L('Nodes'),'home'],node:[null,'nodes'],nav:[L('Navigation'),'home'],connect:[L('Connections'),'home'],radar:[L('Radar'),'home'],homing:[L('Bearing'),'radar'],motion:[L('Motion (CSI)'),'home'],modules:[L('Modules'),'home'],settings:[L('Settings'),'home'],radio:[L('Radio'),'settings'],device:[L('Screen'),'settings'],apps:[L('Apps'),'settings'],help:[L('Keys'),'settings'],role:[L('Operating mode'),'settings'],backup:[L('Backup'),'settings'],server:[L('Repeater'),'home'],games:[L('Games'),'home'],game:[L('Solitaire'),'games'],chess:[L('Chess'),'games'],board:[null,'chess'],checkers:[L('Checkers'),'games'],sea:[L('Sea battle'),'games'],duel:[null,'games'],pet:[L('Pet'),'games'],dice:[L('Dice'),'games'],quick:[L('Quick Send'),'home'],people:[L('Quick counter'),'games'],wardrive:[L('Wardrive'),'home']};
const RADAR_PAGES=['radar','homing','motion'];
function go(target){if(location.hash==='#'+target)show();else location.hash='#'+target}
function show(){
 if(!auth&&!standaloneMode)return;
 let [name,...rest]=(location.hash.slice(1)||'home').split('/');if(!PAGES[name]||standaloneMode&&!['map','library'].includes(name))name=standaloneMode?'map':'home';if(companion&&name!=='board')name='chess';
 const prev=route,next=name,arg=decodeURIComponent(rest.join('/'));
 if(prev==='settings'&&['nav','connect','modules','library','alerts'].includes(next))cameFrom[next]='settings';else if(prev==='home')delete cameFrom[next];
 if(next==='msg'&&prev==='chat')cameFrom.msg='chat/'+param;
 if(next==='map'&&arg==='path'&&prev==='msg')cameFrom.map='msg/'+param;else if(next==='map'&&arg!=='path'&&prev!=='library')delete cameFrom.map;
 if(next==='chat'&&prev==='node')cameFrom.chat='node/'+param;else if(next==='chat'&&prev!=='chat')delete cameFrom.chat;
 leave(prev,next);route=next;param=arg;
 for(const s of document.querySelectorAll('.page'))s.hidden=s.id!=='p-'+route;document.body.dataset.route=route;
 enter(route,prev);render();if(route==='node')loadRemote();if(prev!==next&&route!=='chat')window.scrollTo(0,0)} // a chat places itself (placeChat)
function parent(){const up=cameFrom[route]||(route==='chinfo'?'chat/'+param:route==='duel'?duelGame(param)?.kind||'games':PAGES[route][1])||'home';return up==='games'&&serverRole()?'home':up} // a repeater or room shows its pet on the home page
function leave(prev,next){
 if(prev==='chat'){drafts.set(recipient,$('text').value);setReply(null);saveChatPos();chatNewKey='';$('toBottom').hidden=true}
 if(prev==='people'&&next!=='people'){clearTimeout(peopleTimer);peopleTimer=null;}
 if(prev==='wardrive'&&next!=='wardrive'){clearTimeout(wdTimer);wdTimer=null;}
 if(RADAR_PAGES.includes(prev)&&!RADAR_PAGES.includes(next))stopRadar();
 else if(prev==='motion'&&next!=='motion'&&radarData?.csi?.role!=='off')radarAction({action:'csi',role:'off'});
 else if(prev==='homing'&&next==='radar')radarAction({action:'untrack'});
 if(prev==='game')saveGame()}
function enter(page,prev){
 deleteArmed='';
 if(page==='chat'){recipient=param||'ALL';$('text').value=drafts.get(recipient)||'';$('messages').dataset.fingerprint='';autosize();
  const at=readMarks[recipient]||0,n=history.find(m=>matches(m,recipient)&&!m.outgoing&&m.time>at);chatNewKey=n?msgKey(n):'';chatSeenAt=at;chatOpen={pos:chatPos[recipient]};markRead();refreshSoon()} // the board sends all of an open chat's messages, the poll only the newest
 if(RADAR_PAGES.includes(page))startRadar();
 if(page==='addch'){if(['tag','link','key','new','air'].includes(param))chTab=param}
 if(page==='addch'||page==='chinfo')loadChans().then(()=>route===page&&render());
 if(page==='connect')loadConnections();
 if(page==='library'||page==='map')loadAreas();
 if(page==='radio'||page==='device')buildEditor(page);
 if(page==='radio'){loadChans().then(()=>route==='radio'&&renderRegions());renderNet();renderAir()}
 if(page==='apps'){appsDraft=appsParse(config.apps);appsEdit=appsArmed=-1;renderApps()}
 if(page==='help')renderHelp();
 if(page==='role'){roleChoice=null;renderRole()}
 if(page==='backup'){backupFile=null;renderBackup()}
 if(page==='server'){rptFormBuilt=false;loadServer(true)}
 if(page==='game')enterGame();
 if(page==='board')enterBoard();
 if(page==='duel')enterDuel();else if(DUEL_PAGES.includes(page))refreshDuel(true);
 if(page==='pet')enterPet();
 if(page==='dice')enterDice();
 if(page==='quick')loadQuick();
 if(page==='people')loadPeople();
 if(page==='wardrive'){if(!chans)loadChans();loadWardrive()}
 if(page==='map'&&status.wardrive)loadWardriveLog();
 if(page==='map')setTimeout(drawMap,0)}
function render(){hud();const f={home:renderHome,wardrive:renderWardrive,chats:renderThreads,chat:renderChat,nodes:renderNodes,node:renderNode,map:drawMap,library:renderLibrary,nav:renderNav,connect:renderConnect,radar:renderScope,homing:renderHoming,motion:renderMotion,modules:renderModules,settings:()=>{renderSettings();renderBlocked()},radio:renderAir,role:renderRole,server:renderServer,game:renderGame,games:renderGames,checkers:()=>renderDuelList('checkers'),sea:()=>renderDuelList('sea'),duel:renderDuel,chess:renderChessList,board:renderBoard,pet:renderPet,dice:renderDice,quick:renderQuick,people:renderPeople,addch:renderAddCh,chinfo:renderChanInfo,msg:renderMsg,alerts:renderAlerts}[route];if(f&&(auth||standaloneMode))f()}

// Status bar: title on the left; unread, links, GPS, radio, clock and battery on the right.
function hud(){
 const t=standaloneMode&&route==='map'?L('Maps'):PAGES[route][0]??(route==='chat'?nodeName(recipient):route==='board'?L`Chess · ${chessGame(param)?.name||''}`:route==='duel'?(duelGame(param)?.kind==='sea'?L`Sea battle · ${duelGame(param).name}`:L`Checkers · ${duelGame(param)?.name||''}`):peer(param)?.name||L('Node'));
 $('title').textContent=t;$('title').className=route==='home'&&!standaloneMode?'home':'';$('back').hidden=route==='home'||standaloneMode&&route!=='library'||!!companion&&route==='chess';$('chanInfo').hidden=!(route==='chat'&&chan(recipient));$('quickReply').hidden=!(route==='chat'&&status.quick_send);
 if(!auth){$('icons').innerHTML='';return}
 if(companion){$('icons').innerHTML=companion.icons();return}
 let h='';const n=route==='chats'||route==='chat'?0:unreadTotal();
 if(n)h+=`<span class="warn" style="display:inline-flex;align-items:center;gap:3px">${ic('mail')}${n}</span>`;
 if(status.ble)h+=`<span class="info" title="${L('Bluetooth on')}">${ic('ble')}</span>`;
 if(status.wifi)h+=`<span class="acc" title="${L('Wi-Fi access point')}">${ic('wifi')}</span>`;
 if(config.gps)h+=`<span class="${status.gps_fix?'ok':status.clock_conflict?'bad':'warn'}" title="GPS">${ic('pin')}</span>`;
 if(status.busy)h+=`<span class="acc" title="${L('Transmitting')}">${ic('up')}</span>`;
 h+=status.radio?bars(status.rx_age!=null&&status.rx_age<600?Math.max(1,snrLevel(status.snr)):0):`<b class="bad" title="${L('Radio error')}">✕</b>`;
 const mv=status.battery_mv||0,ext=status.usb_power??mv>4250,p=batteryPercent(mv),c=!mv?'var(--faint)':ext?'var(--accent)':p<=15?'var(--bad)':p<=30?'var(--warn)':'var(--ok)';
 h+=`<span class="clock" id="clock">${clockText()}</span><span class="batt">${mv&&(config.battery_volts||!ext||!heltec())?`<span class="pct">${config.battery_volts?(mv/1000).toFixed(2)+'V':p+'%'}</span>`:''}<i>${ext?`<svg class="ic" style="position:absolute;left:4px;top:-1px;font-size:10px;color:var(--accent)"><use href="#i-bolt"/></svg>`:mv?`<b style="width:${Math.max(1,15*p/100)}px;background:${c}"></b>`:''}</i></span>`;
 $('icons').innerHTML=h}

// No storage (a foreign or broken partition): nothing is saved and sending is off, so the home and settings pages say so and offer "fsformat".
function storageCard(){return status.storage!==false?'':`<div class="card" style="border:1px solid var(--bad);margin-bottom:12px"><b class="bad">${L('Storage not created')}</b><p class="small" style="margin:6px 0 10px">${L('The board\'s memory still holds data of the previous firmware (Meshtastic, MeshCore or another). Until storage is created, settings, the node key, contacts and messages are not saved, and sending is off. Creating storage erases that data, then the board restarts.')}</p><button class="btn danger" data-fsformat style="width:100%">${L('Create storage')}</button></div>`}
// Radio area (src/mesh/RadioArea.h): the country where the board is used. Until one is chosen the board only
// listens; home and settings offer the choice. The list comes from the board ("area list": code, name, bands,
// preset), in its order. The first area chosen moves the radio to its preset (Other keeps the settings).
let radioAreaList=null,radioAreasAsked=false;
async function loadRadioAreas(){if(radioAreasAsked)return;radioAreasAsked=true;try{const r=await command('area list');radioAreaList=bkJson(r)}catch{radioAreaList=[]}
 if(route==='radio')buildEditor('radio');else render()}
const RADIO_AREAS=()=>(radioAreaList||[]).map(a=>[a.code,a.name,a.bands+(a.preset?' · '+a.preset:'')]);
// The card asks the country, then that country's presets (radio presets CODE; its usual one first chosen), and
// saves both at once, so the board starts on the right network. Other has no preset: the settings stay.
const areaCardPick={code:'',presets:null,preset:''};
const areaCardFocus=()=>['areaPick','areaPreset'].includes(document.activeElement?.id);
function areaCard(){if(status.area!=='')return'';if(!radioAreaList){loadRadioAreas();return''}
 const s=areaCardPick,ps=s.presets||[];
 const presetSel=!s.code||s.code==='other'?'':s.presets===null?`<p class="small">${L('Loading presets…')}</p>`:`<label class="small" style="display:block;margin-top:8px">${L('Preset: the network of your area')}</label><select id="areaPreset" style="width:100%">${ps.map(p=>`<option value="${esc(p.name)}"${p.name===s.preset?' selected':''}>${esc(p.name)} — ${p.frequency.toFixed(3)} MHz · SF${p.sf} · BW${p.bandwidth}</option>`).join('')}</select>`;
 return `<div class="card" style="border:1px solid var(--warn);margin-bottom:12px"><b class="warn">${L('Choose the radio area')}</b><p class="small" style="margin:6px 0 10px">${L('Until you choose the country where this device is used, it only listens: no messages, adverts or relaying. The area limits the frequencies it may send on.')}</p><select id="areaPick" style="width:100%"><option value=""${s.code?'':' selected'} disabled>${L('Choose a country…')}</option>${RADIO_AREAS().map(([k,n,d])=>`<option value="${esc(k)}"${k===s.code?' selected':''}>${esc(n)} — ${esc(d)}</option>`).join('')}</select>${presetSel}<div style="display:flex;justify-content:flex-end;margin-top:10px"><button class="btn primary" data-area-save>${L('Save')}</button></div></div>`}
function areaCardRedraw(){for(const id of['storeWarn','settingsList'])if($(id)&&$(id).querySelector('#areaPick')){if(id==='storeWarn')$(id).innerHTML=storageCard()+areaCard();else renderSettings?.()}}
async function areaCardCountry(code){const s=areaCardPick;s.code=code;s.presets=null;s.preset='';areaCardRedraw();if(code==='other')return
 try{const r=bkJson(await command('radio presets '+code));if(s.code!==code)return;s.presets=r.presets||[];const a=(radioAreaList||[]).find(x=>x.code===code);s.preset=(s.presets.find(p=>p.name===a?.preset)||s.presets[0])?.name||''}catch{s.presets=[]}
 areaCardRedraw()}
async function areaChoose(code,preset){try{const body={area:code};if(preset)Object.assign(body,{frequency:preset.frequency,bandwidth:preset.bandwidth,sf:preset.sf,cr:preset.cr,path_hash:preset.path_hash||2,preset:preset.name,region:preset.region||''});
 await request('/api/config',body);config=await request('/api/config');radioPresets=null;radioPresetsAsked=false;areaCardPick.code='';areaCardPick.presets=null;notify(L('Radio area saved'),'ok');await refresh()}catch(e){notify(e.message.replace(/^ERR /,''),'bad')}}
document.addEventListener('change',e=>{if(e.target.id==='areaPick')areaCardCountry(e.target.value);if(e.target.id==='areaPreset')areaCardPick.preset=e.target.value});
document.addEventListener('click',e=>{const b=e.target.closest('[data-area-save]');if(!b||b.disabled||!$('areaPick'))return;const s=areaCardPick;if(!s.code){notify(L('Choose a country first'),'warn');return}
 if(s.code!=='other'&&s.presets===null){notify(L('Loading presets…'),'warn');return}b.disabled=true;areaChoose(s.code,(s.presets||[]).find(p=>p.name===s.preset))});
async function storageCreate(b){ // the second press within 5 s on the same button
 if(!b.dataset.at||Date.now()-b.dataset.at>5000){const at=b.dataset.at=Date.now();b.classList.add('armed');b.textContent=L('Press again: the previous firmware\'s data will be erased');setTimeout(()=>{if(b.dataset.at==at){delete b.dataset.at;b.classList.remove('armed');b.textContent=L('Create storage')}},5000);return}
 delete b.dataset.at;b.disabled=true;b.textContent=L('Creating storage…');
 try{await command('fsformat');await command('restart').catch(()=>{});notify(L('Storage created, the board is restarting'),'ok')}catch(e){notify(e.message,'bad');b.disabled=false;b.classList.remove('armed');b.textContent=L('Create storage')}}
document.addEventListener('click',e=>{const b=e.target.closest('[data-fsformat]');if(b&&!b.disabled)storageCreate(b)});

// Home: identity strip and the nine destinations of the M9 menu.
function renderHome(){
 if(status.storage!==false||!$('storeWarn').querySelector('.armed,[disabled]'))if(!areaCardFocus())$('storeWarn').innerHTML=storageCard()+areaCard(); // a pressed button and an open area list are kept
 const r=config,ready=status.radio;
 $('ident').innerHTML=`${ic('radio',ready?'acc':'bad')}<div class="who"><b>${esc(config.name)}</b><small class="${ready?'muted':'bad'}">${ready?L`${Number(r.frequency).toFixed(3)} MHz · SF${r.sf} · BW ${r.bandwidth} · CR 4/${r.cr}`:status.storage===false?L('No storage'):L`Radio error ${status.radio_error}`}</small></div><div class="txrx"><div><i class="acc">▲</i>${status.tx??'—'}</div><div><i class="ok">▼</i>${status.rx??'—'}</div></div>`;
 const u=unreadTotal(),near=peers.filter(p=>p.heard&&age(p)<1800).length,f=faults(),links=status.wifi&&status.ble?'Wi-Fi + BLE':status.wifi?'Wi-Fi':status.ble?'Bluetooth':L('All off');
 const tiles=serverRole()?[['server',status.role==='room'?'room':'tower',status.role==='room'?'warn':'violet',status.role==='room'?L('Room'):L('Repeater'),status.role==='room'?L('Posts and members'):plural(status.relayed||0,'{n} packet relayed','{n} packets relayed')],['connect','wifi','info',L('Connectivity'),links],['nav','compass','warn',L('Navigation'),status.gps_fix?'GPS: '+plural(status.satellites,'{n} satellite','{n} satellites'):config.gps?L('GPS: searching'):L('GPS off')],['modules','pulse',f?'bad':'ok',L('Modules'),f?plural(f,'{n} error','{n} errors'):L('All good')],['settings','gear','muted',L('Settings'),L('Radio, screen, mode')],...petTile()]:[['chats','chat','acc',L('Chats'),u?plural(u,'{n} new','{n} new'):plural(history.length,'{n} message','{n} messages'),u],
  ...(status.quick_send?[['quick','send','info',L('Quick Send'),L('Templates and recipient')]]:[]),
  ['nodes','mesh','violet',L('Nodes'),L`${near} of ${peers.length} nearby`],
  ['nav','compass','warn',L('Navigation'),status.gps_fix?'GPS: '+plural(status.satellites,'{n} satellite','{n} satellites'):config.gps?L('GPS: searching'):L('GPS off')],
  ['map','pin','ok',L('Map'),!mapInfo.available?L('No SD card'):mapInfo.name||L('No maps yet')],
  ['radar','radar','acc',L('Radar'),noWifi()?'BLE, LoRa':'Wi-Fi, BLE, LoRa'],
  ...(status.wardrive?[['wardrive','tower',wdData&&(wdData.passive||wdData.ping||wdData.nets)?'ok':'muted',L('Wardrive'),wdData&&(wdData.passive||wdData.ping||wdData.nets)?plural(wdData.points,'{n} point','{n} points'):L('Network coverage map')]]:[]),
  ['connect','wifi','info',L('Connectivity'),links],
  ['modules','pulse',f?'bad':'ok',L('Modules'),f?plural(f,'{n} error','{n} errors'):L('All good')],
  gamesTile(),
  ['settings','gear','muted',L('Settings'),L('Radio, screen')]];
 $('tiles').innerHTML=tilesHtml(tiles)}
// Tiles of the home and games pages: [page, icon, colour, name, detail, badge].
function tilesHtml(tiles){return tiles.map(([go,i,c,name,detail,badge])=>`<button class="tile" data-go="${go}"><span class="box">${ic(i,c)}</span>${badge?`<span class="badge">${badge>99?'99+':badge}</span>`:''}<b>${name}</b><small>${esc(detail)}</small></button>`).join('')}

// The quick counter: cards turned by a swipe, each counted by a tap on its number; the BLE/Wi-Fi estimate below.
// The carousel is rebuilt only when its cards change, so a swipe or a tap in progress is not reset by the refresh.
let peopleData=null,peopleTimer=null,peopleBusy=false,peopleQueue=Promise.resolve(),peoplePending=0,peopleShape='',peopleArmed='',peopleEdit=-1,peopleColorFor=-1,peopleScroll=null;
async function loadPeople(){if(peopleBusy)return;peopleBusy=true;try{const d=await request('/api/people');if(!peoplePending)peopleData=d;if(route==='people')renderPeople()}catch(e){notify(e.message,'bad')}finally{peopleBusy=false;if(route==='people'){clearTimeout(peopleTimer);peopleTimer=setTimeout(loadPeople,2000)}}}
const tallyCards=d=>d.counters||[{name:'',value:d.manual,color:0}]; // firmware before 0.24.0: one manual count
const tallyName=(c,i)=>c.name||L`Counter ${i+1}`;
function renderPeople(){if($('peopleView').contains(document.activeElement)&&['INPUT','SELECT','TEXTAREA'].includes(document.activeElement.tagName))return;const d=peopleData;if(!d){$('peopleView').textContent=L('Loading…');return}const state={off:L('off'),listening:L('listening'),paused:L('paused: radio busy'),failed:L('start error'),unsupported:L('no Wi-Fi')};
 const cards=tallyCards(d),multi=!!d.counters,cur=Math.min(d.current||0,cards.length-1),room=multi&&cards.length<(d.counters_max||8),hue=c=>DICE_COLORS[c.color]||DICE_COLORS[0];
 const shape=JSON.stringify([cards.map(c=>[c.name,c.color]),multi,peopleArmed,peopleEdit,peopleColorFor]);
 if(shape===peopleShape&&$('tally')){cards.forEach((c,i)=>{const v=document.querySelector(`[data-tval="${i}"]`);if(v)v.textContent=c.value;const m=document.querySelector(`[data-tally="minus ${i}"]`);if(m)m.disabled=!c.value});tallyDots(cur);tallyNear(d,state);return}
 const old=$('tally'),seen=old&&old.clientWidth&&old.children.length===cards.length+(room?1:0)?Math.round(old.scrollLeft/old.clientWidth):-1; // the card in view stays in view
 const card=(c,i)=>{const armed=peopleArmed,editing=peopleEdit===i;return `<div class="card tcard" style="--c:${hue(c)}"><div class="top">${editing?`<input id="tName" maxlength="40" value="${esc(c.name)}" placeholder="${esc(L`Counter ${i+1}`)}" aria-label="${L('Name')}">`:`<b>${esc(tallyName(c,i))}</b><span class="faint small">${i+1} / ${cards.length}</span>`}</div>
  ${editing?`<input id="tValue" type="number" min="0" max="999999" value="${c.value}" class="val" aria-label="${L('Value')}"><div class="steps two"><button class="btn" data-tally="cancel">${L`Cancel`}</button><button class="btn primary" data-tally="save ${i}">${L`Save`}</button></div>`:
  `<button class="val" data-tally="plus ${i}" aria-label="+1"><span data-tval="${i}">${c.value}</span></button><div class="steps"><button class="btn" data-tally="minus ${i}" ${c.value?'':'disabled'}>−1</button><button class="btn primary" data-tally="plus ${i}">+1</button></div>`}
  ${editing?'':`<div class="tools">${multi?`<button class="btn" data-tally="edit ${i}">${L`Edit`}</button><button class="btn" data-tally="pal ${i}"><i style="background:var(--c)"></i>${L`Color`}</button>`:''}<button class="btn ${armed==='reset'+i?'danger armed':''}" data-tally="reset ${i}">${armed==='reset'+i?L('Really reset to 0?'):L('Reset')}</button>${multi&&cards.length>1?`<button class="btn danger${armed==='del'+i?' armed':''}" data-tally="del ${i}">${armed==='del'+i?L('Really delete?'):L('Delete')}</button>`:''}</div>`}
  ${peopleColorFor===i?`<div class="dcolors" style="margin-top:10px">${DICE_COLORS.map((k,j)=>`<button style="--c:${k}" class="${j===c.color?'on':''}" data-tally="color ${i} ${j}" aria-label="${L('Color')} ${j+1}"></button>`).join('')}</div>`:''}</div>`};
 $('peopleView').innerHTML=`<div class="tally" id="tally">${cards.map(card).join('')}${room?`<button class="card tcard add" data-tally="add">${ic('tally')}<b>${L`New counter`}</b><small>${L`Up to 8 cards: people, laps, sets, anything`}</small></button>`:''}</div>
  <div class="tdots" id="tDots">${cards.map((c,i)=>`<button style="--c:${hue(c)}" data-tally="go ${i}" aria-label="${esc(tallyName(c,i))}"></button>`).join('')}${room?`<button class="plus" data-tally="go ${cards.length}" aria-label="${L('New counter')}">+</button>`:''}</div>
  ${multi?`<p class="small faint" style="text-align:center;margin:0 0 4px">${L`Swipe the cards left and right; tap the number for +1. The card opened here opens on the device screen too.`}</p>`:''}
  <h3>${L`Devices nearby`}</h3><div class="card pad people-fields" id="tNear"></div>`;
 peopleShape=shape;const strip=$('tally'),at=peopleEdit>=0?peopleEdit:seen>=0?seen:cur;strip.scrollLeft=at*strip.clientWidth;tallyDots(at);tallyNear(d,state);
 strip.addEventListener('scroll',()=>{clearTimeout(peopleScroll);peopleScroll=setTimeout(()=>{const i=Math.round(strip.scrollLeft/Math.max(1,strip.clientWidth)),p=peopleData;tallyDots(i);
  if(p&&p.counters&&i<p.counters.length&&i!==p.current){p.current=i;if(peopleArmed||peopleColorFor>=0){peopleArmed='';peopleColorFor=-1;renderPeople()}peopleSend({action:'select',index:i},false)}},160)},{passive:true});
 if(peopleEdit>=0)$('tName')?.focus()}
function tallyTile(){const d=peopleData;if(!d||!d.counters)return L('Cards for counting');const cards=tallyCards(d),i=Math.min(d.current||0,cards.length-1);return `${tallyName(cards[i],i)}: ${cards[i].value}`}
function tallyDots(i){document.querySelectorAll('#tDots button').forEach((b,k)=>b.classList.toggle('on',k===i))}
function tallyNear(d,state){const n=$('tNear');if(!n||n.contains(document.activeElement))return;
 n.innerHTML=`<div class="detail"><span>BLE</span><b>${d.ble_saturated?'≥':''}${d.ble_devices} · ${state[d.ble_state]||d.ble_state}</b></div>${d.wifi_supported?`<div class="detail"><span>${L`Wi-Fi clients`}</span><b>${d.wifi_saturated?'≥':''}${d.wifi_devices} · ${state[d.wifi_state]||d.wifi_state}</b></div>`:''}<p class="small muted">${L`This is an estimate of the number of devices. One person may carry several devices; random addresses change. BLE, Wi-Fi and manual counts are shown separately.`}</p><label class="two"><span>${L`Scan BLE`}</span><input type="checkbox" data-people-setting="ble" ${d.ble?'checked':''}></label>${d.wifi_supported?`<label class="two"><span>${L`Listen for Wi-Fi clients`}</span><input type="checkbox" data-people-setting="wifi" ${d.wifi?'checked':''}></label>`:''}<label class="two"><span>${L`BLE: only recognized phones and watches`}</span><input type="checkbox" data-people-setting="personal_only" ${d.personal_only?'checked':''}></label><label>${L`Counting window`}<select data-people-setting="window">${[[30,L('30 seconds')],[60,L('1 minute')],[300,L('5 minutes')]].map(([k,v])=>`<option value="${k}" ${d.window===k?'selected':''}>${v}</option>`).join('')}</select></label><label>${L`Minimum RSSI (dBm)`}<input type="number" min="-100" max="-30" value="${d.rssi}" data-people-setting="rssi"></label><p class="small faint">${L`Wi-Fi listens to client frames and yields the radio to the access point, NTP, radar and CSI. MAC addresses are not stored.`}</p><button class="btn" data-people-act="window_reset">${L`Start new window`}</button>${d.ble_dropped||d.wifi_dropped?`<p class="warn small">${L`Some devices may have been missed: buffer full.`}</p>`:''}`}
