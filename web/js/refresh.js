// Data: the screen state, polled; events become toasts as on the M9.
// Device role and the server roles (src/mesh/MeshServer.cpp). Their settings go through the MeshCore CLI, as from the app.
let roleChoice=null,rpt={},rptSecrets={},rptFormBuilt=false;
const ROLES=[['normal','chat','acc',L('Normal mode'),L('Screen, chats, maps, radar and games; MeshCore chat node')],['repeater','tower','violet',L('MeshCore repeater'),L('Relays network packets, no chats; login and setup from the MeshCore app')],['room','room','warn',L('MeshCore room'),L('Stores posts and delivers them to members; room password and setup from the MeshCore app')]];
function serverRole(){return status.role==='repeater'||status.role==='room'}
function renderRole(){const cur=status.role||'normal';if(roleChoice===null)roleChoice=cur;
 $('roleList').innerHTML=ROLES.map(([id,i,c,n,d])=>`<button class="row${roleChoice===id?' pick':''}" data-role="${id}"><span class="icbox" style="width:34px;height:34px;border-radius:8px;background:var(--card);display:grid;place-items:center;font-size:18px;flex:none">${ic(i,c)}</span><span class="main"><b>${n}${cur===id?L(' · current'):''}</b><small>${d}</small></span><span class="go">${roleChoice===id?ic('sent','acc'):''}</span></button>`).join('');
 const b=$('roleApply'),change=roleChoice!==cur;b.disabled=!change;b.className='btn save'+(change?' primary':'');b.textContent=change?L('Restart in the selected mode'):L('Mode not changed')}
async function applyRole(){try{const r=await command('role '+roleChoice);notify(r.includes('restarting')?L('The device is restarting. Turn Wi-Fi on it again: the password will be new'):r,'ok')}catch(e){notify(e.message,'bad')}}
function uptimeText(s){s=s|0;return s<3600?L`${s/60|0} min`:s<86400?L`${s/3600|0} h ${s/60%60|0} min`:L`${s/86400|0} d ${s/3600%24|0} h`}
async function loadServer(secrets){if(!serverRole()){renderServer();return}try{rpt=await command('server');if(secrets)rptSecrets=await command('server secrets')}catch(e){notify(e.message,'bad')}if(route==='server')renderServer()}
const ADVERT_MINUTES=[0,60,90,120,150,180,210,240],FLOOD_HOURS=[0,3,6,12,24,47,72,120,168];
function intervalOptions(list,value,unit){const all=list.includes(value)?list:[...list,value].sort((a,b)=>a-b);return all.map(v=>`<option value="${v}"${v===value?' selected':''}>${v?v+' '+unit:L('off')}</option>`).join('')}
function renderServer(){
 const room=rpt.role==='room';
 if(!serverRole()||!rpt.running){$('rptStats').innerHTML=`<p class="muted" style="grid-column:1/-1;margin:0">${L`The device is in normal mode. Repeater or room is enabled in “Settings → Operating mode”.`}</p>`;$('rptForm').innerHTML='';$('rptNeighbours').innerHTML='';$('roomBox').hidden=true;$('nbBox').hidden=true;return}
 $('roomBox').hidden=!room;$('nbBox').hidden=room;
 const cells=room?[[L('Posts'),(rpt.posts||[]).length],[L('Logged in'),L`${rpt.clients} (${rpt.admins} admin)`],[L('Delivered'),rpt.pushed],[L('Uptime'),uptimeText(rpt.uptime)],['Flood RX',rpt.flood_rx],['Flood TX',rpt.flood_tx],['Direct RX',rpt.direct_rx],['Direct TX',rpt.direct_tx]]
  :[[L('Relayed'),status.relayed],[L('Neighbors'),(rpt.neighbours||[]).length],[L('Logged in'),L`${rpt.clients} (${rpt.admins} admin)`],[L('Uptime'),uptimeText(rpt.uptime)],['Flood RX',rpt.flood_rx],['Flood TX',rpt.flood_tx],['Direct RX',rpt.direct_rx],['Direct TX',rpt.direct_tx]];
 $('rptStats').innerHTML=cells.map(([n,v])=>`<div><small>${n}</small><b>${esc(String(v??'—'))}</b></div>`).join('');
 if(room){const posts=rpt.posts||[];$('roomPosts').innerHTML=posts.length?posts.map(m=>`<div class="row" style="min-height:44px;align-items:flex-start">${ic(m.own?'room':'person',m.own?'warn':'muted')}<span class="main"><b style="white-space:normal">${esc(m.text)}</b><small>${m.own?L('room'):esc(m.author)} · ${timeText(m.time)||''}</small></span></div>`).join(''):`<p class="small muted" style="margin:4px">${L`No posts yet. Members write from the MeshCore app after logging in with the room password.`}</p>`}
 else{const nb=rpt.neighbours||[];$('rptNeighbours').innerHTML=nb.length?nb.map(n=>`<div class="row" style="min-height:44px">${ic('tower','violet')}<span class="main"><b>${esc(n.key)}</b><small>${L`${n.seconds<60?L('just now'):L`${ago(n.seconds)} ago`} · SNR ${Number(n.snr).toFixed(1)} dB`}</small></span></div>`).join(''):`<p class="small muted" style="margin:4px">${L`No neighboring repeaters heard yet. They appear from their zero-hop adverts or after the command`} <code>discover.neighbors</code>.</p>`}
 if(rptFormBuilt&&$('rptForm').contains(document.activeElement))return; // do not rebuild under the cursor
 rptFormBuilt=true;const set=(id,n,h,c)=>`<div class="set"><span class="dot"></span><label class="name" for="${id}">${n}<small>${h}</small></label>${c}</div>`;
 const sw=(id,on)=>`<button type="button" id="${id}" class="sw${on?' on':''}" role="switch" aria-checked="${!!on}"></button>`;
 const fwd=set('rptFwd',L('Relaying'),room?L('Relay other nodes\' packets (usually off for a room)'):L('Relay packets of other MeshCore nodes'),sw('rptFwd',rpt.forwarding));
 $('rptForm').innerHTML=(room?'':fwd)
  +set('rptPass',L('Admin password'),L('Login from the MeshCore app; 1–15 characters'),`<input id="rptPass" class="pw" maxlength="15" autocomplete="off" value="${esc(rptSecrets.password||'')}"><button type="button" class="btn" data-pw="admin">OK</button>`)
  +set('rptGuest',room?L('Room password'):L('Guest password'),room?L('Members read and write; empty — empty password'):L('Read only; empty — login with empty password'),`<input id="rptGuest" class="pw" maxlength="15" autocomplete="off" value="${esc(rptSecrets.guest_password||'')}"><button type="button" class="btn" data-pw="guest">OK</button>`)
  +(room?set('rptRead',L('Read without password'),L('Any password — read only'),sw('rptRead',rpt.read_only_login)):'')
  +set('rptAdv',L('Local advert'),L('Without relaying, every N minutes'),`<select id="rptAdv">${intervalOptions(ADVERT_MINUTES,rpt.advert_minutes,L('min'))}</select>`)
  +set('rptFlood',L('Network advert'),L('With relaying, every N hours'),`<select id="rptFlood">${intervalOptions(FLOOD_HOURS,rpt.flood_advert_hours,L('h'))}</select>`)+(room?fwd:'')}
async function rptRun(line,ok){try{const r=await command('server cli '+line),bad=/^(Err|Error)/i.test(r);notify(bad?r:ok||r,bad?'bad':'ok');rptFormBuilt=false;await loadServer(true);return r}catch(e){notify(e.message,'bad')}}
async function rptPassword(kind){const v=$(kind==='admin'?'rptPass':'rptGuest').value;if(/[^\x20-\x7e]/.test(v)){notify(L('Latin letters, digits and symbols only'),'bad');return}if(kind==='admin'&&!v){notify(L('Admin password cannot be empty'),'bad');return}await rptRun(kind==='admin'?'password '+v:'set guest.password '+v,L('Password saved'))}
async function roomPost(){const t=$('roomText').value.trim();if(!t)return;if(bytes(t)>151){notify(L('Post: up to 151 bytes of UTF-8'),'bad');return}try{await command('server post '+t);$('roomText').value='';notify(L('Post saved; members will receive it in turn'),'ok');await loadServer(false)}catch(e){notify(e.message,'bad')}}

// One refused poll is not a logout: a busy board can lose a request's headers (Authorization among them).
let authFails=0;
async function refresh(){if(refreshing||uploading||!auth)return;refreshing=true;refreshAgain=false;const started=Date.now();try{
 const got=[];for(const path of ['/api/status','/api/messages'+(route==='chat'?'?chat='+encodeURIComponent(recipient):''),'/api/nodes','/api/config','/api/navigation','/api/maps'])got.push(await request(path)); // an open chat: all its messages
 const obj=v=>v&&typeof v==='object'&&!Array.isArray(v);if(!obj(got[0])||!Array.isArray(got[1])||!Array.isArray(got[2])||!obj(got[3]))throw Error(L('unexpected reply, retrying')); // a mixed-up answer must not replace the data
 [status,history,peers,config,navInfo,mapInfo]=got;outbox=outbox.filter(m=>!m.okAt||m.okAt>started);fetchedAt=Date.now();clockBase={unix:status.unix_time,at:Date.now()};
 await refreshChess(false,false);
 if(Date.now()-duelAt>=(DUEL_PAGES.includes(route)?0:duelOk===false?120000:15000))await refreshDuel(false,false); // checkers and sea battle: slower off their pages
 if(pet===null||route==='home'&&Date.now()-petAt>60000)await loadPet(); // the home tile; the pet page polls itself
 if(dice===null||route==='home'&&Date.now()-diceAt>60000)await loadDice();
 PAGES.server[0]=status.role==='room'?L('Room'):L('Repeater');
 if(route==='server')await loadServer(false);
 if(status.channels!==undefined&&(!chans||chans.channels.length!==status.channels||(status.channels_paused!==undefined&&chans.channels.reduce((n,c,i)=>n|(c.policy?.paused?1<<i:0),0)!==status.channels_paused)||['addch','chinfo'].includes(route)))await loadChans();
 if(!readInit){readInit=true;if(store('read')===null)for(const id of conversationIds())markRead(id)}
 const e=status.event;if(eventSeen!==null&&e!==eventSeen&&route==='chat'&&!e.startsWith('New message from '))notify(eventLabel(e),e.startsWith('Delivered')?'ok':/^No delivery|^Radio TX|^TX failed/.test(e)?'bad':'accent');eventSeen=e;
 alertScan(); // new messages: alertFor() decides
 if(mapState.follow&&status.gps_fix)mapState={...mapState,lat:status.latitude,lon:status.longitude,center:true};
 if(!mapState.center)mapHome();
 for(const v of document.querySelectorAll('.version'))v.textContent=String(status.firmware||'').replace(/^(MeshMesh|BoT Mesh|Murmur)\s*/,'')+(status.build?L` · build ${status.build}`:'');
 render();authFails=0;}catch(e){if(/Authentication/.test(e.message)){if(++authFails<2)return;auth='';try{sessionStorage.removeItem('mm-auth')}catch{}clearInterval(timer);$('app').hidden=true;$('login').hidden=false;hud();notify(L('Wi-Fi password required'),'warn')}else notify(L`No connection to the device: ${e.message}`,'bad')}finally{refreshing=false;if(refreshAgain)setTimeout(refresh,0)}}

