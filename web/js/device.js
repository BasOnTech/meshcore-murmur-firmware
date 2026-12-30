// Navigation: compass rose, GPS and clock, position and calibration.
function renderNav(){
 const valid=navInfo.heading_valid,h=navInfo.magnetic_heading||0,P=Math.PI/180;let s='<circle cx="60" cy="60" r="57" fill="var(--card)" stroke="var(--line)" stroke-width="2"/>';
 for(let a=0;a<360;a+=30){const r=a*P,l=a%90?5:9;s+=`<line x1="${60+54*Math.sin(r)}" y1="${60-54*Math.cos(r)}" x2="${60+(54-l)*Math.sin(r)}" y2="${60-(54-l)*Math.cos(r)}" stroke="var(--${a%90?'faint':'dim'})" stroke-width="1.6"/>`}
 [L('N'),L('E'),L('S'),L('W')].forEach((t,k)=>{const r=k*Math.PI/2;s+=`<text x="${60+40*Math.sin(r)}" y="${65-40*Math.cos(r)}" text-anchor="middle" font-size="14" font-weight="700" fill="var(--${k?'dim':'bad'})">${t}</text>`});
 if(valid){const r=h*P,bx=6*Math.cos(r),by=6*Math.sin(r);s+=`<polygon points="${60+48*Math.sin(r)},${60-48*Math.cos(r)} ${60+bx},${60+by} ${60-bx},${60-by}" fill="var(--accent)"/><circle cx="60" cy="60" r="3.5" fill="var(--ink)"/>`}else s+='<text x="60" y="66" text-anchor="middle" font-size="16" font-weight="700" fill="var(--faint)">--</text>';
 $('rose').innerHTML=s;$('headingText').innerHTML=valid?`<b style="font-size:20px">${Math.round(h)%360}°</b> <span class="muted">${L`magnetic`}</span>`:`<span class="warn">${!navInfo.available?L('no magnetometer'):navInfo.calibrated?L('hold level'):L('not calibrated')}</span>`;
 const fix=status.gps_fix,src=status.clock_source,gps=!config.gps?[L('off'),'muted']:fix?[L('position fixed'),'ok']:status.clock_conflict?[L('old date'),'warn']:[L('searching'),'warn'];
 const rows=[[extGps()?L('External GPS'):'GPS',gps[0],gps[1]],[L('Satellites'),status.satellites??0],[L('Latitude'),fix?status.latitude.toFixed(5):'—'],[L('Longitude'),fix?status.longitude.toFixed(5):'—'],[L('Clock'),(src==='unset'?L('not set'):src==='manual'?L('manual'):src)+(status.clock_trusted?L(' · trusted'):'')],[L('Compass'),!navInfo.available?L('none'):navInfo.calibrating?plural(navInfo.samples,'{n} sample','{n} samples'):navInfo.calibrated?L('calibrated'):L('calibration needed'),navInfo.calibrating?'warn':'']];
 $('navRows').innerHTML=rows.map(([a,b,c])=>`<div class="detail"><span>${a}</span><span class="${c||''}">${esc(b)}</span></div>`).join('');
 $('shareHint').textContent=fix?L('Advert with GPS'):L('A fresh GPS position is needed');$('calTitle').textContent=navInfo.calibrating?L('Finish calibration'):L('Calibrate compass');$('calHint').textContent=!navInfo.available?L('This node has no magnetometer'):navInfo.calibrating?L('Rotate in all directions'):L('Rotate for 20+ seconds');$('calibrate').disabled=!navInfo.available;
 $('clockInfo').textContent=status.unix_time>1700000000?L`Node time: ${clockText()}${status.clock_conflict?L(' · GPS reports a different time; the set time is kept'):''}`:L('Time not set: messages are stamped without time');
 $('navNote').hidden=!navInfo.available}

// Connections: access point, Bluetooth and the MeshCore identity.
let internetInfo=null;
async function loadConnections(){try{conn=await request('/api/connections');if(!noWifi())internetInfo=await command('internet info')}catch(e){notify(e.message,'bad')}if(route==='connect')renderConnect()}
function renderConnect(){const v=$('connList'),a=document.activeElement;if(v.contains(a)&&['INPUT','TEXTAREA'].includes(a.tagName)&&a.type!=='checkbox')return; // a refresh does not close the keyboard
 const c=conn||{},wifi=status.wifi,ble=status.ble,f=$('internetAdd'),keep=f&&[f.elements.ssid.value,f.elements.password.value];
 const card=(id,icon,on,name,state,extra)=>`<div class="card conn"><div class="top"><span class="icbox">${ic(icon,on?'info':'faint')}</span><div><b>${name}</b><small>${state}</small></div>${id?`<button class="sw${on?' on':''}" data-toggle="${id}" role="switch" aria-checked="${on}" aria-label="${name}"></button>`:''}</div>${extra?`<div class="extra">${extra}</div>`:''}</div>`;
 setHtml(v,(noWifi()?'':card('wifi','wifi',wifi,L('Wi-Fi access point'),wifi?L('Web chat and map downloads'):L('Off'),wifi&&c.ssid?`<b class="acc">${esc(c.ssid)}</b><div>${L`Password:`} <span class="mono" style="font-size:14px">${esc(c.password)}</span></div><small class="muted">${L`${esc(c.ip)} · turning off will disconnect this page`}</small>`:''))
  +card('ble','ble',ble,'Bluetooth LE',ble?L('Murmur and MeshCore apps'):status.ble_restart?L('Off · restart the board to save battery'):L('Off'),ble&&c.pin?`<b class="acc">PIN ${esc(c.pin)}</b><div class="small muted">${esc(c.ble_name||'')}</div>`:'')
  +card('','key',true,L('MeshCore key'),L('Public key of this node'),`<div class="mono" id="pubkey" style="user-select:all">${esc(status.public_key)}</div>`)+internetCard());
 const g=$('internetAdd');if(keep&&g)[g.elements.ssid.value,g.elements.password.value]=keep}
function internetCard(){const d=internetInfo;if(noWifi()||!d||typeof d!=='object')return '';return `<h3>${L`Time and internet over Wi-Fi`}</h3><div class="card pad"><p class="small muted">${esc({off:L('off'),no_network:L('no saved network'),scanning:L('searching for network'),connecting:L('connecting'),online:L('connected'),paused:L('paused: Wi-Fi busy')}[d.state]||d.state)}${d.ssid?' · '+esc(d.ssid):''}${d.error?' · '+esc(d.error):''}</p><label class="two"><span>${L`Periodic time sync`}</span><input type="checkbox" id="ntpPeriodic" ${d.ntp_enabled?'checked':''}></label><p class="small faint">${L`When the time is stale, the board connects about once an hour, gets NTP and turns Wi-Fi off. An attempt takes at most 45 seconds. Fresh time from the phone lets it skip turning on.`}</p><label class="two"><span>${L`Keep Wi-Fi connected`}</span><input type="checkbox" id="internetAlways" ${d.enabled?'checked':''}></label><p class="small faint">${L`The board stays on the saved network all the time and gets NTP time${heltec()?'':L('; the map fetches missing tiles and finds the position by IP')}. Uses noticeably more power. Unchecked, Wi-Fi turns on only to sync the time.`}</p><h3>${L`Saved networks`}</h3>${(d.saved||[]).map(n=>`<div class="two"><span>${esc(n.ssid)}</span><button class="btn" data-net-forget="${esc(n.ssid)}">${L`Delete`}</button></div>`).join('')}<form id="internetAdd"><label>SSID<input name="ssid" maxlength="32" required autocomplete="off"></label><label>${L`Password`}<input name="password" type="password" maxlength="63" autocomplete="new-password"></label><button class="btn" type="submit">${L`Save network`}</button></form></div>`}
async function internetDo(line){try{await command(line);await loadConnections()}catch(e){notify(e.message,'bad');$('connList')._h='';if(route==='connect')renderConnect()}} // a refused switch flips back
document.addEventListener('change',e=>{if(e.target.id==='ntpPeriodic')internetDo('internet ntp '+(e.target.checked?'on':'off'));if(e.target.id==='internetAlways')internetDo('internet '+(e.target.checked?'on':'off'))});
document.addEventListener('submit',async e=>{if(e.target.id!=='internetAdd')return;e.preventDefault();const f=e.target;await internetDo('internet save '+JSON.stringify({ssid:f.elements.ssid.value,password:f.elements.password.value}));f.reset()});
document.addEventListener('click',e=>{const b=e.target.closest('[data-net-forget]');if(b)internetDo('internet forget '+b.dataset.netForget)});
async function toggle(which){
 if(which==='wifi'){if(Date.now()-wifiArmed>5000){wifiArmed=Date.now();notify(L('Tap again: the page will lose connection; Wi-Fi can only be turned back on from the device'),'warn');return}
  try{await command('wifi');notify(L('Access point is turning off'),'warn');clearInterval(timer);stopRadar()}catch(e){notify(e.message,'bad')}return}
 try{const r=await command('ble');notify(/BLE on/.test(r)?L('Bluetooth on'):/restart/.test(r)?L('Bluetooth off. Restart the board to save battery'):L('Bluetooth off'),/restart/.test(r)?'warn':undefined);await refresh();await loadConnections()}catch(e){notify(e.message,'bad')}}

// Signal radar: Wi-Fi access points, Bluetooth devices and LoRa nodes heard directly.
function startRadar(){if(radarTimer)return;pollRadar();radarTimer=setInterval(pollRadar,700);requestAnimationFrame(animateScope)}
function stopRadar(){if(!radarTimer)return;clearInterval(radarTimer);radarTimer=null;radarData=null;radarAction({action:'close'})}
async function radarAction(body){try{return await request('/api/radar',body)}catch(e){if(body.action!=='close')notify(e.message.replace(/^ERR /,''),'warn')}}
async function pollRadar(){if(radarBusy||!auth)return;radarBusy=true;try{const r=await request('/api/radar?open=1');if(!Array.isArray(r?.targets))return; // not the radar's answer: keep the last one
 radarData=r;if(route==='homing'&&!radarData.tracking&&Date.now()-trackAt>2500)go('radar');else if(RADAR_PAGES.includes(route))render()}catch(e){notify(L`Radar: ${e.message}`,'bad')}finally{radarBusy=false}}
const level=r=>Math.min(1,Math.max(0,(r+100)/65));
const CARRIED=['phone','watch','audio','personal'];
function targetHue(t){return t.kind==='lora'?'#a78bfa':t.kind==='ble'?(CARRIED.includes(t.device)?'#f472b6':'#8d99a6'):t.open?'#e9b13b':'#4f9df7'}
const DEVICES={phone:L('Phone'),watch:L('Clock'),audio:L('Headphones'),personal:L('Phone/watch'),computer:L('Computer'),input:L('Keyboard/mouse'),sensor:L('Sensor'),tracker:L('Tracker'),findmy:L('Find My device'),printer:L('Printer')},VENDORS={76:'Apple',117:'Samsung',224:'Google',637:'Huawei',911:'Xiaomi',135:'Garmin',6:'Microsoft'};
const deviceText=t=>DEVICES[t.device]||L('BLE device');
function targetName(t){if(t.name)return t.name;if(t.kind==='ble')return deviceText(t)+(VENDORS[t.vendor]?' '+VENDORS[t.vendor]:'');return t.kind==='wifi'?L('Hidden network'):t.node}
function wifiState(d){return {portal:L('Wi-Fi networks are not scanned: this page\'s access point is using Wi-Fi. Bluetooth and LoRa work.'),busy:L('Wi-Fi busy with a test'),failed:L('Wi-Fi error')}[d.wifi]||(d.sweeps||d.wifi!=='ready'?'':L('Scanning Wi-Fi…'))}
function bleState(d){return {busy:L('Bluetooth busy with a test'),failed:L('Bluetooth error')}[d.ble]||''}
function scopeSelected(){const t=radarData?.targets||[];if(!t.length)return -1;if(scopeManual){const i=t.findIndex(x=>x.ref===scopeRef?.ref&&x.kind===scopeRef?.kind);if(i>=0)return i}scopeRef={ref:t[0].ref,kind:t[0].kind};return 0}
const RADAR_LEGEND=[['#4f9df7',L('Wi-Fi with password'),1],['#e9b13b',L('open Wi-Fi'),1],['#f472b6',L('phone, watch, headphones')],['#8d99a6',L('other BLE device')],['#a78bfa',L('LoRa node')]];
function renderScope(){setHtml($('radarLegend'),`${RADAR_LEGEND.filter(l=>!l[2]||!noWifi()).map(([c,n])=>`<span><i style="background:${c}"></i>${n}</span>`).join('')}<span>${L`Dots fade after the beam passes; BLE and LoRa fade if not heard for a while`}</span>`);
 const d=radarData;if(!d){$('radarCounts').textContent=L('Starting radar…');return}
 const t=d.targets,sel=scopeSelected(),count=k=>t.filter(x=>x.kind===k).length;$('radarCounts').textContent=`${noWifi()?'':`Wi-Fi ${count('wifi')} · `}BLE ${count('ble')} · LoRa ${count('lora')}`;document.querySelector('#p-radar [data-go="motion"]').hidden=noWifi();
 $('signalList').innerHTML=t.length?t.map((x,i)=>`<button class="sig${i===sel?' sel':''}" data-sig="${i}"><i style="background:${targetHue(x)}"></i><span>${esc(targetName(x))}</span><b>${x.rssi}</b></button>`).join(''):`<p class="muted small" style="padding:8px 4px">${L`No signals yet`}</p>`;
 let s=wifiState(d)||bleState(d);if(!s&&d.personal)s=plural(d.personal,'{n} phone/watch nearby','{n} phones/watches nearby');
 $('radarState').textContent=s;$('radarState').className='small '+((d.wifi==='ready'||noWifi())&&!bleState(d)?'muted':'warn');$('startHoming').disabled=sel<0}
function animateScope(){if(route!=='radar'||!radarTimer)return;drawScope();requestAnimationFrame(animateScope)}
function drawScope(){const c=$('scopeCanvas'),dpr=window.devicePixelRatio||1,size=c.clientWidth||300;if(c.width!==Math.round(size*dpr)){c.width=c.height=Math.round(size*dpr)}const x=c.getContext('2d');x.setTransform(dpr,0,0,dpr,0,0);
 const R=size/2-4,cx=size/2,cy=size/2,now=performance.now(),sweep=(now%3000)/3000*2*Math.PI;x.clearRect(0,0,size,size);
 x.fillStyle='#131a22';x.beginPath();x.arc(cx,cy,R,0,7);x.fill();x.lineWidth=1;for(let k=1;k<=4;k++){x.strokeStyle=k===4?'#2a3542':'#223040';x.beginPath();x.arc(cx,cy,R*k/4,0,7);x.stroke()}
 x.strokeStyle='#223040';x.beginPath();x.moveTo(cx-R,cy);x.lineTo(cx+R,cy);x.moveTo(cx,cy-R);x.lineTo(cx,cy+R);x.stroke();
 const g=x.createConicGradient?x.createConicGradient(sweep-Math.PI/2-.75,cx,cy):null;if(g){g.addColorStop(0,'rgba(31,194,174,0)');g.addColorStop(.119,'rgba(31,194,174,.45)');g.addColorStop(.12,'rgba(31,194,174,0)');x.fillStyle=g;x.beginPath();x.moveTo(cx,cy);x.arc(cx,cy,R,sweep-Math.PI/2-.75,sweep-Math.PI/2);x.fill()}
 x.strokeStyle='#1fc2ae';x.lineWidth=1.5;x.beginPath();x.moveTo(cx,cy);x.lineTo(cx+R*Math.sin(sweep),cy-R*Math.cos(sweep));x.stroke();
 const t=radarData?.targets||[],sel=scopeSelected();
 for(let i=t.length-1;i>=0;i--){const r=t[i],a=((r.ref>>>8)%360)*Math.PI/180,dist=R*(.1+.84*(1-level(r.rssi))),px=cx+dist*Math.sin(a),py=cy-dist*Math.cos(a),since=((sweep-a+4*Math.PI)%(2*Math.PI))/(2*Math.PI),faded=r.kind==='wifi'?0:Math.min(.5,r.age_ms/30000);
  x.globalAlpha=1-Math.min(.85,.15+.6*since+faded);x.fillStyle=targetHue(r);x.beginPath();x.arc(px,py,i===sel?5:3.5,0,7);x.fill();x.globalAlpha=1;
  if(i===sel){x.strokeStyle='#e4e9ee';x.lineWidth=1.5;x.beginPath();x.arc(px,py,9,0,7);x.stroke();x.strokeStyle='#1fc2ae';x.beginPath();x.arc(px,py,11,0,7);x.stroke()}}
 x.fillStyle='#e4e9ee';x.beginPath();x.arc(cx,cy,3,0,7);x.fill()}
function renderHoming(){const d=radarData,f=d?.focus;if(!f){$('homingView').innerHTML=`<p class="muted">${L`Waiting for bearing data…`}</p>`;return}
 const lora=f.kind==='lora',bt=f.kind==='ble',fresh=f.fresh,v=Number(f.fast),peak=Number(f.peak),hueC=targetHue(f),vendor=VENDORS[f.vendor];
 const detail=lora?L`LoRa · ${f.node} · direct packets only`:bt?L`Bluetooth · ${deviceText(f)}${vendor?' · '+vendor:''} · address changes over time`:L`Wi-Fi · channel ${f.channel}`;
 let trend;if(f.kind==='wifi'&&d.wifi!=='ready')trend=`<div class="small warn">${wifiState(d)}</div>`;else if(bt&&d.ble!=='ready')trend=`<div class="small warn">${bleState(d)}</div>`;else if(!fresh)trend=`<b class="warn">${f.samples>1?L('Lost'):L('No signal')}</b>`;
 else{const c=f.trend>0?'ok':f.trend<0?'bad':'muted';trend=`<span class="arrow ${c}">${f.trend>0?'▲':f.trend<0?'▼':'='}</span><div><b class="${c}">${f.trend>0?L('Warmer'):f.trend<0?L('Colder'):L('Steady')}</b><small>${L`keep moving`}</small></div>`}
 const lv=level(Math.round(v)),mc=!fresh?'var(--faint)':lv<.3?'var(--bad)':lv<.6?'var(--warn)':'var(--ok)',hist=f.history||[];
 const pts=hist.map((r,i)=>`${(i*300/119).toFixed(1)},${(80-72*level(r)).toFixed(1)}`).join(' '),grid=[-90,-70,-50].map(db=>`<line x1="0" x2="300" y1="${80-72*level(db)}" y2="${80-72*level(db)}" stroke="#223040" stroke-width="1"/>`).join('');
 const ageMs=f.sample_age_ms,ageText=f.samples?' · '+(ageMs<60000?L`${(ageMs/1000).toFixed(1)} s ago`:L`${ago(ageMs/1000)} ago`):'',ageC=lora?'muted':ageMs<500?'ok':ageMs<1500?'warn':'bad';
 $('homingView').innerHTML=`<div class="card ident"><span class="icbox" style="width:36px;height:36px;border-radius:8px;background:var(--bg);display:grid;place-items:center;font-size:20px;color:${hueC}">${ic(lora?'tower':bt?(CARRIED.includes(f.device)?'person':'ble'):'wifi')}</span><div class="who"><b>${esc(targetName(f))}</b><small class="muted">${esc(detail)}</small></div></div>
 <div class="homing"><div class="bigdbm" style="color:${fresh?'var(--ink)':'var(--faint)'}">${f.samples?Math.round(v):'--'}<small>dBm</small></div><div class="trend">${trend}</div></div>
 <div class="meter"><b style="width:${f.samples?Math.max(1,lv*100):0}%;background:${mc}"></b>${f.samples?`<i style="left:${level(peak)*100}%"></i>`:''}</div><div class="scale"><span>-100</span><span>${L`peak ${f.samples?Math.round(peak)+' dBm ('+(v-peak).toFixed(0)+')':'—'}`}</span><span>-35 dBm</span></div>
 <div class="graph"><svg viewBox="0 0 300 84" preserveAspectRatio="none">${grid}${hist.length>1?`<polyline points="${pts}" fill="none" stroke="#1fc2ae" stroke-width="1.6" vector-effect="non-scaling-stroke"/>`:`<text x="150" y="46" text-anchor="middle" font-size="11" fill="#56626e">${L`Waiting for samples`}</text>`}</svg></div>
 <p class="small" style="margin:8px 2px"><span class="muted">${lora?plural(f.samples,'{n} packet','{n} packets'):f.rate+(bt?L(' adverts/s'):L(' beacons/s'))}</span><span class="${ageC}">${ageText}</span></p>`;
 $('pingToggle').textContent=ping.on?L('Muted'):L('Sound in browser')}
// Browser ping, as on the M9: faster and higher as the signal strengthens; LoRa once per packet.
const ping={on:false,ctx:null,at:0,samples:0};
function beep(freq,ms){if(!ping.ctx)return;const o=ping.ctx.createOscillator(),g=ping.ctx.createGain();o.frequency.value=freq;g.gain.value=.08;o.connect(g).connect(ping.ctx.destination);o.start();o.stop(ping.ctx.currentTime+ms/1000)}
function pingTick(){const f=radarData?.focus;if(!ping.on||route!=='homing'||!f)return;const now=Date.now(),x=Math.min(1,Math.max(0,(Number(f.fast)+85)/55));
 if(!f.fresh){if(f.samples&&now-ping.at>=2000){ping.at=now;beep(300,30)}}else if(f.kind==='lora'){if(f.samples!==ping.samples){ping.samples=f.samples;beep(600+1000*x,60)}}else if(now-ping.at>=1200-1140*x*x){ping.at=now;beep(600+1000*x,40)}}
function renderMotion(){const d=radarData;if(!d){$('motionView').innerHTML=`<p class="muted">${L`Starting radar…`}</p>`;return}
 const c=d.csi,role=c.role,beacon=role==='beacon',sensor=role==='sensor',heard=c.heard,portal=sensor&&d.wifi==='portal';
 const blocked=d.wifi==='busy'?L('Wi-Fi busy with a test'):d.wifi==='failed'?L('Wi-Fi error'):portal?L('Turn off the access point'):'';
 let state,color;if(role==='off'){state=L('OFF');color='faint'}else if(blocked){state=L('NO WI-FI');color='warn'}else if(beacon){state=L('BEACON ON');color='acc'}else if(!heard){state=L('NO BEACON');color='warn'}else if(c.stale){state=L('CSI NOT CHANGING');color='warn'}else if(c.calibrating_ms!=null){state=L`CALIBRATING ${Math.ceil(c.calibrating_ms/1000)} s`;color='info'}else if(c.moving){state=L('MOTION');color='bad'}else{state=L('QUIET');color='ok'}
 const title=beacon?L('Beacon for another board'):sensor?L('Receiver'):L('CSI off'),sub=blocked||(beacon?L`${c.rate} frames/s on channel 1`:sensor?(heard?L`beacon ${c.rate} frames/s · ${c.rssi} dBm`:L('waiting for beacon: turn on “CSI beacon” on the other board')):L('Choose this board\'s role'));
 let body='';
 if(portal)body=`<p class="small muted" style="margin:6px 2px">${L`The receiver needs free Wi-Fi, but it is serving this page now. Turn off the access point and start the receiver on the device screen. The beacon works with the access point on.`}</p>`;
 else if(sensor){const th=Number(c.threshold),act=Number(c.activity),hist=(c.history||[]).map(Number),top=Math.max(th*2.5,...hist),scale=Math.max(th*2.5,act*1.1);
  const pts=hist.map((v,i)=>`${(i*300/119).toFixed(1)},${(80-72*v/top).toFixed(1)}`).join(' '),ty=80-72*th/top;
  body=`<div class="meter"><b style="width:${heard?Math.max(1,Math.min(100,act/scale*100)):0}%;background:var(--${c.moving?'bad':'ok'})"></b><i style="left:${th/scale*100}%"></i></div><div class="scale"><span>${L`activity ${act.toFixed(1)}`}</span><span class="${c.calibrated?'':'warn'}">${L`threshold ${th.toFixed(1)}${c.calibrated?'':L(' (default)')}`}</span></div>
  <div class="graph"><svg viewBox="0 0 300 84" preserveAspectRatio="none"><line x1="0" x2="300" y1="${ty}" y2="${ty}" stroke="#56626e" stroke-dasharray="3 3" vector-effect="non-scaling-stroke"/>${hist.length>1?`<polyline points="${pts}" fill="none" stroke="#1fc2ae" stroke-width="1.6" vector-effect="non-scaling-stroke"/>`:`<text x="150" y="46" text-anchor="middle" font-size="11" fill="#56626e">${L`Walk between the boards — a trace will appear`}</text>`}</svg></div><p class="small faint" style="margin:8px 2px">${L`Calibration: 10 s, nobody and nothing moving in the zone.`}</p>`}
 else if(beacon)body=`<p class="small muted" style="margin:6px 2px">${L`Place the boards 2–5 m apart; the receiver shows motion between them.`}</p>`;
 $('motionView').innerHTML=`<div class="card ident"><span style="width:36px;height:36px;border-radius:8px;background:var(--bg);display:grid;place-items:center;font-size:20px" class="${beacon?'acc':sensor?(heard?'ok':'warn'):'faint'}">${ic(beacon?'radio':'pulse')}</span><div class="who"><b>${title}</b><small class="${blocked?'warn':'muted'}">${esc(sub)}</small></div></div><div class="state ${color}">${state}</div>${body}`;
 for(const b of document.querySelectorAll('[data-csi]'))b.classList.toggle('soft',b.dataset.csi===role);$('csiCalibrate').hidden=!(sensor&&heard&&!portal)}

// Module health, as on the diagnostics page.
function keyName(k){return {0:'—',13:'OK',8:'DEL',32:L('space'),0x81:'MSG',0x82:'HOME',0x83:'MNU',0x84:'GPS',0x85:'MAP',0x86:'BACK',0x87:L('hold GPS'),0x88:'MIC',0x90:'CTRL',0xa3:L('hold OK'),0xb4:L('Left'),0xb5:L('Up'),0xb6:L('Down'),0xb7:L('Right')}[k]||(k>32&&k<127?`'${String.fromCharCode(k)}'`:'0x'+Number(k||0).toString(16))}
function renderModules(){const s=moduleStates(),names=['LoRa',L('Keyboard'),'SD','LittleFS','RTC','GPS / NMEA',L('Compass'),'IMU'];
 $('modList').innerHTML=names.map((n,i)=>{const off=gpsOff(i),na=absent(i)||(extGps()&&i===5&&!s[i]);const c=off?'faint':s[i]?'ok':na?'faint':'bad';return `<div class="mod"><i style="background:var(--${c==='faint'?'faint':c})"></i><span>${n}</span><small class="${c}">${off?L('Off'):s[i]?'OK':na?(i===5?L('external'):L('not built in')):L('none')}</small></div>`}).join('');
 const up=status.uptime||0,cells=[['RX',status.rx],['TX',status.tx],[L('Relayed'),status.relayed],[L('Rejected'),status.rejected],['RSSI',Math.round(status.rssi||0)+' dBm'],['SNR',Number(status.snr||0).toFixed(1)+' dB'],['RAM',Math.round((status.heap||0)/1024)+' K'],[L('Uptime'),`${up/3600|0}:${two((up/60|0)%60)}:${two(up%60)}`]];
 $('cells').innerHTML=cells.map(([a,b])=>`<div><small>${a}</small><b>${b??'—'}</b></div>`).join('');
 $('bootLine').textContent=L`Boot ${status.boot}`+(heltec()?'':L` · last key: ${keyName(status.last_key)}`)+(status.event?L` · event: ${eventLabel(status.event)}`:'');
 $('firmware').innerHTML=[[L('Firmware'),status.firmware],[L('Board'),boardName()],[L('Node'),status.node],[L('Protocol'),L('MeshCore · Public channel')],[L('Build'),String(status.build_sha256||'').slice(0,16)],[L('Free PSRAM'),Math.round((status.psram||0)/1024)+' K']].map(([a,b])=>`<div class="detail"><span>${a}</span><span class="${a===L('Build')?'mono':''}">${esc(b)}</span></div>`).join('');renderBattery();renderPackets()}

// Battery (src/apps/BatteryLog.cpp): the charge every 5 minutes for 48 hours and the use since the last charge.
// The line is measured; the list is an estimate (time on × a typical current), as on the M9's Battery screen.
let battLog=null,battAt=0,battHours=24;
const BATT_USE={cpu:[L('Processor'),'accent'],cpu_fast:[L('Processor at full speed'),'accent'],screen:[L('Screen'),'info'],gps:['GPS','warn'],ble:['Bluetooth','violet'],ble_link:[L('Bluetooth connection'),'violet'],wifi:['Wi-Fi','pink'],lora_rx:[L('LoRa receive'),'ok'],lora_tx:[L('LoRa transmit'),'ok'],other:[L('Other parts'),'faint']};
function spanText(s){s=s|0;return s<3600?L`${s/60|0} min`:L`${s/3600|0} h ${(s/60|0)%60} min`}
function renderBattery(){const el=$('battCard');if(!el)return;
 if(Date.now()-battAt>60000){battAt=Date.now();command('battery log').then(r=>{if(r&&r.mv){battLog=r;renderBattery()}}).catch(()=>{})}
 const b=battLog;if(!b){setHtml(el,`<p class="small faint">${esc(L('Loading…'))}</p>`);return}
 const mv=status.battery_mv||0,usb=status.usb_power,pc=batteryPercent(mv),d=b.drain;
 const rate=usb?L('Charging'):d==null?L('Drain: after an hour on battery'):d<=0.05?L('Drain: none measured'):L`Drain ${d.toFixed(1)} %/h · about ${Math.max(1,Math.round(pc/d))} h left`;
 const span=battHours*3600/b.period,n=b.mv.length,from=Math.max(0,n-span),X0=26,W=270,T=6,H=80,base=T+H;
 let path='',pen=false,bands='';
 for(let i=from;i<n;i++){const x=X0+(span-(n-i))*(W-1)/(span-1),f=b.flags[i],v=b.mv[i];
  if(f&1)bands+=`<rect x="${x.toFixed(1)}" y="${base+3}" width="${(W/span+.5).toFixed(1)}" height="3" fill="var(--ok)"/>`;else if(f&2)bands+=`<rect x="${x.toFixed(1)}" y="${base+3}" width="${(W/span+.5).toFixed(1)}" height="3" fill="var(--info)"/>`;
  if(!v){pen=false;continue}const y=base-H*batteryPercent(v)/100;path+=`${pen?'L':'M'}${x.toFixed(1)} ${y.toFixed(1)}`;pen=true}
 const grid=[0,50,100].map(p=>{const y=base-H*p/100;return `<line x1="${X0}" x2="${X0+W}" y1="${y}" y2="${y}" stroke="var(--grid)"/><text x="${X0-4}" y="${y+3}" text-anchor="end">${p}</text>`}).join('');
 const axis=`<text x="${X0}" y="104">-${battHours} h</text><text x="${X0+W/2}" y="104" text-anchor="middle">-${battHours/2} h</text><text x="${X0+W}" y="104" text-anchor="end">${esc(L('now'))}</text>`;
 const svg=`<svg viewBox="0 0 300 108" style="width:100%;font-size:9px;fill:var(--faint)" role="img" aria-label="${esc(L('Battery charge over time'))}">${grid}${bands}<path d="${path}" fill="none" stroke="var(--accent)" stroke-width="1.5"/>${n?'':`<text x="160" y="50" text-anchor="middle">${esc(L('Collecting: a point every 5 minutes'))}</text>`}${axis}</svg>`;
 const uses=b.use.filter(u=>u.mah>=0.05).sort((a,c)=>c.mah-a.mah),total=uses.reduce((a,u)=>a+u.mah,0);
 const rows=uses.map(u=>{const[name,c]=BATT_USE[u.id]||[u.id,'faint'],share=total?u.mah/total:0;return `<div class="brow"><span><i style="background:var(--${c})"></i>${esc(name)}</span><span class="bbar"><b style="width:${Math.max(3,share*100)}%;background:var(--${c})"></b></span><span style="text-align:right">${Math.round(share*100)}%</span><span class="faint small" style="text-align:right">${spanText(u.s)}<br>~${u.ma} mA</span></div>`}).join('');
 setHtml(el,`<div class="bhead"><b>${mv?pc+'%':'—'}</b><span class="dim small">${esc(rate)}</span></div>${svg}<div class="chips" style="margin:6px 0"><button data-batth="24" class="${battHours===24?'on':''}">${esc(L('24 hours'))}</button><button data-batth="48" class="${battHours===48?'on':''}">${esc(L('48 hours'))}</button></div><div class="bhead small"><span class="dim">${esc(L('Use since last charge · estimated'))}</span><span class="faint">${spanText(b.since)}</span></div>${rows||`<p class="small faint">${esc(usb?L('On USB power: nothing used'):L('Nothing counted yet'))}</p>`}`)}
// Packet log (src/mesh/PacketLog.h): the last packets heard and sent, newest first; refreshed every 5 s while shown.
let pktLog=null,pktAt=0;
// What a packet's payload says where it can be read (PacketLog.cpp json): an advert's node type, key and position,
// a trace's route with the SNR at each hop, a direct packet's destination and sender hashes.
const pktNode=k=>({chat:L('Chat node'),repeater:L('Repeater'),room:L('Room server'),sensor:L('Sensor')})[k]||'';
function pktDecoded(x){
 if(x.type==='ADVERT'&&x.key)return[pktNode(x.node_type),L`key ${x.key}…`,x.lat!=null?`${(+x.lat).toFixed(5)}, ${(+x.lon).toFixed(5)}`:L('no position')].filter(Boolean).join(' · ');
 if(x.type==='TRACE'&&x.trace_route!=null){const hops=x.trace_route.match(/../g)||[],snr=x.hop_snr||[];return L('route')+' '+hops.map((h,i)=>`${h} ${snr[i]!=null?snr[i]+' dB':'–'}`).join(' › ')}
 if(x.to_hash)return L`from ${x.from_hash} to ${x.to_hash}`;
 return ''}
function renderPackets(){const el=$('pktCard');if(!el)return;
 if(Date.now()-pktAt>5000){pktAt=Date.now();command('packets 30').then(r=>{if(r&&Array.isArray(r.packets)){pktLog=r;renderPackets()}}).catch(()=>{})}
 const p=pktLog;if(!p){setHtml(el,`<p class="small faint">${esc(L('Loading…'))}</p>`);return}
 if(!p.packets.length){setHtml(el,`<p class="small faint">${esc(L('No packets yet'))}</p>`);return}
 const ageText=ms=>{const s=ms/1000|0;return s<60?L`${s} s`:s<3600?L`${s/60|0} min`:L`${s/3600|0} h`};
 setHtml(el,`<div class="bhead small"><span class="dim">${esc(plural(p.total,'{n} packet since start','{n} packets since start'))}</span></div>`+p.packets.map(x=>`<div class="brow" style="grid-template-columns:44px 26px 58px 40px minmax(0,1fr)"><span class="faint small">${ageText(x.age_ms)}</span><b class="${x.dir==='tx'?'warn':'ok'}">${x.dir.toUpperCase()}</b><span>${esc(x.type)}</span><span class="dim">${x.route==='flood'?'F'+x.hops:'D'}${x.scoped?'*':''}</span><span>${esc(x.who||'')}${x.to_us?` <small class="faint">${esc(L('(to me)'))}</small>`:''}<br><small class="faint">${x.path?L`via ${x.path.match(new RegExp(`.{1,${(x.hash_size||1)*2}}`,'g')).join(' ')}`:''}${x.snr!=null?` · SNR ${x.snr} · RSSI ${x.rssi}`:''} · ${x.len} B</small>${pktDecoded(x)?`<br><small class="dim">${esc(pktDecoded(x))}</small>`:''}</span></div>`).join(''))}
document.addEventListener('click',e=>{const t=e.target.closest('[data-batth]');if(t){battHours=+t.dataset.batth;renderBattery()}});

