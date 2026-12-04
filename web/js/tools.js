// Wardrive (docs/wardrive.md): the log's settings and state, its points on the map page and the exports. Records of
// "wardrive log": mesh [time,lat,lon,kind,type,hops,snr,rssi,hash,count,flags] (kind 0 heard, 1 ping, 2 echo; lat/lon
// in 1e-6 degrees), nets [time,lat,lon,kind,mac,channel,rssi,auth,name,flags] (kind 0 Wi-Fi, 1 Bluetooth).
let wdData=null,wdTimer=null,wdBusy=false,wdPoints=[],wdLoading=false,wdTaskText='';
const wdOn=d=>!!d&&(d.passive||d.ping||d.nets);
async function loadWardrive(){if(wdBusy)return;wdBusy=true;try{wdData=await request('/api/wardrive');if(route==='wardrive')renderWardrive();if(wdData.points!==wdPoints.length)loadWardriveLog(wdData.points)}catch(e){notify(e.message,'bad')}finally{wdBusy=false;if(route==='wardrive'){clearTimeout(wdTimer);wdTimer=setTimeout(loadWardrive,3000)}}}
async function wardriveRecords(kind,from,progress){const out=[];for(let at=from;;){const r=await request(`/api/wardrive/log?kind=${kind}&from=${at}`);out.push(...r.records);progress?.(at+r.records.length,r.total);if(!r.records.length||r.next>=r.total)return out;at=r.next}}
// New records only; a shorter log (cleared, or its oldest half dropped) is read again from the start.
async function loadWardriveLog(total){if(wdLoading)return;wdLoading=true;try{if(total===undefined)total=(await request('/api/wardrive')).points;if(total<wdPoints.length)wdPoints=[];if(total>wdPoints.length)wdPoints.push(...await wardriveRecords('mesh',wdPoints.length));if(route==='map')drawMap()}catch{}finally{wdLoading=false}}
const wdColor=(snr,kind,count)=>kind===1&&!count?'#e5564d':snr>=5?'#4cc26b':snr>=-5?'#e9b13b':'#f08a4b';
function wdDraw(ctx,point,w,h){for(const r of wdPoints){if(r[3]===2)continue;const [x,y]=point(r[1]/1e6,r[2]/1e6);if(x<-6||y<-6||x>w+6||y>h+6)continue;const ping=r[3]===1;
 ctx.fillStyle=ping?'#000':'rgba(0,0,0,.5)';ctx.beginPath();ctx.arc(x,y,ping?6:3.5,0,7);ctx.fill();ctx.fillStyle=wdColor(r[6],r[3],r[9]);ctx.beginPath();ctx.arc(x,y,ping?4.5:2.5,0,7);ctx.fill()}}
function renderWardrive(){const v=$('wdView');if(v.contains(document.activeElement)&&['INPUT','SELECT'].includes(document.activeElement.tagName))return;const d=wdData;if(!d){v.textContent=L('Loading…');return}
 if(!d.supported){v.innerHTML=`<div class="card pad"><p>${L`Wardrive is not included in this firmware image.`}</p></div>`;return}
 const on=wdOn(d),pos=d.position?`GPS: ${d.position.lat.toFixed(5)}, ${d.position.lon.toFixed(5)}`:L('No position: needs a GPS fix'),
  last=d.pinging?L('Ping sent, listening for repeaters…'):!d.last?L('No pings yet'):d.last.count?L`Last ping: ${plural(d.last.count,'{n} repeater','{n} repeaters')}, best ${esc(d.last.hash)} ${d.last.snr.toFixed(1)} dB · ${ago(d.last.age)}`:L`Nobody repeated the last ping · ${ago(d.last.age)}`,
  reps=[...d.repeaters].sort((a,b)=>(b.echoes*4+b.rx)-(a.echoes*4+a.rx)||b.snr-a.snr),
  own=(chans?.channels||[]).filter(c=>c.id!=='ALL'&&c.joined!==false);
 v.innerHTML=`<div class="card pad"><div class="detail"><span>${L`Status`}</span><b class="${on?'ok':'muted'}">${on?[d.passive&&L('receiving'),d.ping&&L('pings'),d.nets&&'Wi-Fi/BLE'].filter(Boolean).join(' + '):L('off')}</b></div><div class="detail"><span>${L`Position`}</span><b class="${d.position?'':'warn'}">${pos}</b></div>
  <div class="detail"><span>${L`Points in log`}</span><b>${L`${d.points} of ${d.capacity}`}</b></div>${d.nets_supported?`<div class="detail"><span>${L`Wi-Fi and BLE`}</span><b>${L`${d.nets_logged} of ${d.nets_capacity}`}</b></div>`:''}
  <div class="detail"><span>${L`Pings`}</span><b>${L`${d.pings} sent · ${d.pings_heard} heard`}</b></div><p class="small ${d.pinging?'':d.last&&!d.last.count?'bad':'muted'}">${last}</p>
  <div class="btns">${on?`<button class="btn" data-wd-act="stop">${L`Stop`}</button>`:`<button class="btn primary" data-wd-start>${L`Start: receive + pings`}</button>`}<button class="btn" data-wd-act="ping" ${d.position&&!d.pinging?'':'disabled'}>${L`Ping now`}</button><button class="btn" data-go="map">${L`On map`}</button></div></div>
 <h3>${L`Repeaters`}</h3><div class="card pad">${reps.length?reps.slice(0,12).map(r=>`<div class="detail"><span><b>${esc(r.hash)}</b> <span class="${r.snr>=5?'ok':r.snr>=-5?'warn':'bad'}">${L`${r.snr.toFixed(1)} dB`}</span></span><b class="small">${L`echo ${r.echoes} · rx ${r.rx} · ${ago(r.age)}`}</b></div>`).join(''):`<p class="muted small">${L`Nobody heard yet. The hash is the first bytes of the repeater key, as in the packet path.`}</p>`}</div>
 <h3>${L`Settings`}</h3><div class="card pad"><label class="two"><span>${L`Log received packets`}</span><input type="checkbox" data-wd-set="passive" ${d.passive?'checked':''}></label><label class="two"><span>${L`Pings to channel`}</span><input type="checkbox" data-wd-set="ping" ${d.ping?'checked':''}></label>
  <label class="two"><span>${L`Coordinates in ping text`}</span><input type="checkbox" data-wd-set="coords" ${d.coords?'checked':''}></label>${d.nets_supported?`<label class="two"><span>${L`Log Wi-Fi and BLE (radar)`}</span><input type="checkbox" data-wd-set="nets" ${d.nets?'checked':''}></label>`:''}
  <label>${L`Ping every, m`}<input type="number" min="50" max="5000" step="50" value="${d.distance}" data-wd-set="distance"></label><label>${L`At most once per, s`}<input type="number" min="15" max="3600" value="${d.interval}" data-wd-set="interval"></label>
  <label>${L`Ping channel`}<select data-wd-set="channel"><option value="" ${d.channel?'':'selected'}>${L`#wardrive (join on first ping)`}</option>${own.map(c=>`<option value="${esc(c.id)}" ${c.id===d.channel?'selected':''}>${esc(c.name)}</option>`).join('')}</select></label>
  <p class="small faint">${L`A ping is a short channel message; copies relayed by repeaters within 30 s show who heard you. With coordinates in the text, the channel learns where you are. The log is stored on the board and is not transmitted. While Wi-Fi and BLE are logged, the radar holds Wi-Fi: the access point and internet client wait.`}</p></div>
 <h3>${L`Export`}</h3><div class="card pad"><div class="btns"><button class="btn" data-wd-export="csv">CSV</button><button class="btn" data-wd-export="geojson">GeoJSON</button><button class="btn" data-wd-export="kml">KML</button>${d.nets_supported?`<button class="btn" data-wd-export="wigle">${L`Wi-Fi/BLE for WiGLE`}</button>`:''}</div><p class="small muted" id="wdTask">${esc(wdTaskText)}</p><button class="btn bad" data-wd-act="clear" style="margin-top:8px">${L`Clear log…`}</button></div>`}
async function wardriveDo(body){try{const r=await request('/api/wardrive',body);if(typeof r==='string'&&r.startsWith('OK'))notify(r.slice(3));await loadWardrive()}catch(e){notify(e.message,'bad')}}
const wdIso=t=>t?new Date(t*1000).toISOString():'';
const wdAuth=['[ESS]','[WEP][ESS]','[WPA-PSK-CCMP+TKIP][ESS]','[WPA2-PSK-CCMP][ESS]','[WPA-PSK-CCMP+TKIP][WPA2-PSK-CCMP+TKIP][ESS]','[WPA2-EAP-CCMP][ESS]','[WPA3-SAE-CCMP][ESS]','[WPA2-PSK-CCMP][WPA3-SAE-CCMP][ESS]','[WAPI-PSK][ESS]'];
async function wardriveExport(kind){const task={set textContent(v){wdTaskText=v;const e=$('wdTask');if(e)e.textContent=v}},stamp=new Date().toISOString().slice(0,16).replace(/[:T]/g,'-');try{const nets=kind==='wigle',rows=await wardriveRecords(nets?'nets':'mesh',0,(n,t)=>task.textContent=L`Reading log: ${n} of ${t}`),kinds=['heard','ping','echo'],q=s=>`"${String(s).replace(/"/g,'""')}"`;
 if(!rows.length)throw Error(L('Log is empty'));let out,name,type='text/plain';
 if(nets){const t=x=>x?new Date(x*1000).toISOString().replace('T',' ').slice(0,19):'';out='WigleWifi-1.4,appRelease=Murmur '+(status.version||'')+',model='+(status.board||'')+',release=,device=Murmur,display=,board='+(status.board||'')+',brand=Murmur\nMAC,SSID,AuthMode,FirstSeen,Channel,RSSI,CurrentLatitude,CurrentLongitude,AltitudeMeters,AccuracyMeters,Type\n'+rows.map(r=>[r[4],q(r[8]),r[3]?'Misc [LE]':wdAuth[r[7]]||'[ESS]',t(r[0]),r[5],r[6],r[1]/1e6,r[2]/1e6,0,10,r[3]?'BLE':'WIFI'].join(',')).join('\n');name=`meshmesh-wigle-${stamp}.csv`;type='text/csv'}
 else if(kind==='csv'){out='time_utc,latitude,longitude,kind,payload_type,hops,snr_db,rssi_dbm,hash,repeaters\n'+rows.map(r=>[wdIso(r[0]),r[1]/1e6,r[2]/1e6,kinds[r[3]],r[4],r[5],r[6],r[3]===0?r[7]:'',r[8],r[3]===1?r[9]:''].join(',')).join('\n');name=`meshmesh-wardrive-${stamp}.csv`;type='text/csv'}
 else if(kind==='geojson'){out=JSON.stringify({type:'FeatureCollection',features:rows.map(r=>({type:'Feature',geometry:{type:'Point',coordinates:[r[2]/1e6,r[1]/1e6]},properties:{time:wdIso(r[0]),kind:kinds[r[3]],payload_type:r[4],hops:r[5],snr:r[6],rssi:r[3]===0?r[7]:null,hash:r[8],repeaters:r[3]===1?r[9]:null}}))});name=`meshmesh-wardrive-${stamp}.geojson`;type='application/geo+json'}
 else{const x=s=>String(s).replace(/&/g,'&amp;').replace(/</g,'&lt;'),col=r=>({'#4cc26b':'ff6bc24c','#e9b13b':'ff3bb1e9','#f08a4b':'ff4b8af0','#e5564d':'ff4d56e5'})[wdColor(r[6],r[3],r[9])];
  out='<?xml version="1.0" encoding="UTF-8"?>\n<kml xmlns="http://www.opengis.net/kml/2.2"><Document><name>Murmur wardrive</name>'+rows.filter(r=>r[3]!==2).map(r=>`<Placemark><name>${x(r[3]===1?(r[9]?r[9]+' rpt '+r[8]:'no repeater'):r[8]||'rx')}</name><description>${x(`${kinds[r[3]]} ${wdIso(r[0])} SNR ${r[6]} dB`)}</description><Style><IconStyle><color>${col(r)}</color><scale>${r[3]===1?0.8:0.5}</scale></IconStyle></Style><Point><coordinates>${r[2]/1e6},${r[1]/1e6}</coordinates></Point></Placemark>`).join('')+'</Document></kml>';name=`meshmesh-wardrive-${stamp}.kml`;type='application/vnd.google-earth.kml+xml'}
 download(out,name,type);task.textContent=L`Records saved: ${rows.length}`}catch(e){task.textContent='';notify(e.message,'bad')}}
document.addEventListener('click',e=>{const b=e.target.closest('[data-wd-act],[data-wd-start],[data-wd-export]');if(!b)return;
 if(b.dataset.wdExport){wardriveExport(b.dataset.wdExport);return}
 if(b.dataset.wdStart!==undefined){wardriveDo({action:'settings',passive:true,ping:true});return}
 const a=b.dataset.wdAct;if(a==='clear'&&!confirm(L('Delete the wardrive log from the board? Export it first.')))return;if(a==='clear')wdPoints=[];wardriveDo({action:a})});
document.addEventListener('change',e=>{const t=e.target;const k=t.dataset.wdSet;if(!k)return;if(k==='channel'&&!t.value)return;wardriveDo({action:'settings',[k]:t.type==='checkbox'?t.checked:k==='channel'?t.value:Number(t.value)})});
async function peopleDo(body){try{await request('/api/people',body);await loadPeople()}catch(e){notify(e.message,'bad')}}
// Counting goes out in order and shows at once; the refresh does not overwrite it while requests are under way.
function peopleSend(body,reload){peoplePending++;peopleQueue=peopleQueue.then(()=>request('/api/people',body)).catch(e=>{notify(e.message.replace(/^ERR /,''),'bad');reload=true}).finally(()=>{if(!--peoplePending&&reload!==false)loadPeople()});return peopleQueue}
function tallyAct(a){const d=peopleData;if(!d)return;const [op,x,y]=a.split(' '),i=+x,cards=tallyCards(d),c=cards[i],index=d.counters?{index:i}:{};
 if(op!=='reset'&&op!=='del')peopleArmed='';
 if(op==='plus'||op==='minus'){const delta=op==='plus'?1:-1;if(!c||c.value+delta<0||c.value+delta>999999)return;c.value+=delta;d.manual=cards[Math.min(d.current||0,cards.length-1)].value;renderPeople();navigator.vibrate?.(10);peopleSend({action:'change',delta,...index},false);return}
 if(op==='go'){const strip=$('tally');strip?.scrollTo({left:i*strip.clientWidth,behavior:'smooth'});return}
 if(op==='add'){peopleSend({action:'add'});return}
 if(op==='edit'){peopleEdit=i;peopleColorFor=-1;renderPeople();return}
 if(op==='cancel'){peopleEdit=-1;document.activeElement?.blur();renderPeople();return}
 if(op==='save'){const name=$('tName').value.trim(),value=Number($('tValue').value);if(new TextEncoder().encode(name).length>23){notify(L('Name: up to 23 bytes'),'warn');return}
  if(!Number.isInteger(value)||value<0||value>999999){notify(L('Value: 0 to 999999'),'warn');return}peopleEdit=-1;document.activeElement?.blur();c.name=name;c.value=value;renderPeople();
  peopleSend({action:'rename',index:i,name});peopleSend({action:'set',index:i,value});return}
 if(op==='pal'){peopleColorFor=peopleColorFor===i?-1:i;renderPeople();return}
 if(op==='color'){peopleColorFor=-1;c.color=+y;renderPeople();peopleSend({action:'color',index:i,color:+y});return}
 if(op==='reset'||op==='del'){if(peopleArmed!==op+i){peopleArmed=op+i;renderPeople();setTimeout(()=>{if(peopleArmed===op+i){peopleArmed='';renderPeople()}},4000);return}
  peopleArmed='';if(op==='reset'){c.value=0;renderPeople()}peopleSend(op==='reset'?{action:'reset',...index}:{action:'delete',index:i})}}
document.addEventListener('click',e=>{const t=e.target.closest('[data-tally]');if(t&&$('peopleView').contains(t)){tallyAct(t.dataset.tally);return}const b=e.target.closest('[data-people-act]');if(b)peopleDo({action:b.dataset.peopleAct})});
document.addEventListener('change',e=>{const k=e.target.dataset.peopleSetting;if(k)peopleDo({action:'settings',[k]:e.target.type==='checkbox'?e.target.checked:Number(e.target.value)})});

document.addEventListener('click',e=>{if(e.target.closest('#quickReply'))go('quick/'+recipient)});
document.addEventListener('input',e=>{const form=e.target.closest('[data-quick-form]');if(!form||!quick)return;const b=form.querySelector('[data-quick-send]'),changed=e.target.value!==quick.presets[Number(form.dataset.quickForm)];b.disabled=changed||!e.target.value;b.title=changed?L('Save the template first'):''});
// One device owns these presets; every transport uses the same command API.
let quick=null,quickBusy=false;
async function loadQuick(){try{quick=await request('/api/quick');await loadChans();if(route==='quick')renderQuick()}catch(e){notify(e.message,'bad')}}
function renderQuick(){if(!quick){$('quickView').textContent=L('Loading…');return}const targets=[...(chans?.channels||[]).map(c=>({id:c.id,name:c.name})),...peers.filter(p=>[1,3].includes(p.type)).map(p=>({id:p.id,name:p.name}))];
 const active=param||quick.to,valid=targets.some(t=>t.id===active);$('quickView').innerHTML=`<div class="card pad"><label>${L`Recipient`}<select id="quickTarget">${valid?'':`<option value="" selected>${L`Choose recipient`}</option>`}${targets.map(p=>`<option value="${esc(p.id)}" ${p.id===active?'selected':''}>${esc(p.name)}</option>`).join('')}</select></label><label class="two" style="margin-top:12px"><span>${L`Add GPS position`}</span><input type="checkbox" id="quickGps" ${quick.gps?'checked':''}></label><p class="small faint">${L`Position is available with a GPS fix and trusted time. Limit for the recipient: ${isChan(active)?(status.public_message_limit||quick.limit):151} bytes of UTF-8, including position.`}</p></div><h3>${L`Templates`}</h3>${quick.presets.map((text,i)=>`<form class="card pad" data-quick-form="${i}" style="margin-bottom:8px"><label>${i+1}<textarea name="text" rows="2" maxlength="160">${esc(text)}</textarea></label><div class="btns" style="margin-top:8px"><button class="btn" type="submit">${L`Save`}</button><button class="btn primary" type="button" data-quick-send="${i}" ${valid&&text?'':'disabled'}>${L`Send`}</button></div></form>`).join('')}`}
async function quickDo(body){if(quickBusy)return;quickBusy=true;try{const r=await request('/api/quick',body);notify(body.action==='send'?L('Message queued'):L('Templates saved'),'ok');if(body.action==='send')await refresh();else await loadQuick();return r}catch(e){notify(e.message,'bad')}finally{quickBusy=false}}
document.addEventListener('submit',e=>{const i=e.target.dataset.quickForm;if(i===undefined)return;e.preventDefault();const text=e.target.elements.text.value;if(new TextEncoder().encode(text).length>160){notify(L('Template: up to 160 bytes of UTF-8'),'bad');return}quickDo({action:'set',index:Number(i),text})});
document.addEventListener('click',e=>{const b=e.target.closest('[data-quick-send]');if(b)quickDo({action:'send',index:Number(b.dataset.quickSend),...(param?{to:param}:{})})});
document.addEventListener('change',e=>{if(e.target.id==='quickTarget'&&e.target.value){param='';window.history.replaceState(null,'','#quick');quickDo({action:'target',to:e.target.value})}if(e.target.id==='quickGps')quickDo({action:'gps',enabled:e.target.checked})});

// Mesh pet (firmware "pet", docs/pet.md): its look comes as 256 inks (one digit a pixel) and the page draws
// them in the colours of its species, as the M9 does. Optional: without one the page offers to start it.
let pet=null,petAt=0,petTimer=null,petBusy=false,petArmed=0,petNaming=false; // petArmed: the first tap of "let it go"; petNaming: the name field is open
const PET_STAGE={egg:L('Egg'),baby:L('Baby'),kid:L('Child'),teen:L('Teen'),adult:L('Adult'),dead:L('Dead')};
const PET_MOOD={happy:[L('happy'),'ok'],calm:[L('calm'),'muted'],hungry:[L('hungry'),'warn'],lonely:[L('bored'),'warn'],asleep:[L('sleeping'),'muted'],ill:[L('sick'),'bad'],eating:[L('eating'),'ok'],gone:[L('dead'),'bad']};
async function loadPet(){if(petBusy)return;petBusy=true;try{pet=await request('/api/pet');petAt=Date.now()}catch(e){if(!pet)pet=false}finally{petBusy=false}}
function enterPet(){if(petTimer)return;loadPet().then(()=>{if(route==='pet')renderPet()});
 petTimer=setInterval(async()=>{if(route!=='pet'){clearInterval(petTimer);petTimer=null;return}await loadPet();if(route==='pet'&&!petNaming)renderPet()},1200)}
// Optional modules (firmware src/core/Modules.h): status.modules lists those built in; older firmware has them all.
const hasModule=m=>typeof status.modules!=='string'||status.modules.split(' ').includes(m);
function petTile(){const p=pet;if(!p||!hasModule('pet'))return[];const detail=p.stage==='none'?L('No pet'):p.stage==='dead'?L('Dead'):p.stage==='egg'?L('Egg'):`${p.name} · ${(PET_MOOD[p.mood]||[''])[0]}`;
 return[['pet','paw',p.needs_care?'warn':p.stage==='none'?'muted':'pink',L('Pet'),detail]]}
function petAge(s){s=s||0;if(s<3600)return L`${Math.floor(s/60)} min`;if(s<86400)return L`${Math.floor(s/3600)} h`;return L`${Math.floor(s/86400)} d${s%86400>=3600?L` ${Math.floor(s%86400/3600)} h`:''}`}
function petSvg(p){
 const dead=p.stage==='dead',body=dead?'#8d99a6':p.mood==='ill'?'#9fb08a':p.body,dark=c=>'#'+[1,3,5].map(i=>Math.round(parseInt(c.substr(i,2),16)*.32).toString(16).padStart(2,'0')).join('');
 const c=[null,dead?'#2a3542':dark(body),body,dead?'#c5ccd3':p.accent,'#101418','#f472b6','#4f9df7','#f6f669','#f4ecd8'];let r='';
 for(let i=0;i<256;i++){const k=+p.sprite[i];if(k)r+=`<rect x="${i%16}" y="${i>>4}" width="1.04" height="1.04" fill="${c[k]}"/>`}
 return `<svg viewBox="0 0 16 16" shape-rendering="crispEdges">${r}</svg>`}
function petBar(name,v,c){return `<div class="petbar"><span>${name}</span><div class="meter"><b style="width:${Math.max(v?3:0,v/10)}%;background:var(--${v>=500?'ok':v>=250?'warn':'bad'})"></b></div><em class="${v<250?'bad':''}">${Math.round(v/10)}%</em></div>`}
function petMemory(p){const g=p.graves||[];if(!g.length)return'';return `<h3>${L`Memorial`}</h3><div class="list">${g.map(x=>`<div class="row"><span class="main"><b>${esc(x.name)}</b><small>${L`${esc(x.kind||'')} · lv. ${x.level} · lived ${petAge(x.age_s)} · ${x.cause==='hunger'?L('of hunger'):L('of loneliness')}`}</small></span></div>`).join('')}</div>`}
function renderPet(){const v=$('petView'),p=pet;if(petNaming&&$('petName'))return; // the page refresh must not wipe the name being typed
 if(p===null){v.innerHTML=`<div class="empty">${L`Loading…`}</div>`;return}
 if(p===false){v.innerHTML=`<div class="empty">${L`${ic('paw')}This firmware has no pet`}<small>${L`Update the device firmware`}</small></div>`;return}
 const about=`<p class="small faint" style="margin:10px 4px">${L`The pet lives on the device and feeds on the airwaves: received and relayed packets, messages, delivery confirmations, new nodes and chess wins. Time passes while the device is on. Hunger and loneliness drain health; at zero the pet dies unless death is turned off.`}</p>`;
 if(p.stage==='none'){v.innerHTML=`<div class="card pad" style="text-align:center">${ic('paw','faint').replace('class="ic','style="font-size:56px;display:block;margin:8px auto" class="ic')}<b>${L`No pet`}</b><p class="muted" style="margin:8px 0 14px">${L`A pixel creature of one of 15 species: it grows, talks and needs care. Optional.`}</p><button class="btn primary" data-pet="adopt">${L`Adopt a pet`}</button></div>${about}${petMemory(p)}`;return}
 const egg=p.stage==='egg',dead=p.stage==='dead',mood=PET_MOOD[p.mood]||['',''],from=25*p.level*(p.level-1),to=25*(p.level+1)*p.level;
 const anim=dead?'':egg?(p.hatch_left_s<300?'rock':''):p.mood==='asleep'?'slow':'bob';
 let info=`<div class="pethead"><b>${esc(p.name)}</b><small>${dead||egg?PET_STAGE[p.stage]:L`${esc(p.kind)} · ${PET_STAGE[p.stage]} · lv. ${p.level}`}</small></div>`;
 if(egg)info+=`<p style="margin:12px 0 4px">${L`Hatches in ${petAge(p.hatch_left_s)}`}</p><div class="meter"><b style="width:${Math.max(3,(900-p.hatch_left_s)/9)}%;background:var(--accent)"></b></div>`;
 else if(dead)info+=`<p style="margin:12px 0 4px">${L`Lived ${petAge(p.age_s)}`}</p><p class="bad" style="margin:0">${p.cause==='hunger'?L('of hunger'):L('of loneliness')}</p>`;
 else info+=`<p class="${mood[1]}" style="margin:8px 0 2px;font-weight:700">${mood[0]}</p>${petBar(L('Fullness'),p.food)}${petBar(L('Joy'),p.joy)}${petBar(L('Health'),p.health)}
  <div class="petbar"><span>${L`XP`}</span><div class="meter"><b style="width:${Math.min(100,Math.max(2,(p.xp-from)*100/(to-from)))}%;background:var(--violet)"></b></div><em class="muted">${p.xp-from}/${to-from}</em></div>
  <div class="cells" style="padding:8px 0 0"><div><small>${L`Treats`}</small><b>${p.snacks}</b></div><div><small>${L`Friends`}</small><b>${p.friends}</b></div><div><small>${L`Age`}</small><b>${petAge(p.age_s)}</b></div><div><small>${L`Packets`}</small><b>${p.packets+p.relays}</b></div></div>`;
 const b=(a,t,cls='')=>`<button class="btn ${cls}" data-pet="${a}">${t}</button>`;
 const acts=petNaming?`<input id="petName" maxlength="40" value="${esc(p.name)}" style="flex:2 1 160px">${b('rename',L('Save'),'primary')}${b('noname',L('Cancel'))}`:dead?b('adopt',L('New egg'),'primary'):egg?b('cuddle',L('Knock'),'primary')+b('name',L('Name')):b('cuddle',L('Pet'),'primary')+b('feed',L`Feed (${p.snacks})`)+(p.health<800?b('heal',L('Heal')):'')+b('name',L('Name'));
 const armed=Date.now()-petArmed<5000;
 v.innerHTML=`<div class="petgrid"><div class="card petstage">${p.speech?`<div class="petsay">${esc(p.speech)}</div>`:''}<div class="petbox ${anim}">${petSvg(p)}</div><div class="petshadow"></div></div><div class="card pad">${info}</div></div>
  <div class="btns" style="margin-top:10px">${acts}</div><div class="btns" style="margin-top:8px">${b('mortal',p.mortal?L('Death: on'):L('Death: off'))}${b('release',armed?L('Really release?'):L('Release…'),armed?'danger armed':'danger')}</div>${about}${petMemory(p)}`}
async function petAct(a){if(!pet)return;let line='pet '+a;
 if(a==='release'&&Date.now()-petArmed>=5000){petArmed=Date.now();notify(L`Once more and ${pet.name} leaves without a gravestone`,'warn');renderPet();setTimeout(()=>{if(route==='pet')renderPet()},5100);return}
 if(a==='release')petArmed=0;
 if(a==='name'){petNaming=true;$('petView').innerHTML='';renderPet();const f=$('petName');f.focus();f.select();return}
 if(a==='noname'){petNaming=false;renderPet();return}
 if(a==='rename'){const n=$('petName').value.trim(),bytes=new TextEncoder().encode(n).length;if(!bytes||bytes>15){notify(L('Name: 1 to 15 bytes'),'warn');return}line='pet name '+n;a='name';petNaming=false}
 if(a==='mortal')line='pet mortal '+(pet.mortal?'off':'on');
 try{const r=await command(line),j=r.indexOf('{');if(j>=0){pet=JSON.parse(r.slice(j));petAt=Date.now()}
  if(a==='name')notify(L('Name saved'),'ok');else if(a==='mortal')notify(pet.mortal?L('Death on'):L('Death off: the pet will get sick but won\'t die'),'muted');else if(a==='release')notify(L('The pet was set free'),'muted');
  renderPet()}catch(e){notify(e.message,'bad')}}
document.addEventListener('click',e=>{const t=e.target.closest('[data-pet]');if(t)petAct(t.dataset.pet)});

