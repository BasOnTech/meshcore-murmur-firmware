// Nodes: the favourites (a star, as the MeshCore app's) first, then most recently heard; the search keeps the names
// that hold what was typed, in either case. Then the node card with its actions.
const favStar=p=>p.favourite?`<span class="star" title="${L('Favourite')}">★</span>`:'';
function sortedPeers(){return [...peers].sort((a,b)=>!!a.favourite!==!!b.favourite?(a.favourite?-1:1):a.heard!==b.heard?(a.heard?-1:1):a.heard?a.age_seconds-b.age_seconds:0)}
// This node's contact as the MeshCore app's QR code (docs.meshcore.io/qr_codes, channels::contactLink on the device):
// scanning it in the app's "Add contact" adds this node.
const contactLink=()=>status.public_key?`meshcore://contact/add?name=${encodeURIComponent(config.name||'')}&public_key=${status.public_key}&type=1`:'';
function renderMyQr(){const box=$('myQr');if(box.hidden)return;const link=contactLink();
 box.innerHTML=link?`<div class="card pad"><div class="qrbox">${qrSvg(link)}</div><p class="small muted" style="margin:0 0 8px">${L`Scan it in the MeshCore app (Add contact) to add this node`}</p><p class="mono" style="margin:0 0 8px">${esc(link)}</p><button class="btn save" style="margin:0" data-copy="${esc(link)}">${L`Copy link`}</button></div>`:`<div class="card pad muted">${L`No node key yet`}</div>`}
function renderNodes(){const q=($('nodeSearch')?.value||'').trim().toLowerCase(),list=sortedPeers().filter(p=>!q||String(p.name).toLowerCase().includes(q));renderMyQr();
 if(q&&!list.length){$('nodeList').innerHTML=`<div class="empty">${L`${ic('mesh')}No node names match`}</div>`;return}
 $('nodeList').innerHTML=list.length?list.map(p=>{const a=age(p),d=distance(p);let detail=typeText(p.type)+' · '+pathText(p);if(p.heard)detail+=` · ${Math.round(p.rssi)} dBm`;detail+=d?' · '+d:p.position?' · GPS':'';
  return `<button class="row" data-go="node/${p.id}">${avatar(p.id,p.name,p.type)}<span class="main"><b>${esc(p.name)}${favStar(p)}</b><small class="${p.type===1?'':typeClass(p.type)}">${esc(detail)}</small></span><span class="side"><span class="${p.heard&&a<1800?'ok':''}">${p.heard?ago(a):L('saved')}</span>${p.heard?bars(snrLevel(p.snr)):''}</span></button>`}).join(''):`<div class="empty">${L`${ic('mesh')}No nodes found yet`}<small>${L`“Advertise node” will send your advert`}</small></div>`}
// Repeaters and rooms of the mesh: login, status, CLI and route trace ("remote" USB commands); answers are polled while awaited.
// A login sent from the card (remoteAsk): a room that lets us in to read only, or a server heard lately that does not
// answer (a wrong or missing password gets no answer; the board guesses: no_answer), asks for the password again.
let remoteInfo=null,remoteTimer=0,remoteAsk='';
async function loadRemote(){try{const r=await command('remote');remoteInfo=typeof r==='object'&&r.sessions?r:null}catch(e){} // older firmware answers with its command list
 if(route==='chat'){renderChat();return}
 if(route!=='node')return;renderNode();clearTimeout(remoteTimer);
 const asked=remoteAsk&&remoteInfo?.sessions?.find(s=>s.id===remoteAsk);if(asked&&asked.login!=='waiting'){remoteAsk='';const why=asked.read_only?L('Read only: the room password lets you post'):{password:L('No answer: probably needs a password'),wrong_password:L('No answer: probably a wrong password')}[asked.no_answer];if(why&&asked.id===param){notify(why,'warn');$('remotePass')?.focus()}}
 const waiting=remoteInfo&&(remoteInfo.sessions.some(s=>[s.login,s.status_state,s.command_state].includes('waiting'))||remoteInfo.trace?.state==='waiting');if(waiting)remoteTimer=setTimeout(loadRemote,2000)}
function remoteCard(p){const server=p.type===2||p.type===3,hops=p.path_length===255?0:p.path_length&63;if(!server&&!hops)return'';
 const s=remoteInfo?.sessions?.find(x=>x.id===p.id),tr=remoteInfo?.trace?.id===p.id?remoteInfo.trace:null,st={waiting:L('waiting for reply…'),refused:L('denied'),silent:L('no reply')};
 let h='<div class="card" style="margin-top:12px;padding:6px 12px 10px">';
 if(server){const login=!s||s.login==='idle'?L`login failed${s?.saved?L(' · password saved'):''}`:s.login==='done'?(s.admin?L('login: admin'):s.read_only?L('read only: enter the room password to post'):L('logged in')):s.login==='silent'?{password:L('no reply: probably needs a password'),wrong_password:L('no reply: probably a wrong password'),unreachable:L('no reply: out of reach, or a password is needed')}[s.no_answer]||st.silent:st[s.login];
  h+=`<div class="detail"><span>${p.type===3?L('Room'):L('Repeater')}</span><span>${login}</span></div><div class="inv"><input id="remotePass" type="password" maxlength="15" placeholder="${L('Password: empty — saved one or guest')}" autocomplete="off"><button class="btn" data-node="login">${L`Log in`}</button><button class="btn" data-node="status">${L`Status`}</button></div>`;
  const v=s?.status;if(v)h+=[[L('Battery'),L`${(v.battery_mv/1000).toFixed(2)} V`+(v.battery_percent==null?'':` · ~${v.battery_percent}%`)],[L('Uptime'),v.uptime<3600?L`${Math.round(v.uptime/60)} min`:L`${(v.uptime/3600).toFixed(1)} h`],[L('RX / TX'),v.received+' / '+v.sent],[L('Noise · RSSI · SNR'),`${v.noise} · ${v.rssi} dBm · ${v.snr.toFixed(1)}`],...(p.type===3?[[L('Posts'),v.posts]]:[])].map(([a,b])=>`<div class="detail"><span>${a}</span><span>${b}</span></div>`).join('');
  if(s&&st[s.status_state])h+=`<div class="small muted">${L`Status: ${st[s.status_state]}`}</div>`;
  if(s?.admin&&s.login==='done')h+=`<div class="inv"><input id="remoteCmd" maxlength="151" placeholder="${L('Command: ver, get name, neighbors…')}" autocomplete="off" autocapitalize="off" spellcheck="false"><button class="btn" data-node="cli">${L`Send`}</button></div>`;
  if(s&&st[s.command_state])h+=`<div class="small muted">${L`Command: ${st[s.command_state]}`}</div>`;
  if(s?.replies?.length)h+=s.replies.map(r=>`<div class="mono" style="font-size:13px;white-space:pre-wrap">${esc(r)}</div>`).join('');
  if(p.type===3)h+=`<div class="small muted" style="margin-top:6px">${L`Room posts arrive in its chat after login.`}</div>`}
 if(server&&p.type===2||hops){h+=`<div class="inv"><b>${L`Route trace`}</b><button class="btn" data-node="trace">${tr?L('Retry'):L('Check')}</button></div>`;
  if(tr)h+=`<div class="small">${tr.state==='done'?tr.hops.map(x=>`${x.hash} <b>${x.snr.toFixed(1)}</b>`).join(' › ')+` ${L`› you`} <b>${tr.snr.toFixed(1)}</b> ${L`dB (SNR on each hop)`}`:st[tr.state]||''}</div>`}
 return h+'</div>'}
// Airtime of the last hour (src/mesh/Airtime.h): our transmissions against the EU sub-band's duty cycle, and the
// packets heard. Worked out from packet lengths, not measured on the air.
function renderAir(){const el=$('airBox');if(!el||status.airtime_tx_percent==null){if(el)el.hidden=true;return}el.hidden=false;
 const tx=status.airtime_tx_percent,rx=status.airtime_rx_percent,lim=status.airtime_limit_percent,f=v=>v<1?v.toFixed(2):v.toFixed(1),tone=lim&&tx>=lim?'bad':lim&&tx>=lim*.8?'warn':'ok',w=lim?Math.min(100,tx/lim*100):0;
 setHtml(el,`<div class="bhead"><b>${L`Airtime, last hour`}</b><span class="${tone}">TX ${f(tx)} %${lim?` / ${f(lim)} %`:''}</span></div>${lim?`<div class="bbar" style="height:8px;margin:6px 0"><b style="width:${Math.max(1,w)}%;background:var(--${tone})"></b></div>`:''}<p class="small faint" style="margin:4px 0 0">${lim?L`Our transmissions against the EU duty cycle of this sub-band (${f(lim)} %).`:L`No EU duty-cycle limit applies to this frequency.`} ${L`Packets heard: RX ${f(rx)} % of the hour.`}</p>`)}
// Blocked nodes (src/mesh/Blocklist.h): the device drops what they send. A key covers direct messages, room posts
// and adverts; channel posts carry only a name, so a channel sender is blocked by its name.
let blocked=null;
async function loadBlocked(){try{const r=await command('block');blocked=r&&Array.isArray(r.blocked)?r:{blocked:[]}}catch{blocked={blocked:[]}}if(route==='node')renderNode();else if(route==='msg')renderMsg();else if(route==='settings')renderBlocked()}
function blockIndex(key,name){return blocked?blocked.blocked.findIndex(b=>key?b.key===String(key).toUpperCase():!b.key&&b.name===name):-1}
async function blockToggle(key,name){const i=blockIndex(key,name);try{await command(i>=0?'block remove '+i:'block add '+JSON.stringify(key?{key,name}:{name}));notify(i>=0?L`Unblocked: ${name}`:L`Blocked: ${name}`,i>=0?'ok':'warn')}catch(e){notify(e.message,'bad')}await loadBlocked()}
function renderBlocked(){const el=$('blockedList');if(!el)return;if(blocked===null){loadBlocked();return}
 const b=blocked.blocked;setHtml(el,b.length?b.map((x,i)=>`<div class="detail" style="align-items:center"><span>${esc(x.name||x.key.slice(0,8))}<br><small class="faint">${x.key?L('node: messages and adverts'):L('name: channel posts')}</small></span><button class="btn" data-unblock="${i}">${L('Unblock')}</button></div>`).join(''):`<p class="small faint" style="margin:10px 0">${L('Nobody is blocked. Block a node from its card, a channel sender from the message.')}</p>`)}
document.addEventListener('click',e=>{const u=e.target.closest('[data-unblock]'),n=e.target.closest('[data-blockname]');
 if(u){const x=blocked?.blocked[+u.dataset.unblock];if(x)blockToggle(x.key,x.name)}
 if(n)blockToggle(null,n.dataset.blockname)});
function renderNode(){const p=peer(param);if(!p){$('nodeCard').innerHTML=`<div class="empty">${L`${ic('mesh')}Node deleted`}</div>`;return}
 const keep={pass:$('remotePass')?.value,cmd:$('remoteCmd')?.value,focus:document.activeElement?.id}; // a refresh keeps what is being typed
 const d=distance(p),rows=[[L('Last heard'),p.heard?(age(p)<60?L('now'):L`${ago(age(p))} ago`):L('not heard since start')],[L('Signal'),p.heard?`${Math.round(p.rssi)} dBm · SNR ${Number(p.snr).toFixed(1)}`:'—'],[L('Route'),pathText(p)+(p.path_length===255?' · flood':'')],[L('Position'),d||(p.position?`${p.latitude.toFixed(5)}, ${p.longitude.toFixed(5)}`:L('not sent'))],['ID',p.id]];
 const acts=[];if(p.type===1||p.type===3)acts.push(['write',p.type===3?L('Room'):L('Message'),'primary']);if(p.position)acts.push(['map',L('On map'),'']);if(p.favourite!==undefined)acts.push(['fav',p.favourite?L('Remove favourite'):L('Add to favourites'),'']);if(p.path_length!==255)acts.push(['reset',L('Reset path'),'']);if(blocked===null)loadBlocked();if(p.public_key)acts.push(['block',blockIndex(p.public_key)>=0?L('Unblock'):L('Block'),'']);acts.push(['forget',deleteArmed===p.id?L('Delete?'):L('Delete'),'danger'+(deleteArmed===p.id?' armed':'')]);
 $('nodeCard').innerHTML=`<div class="head">${avatar(p.id,p.name,p.type,52)}<div><span class="big">${esc(p.name)}${favStar(p)}</span><span class="${typeClass(p.type)} small">${typeText(p.type)}</span></div></div><div class="card" style="padding:0 12px">${rows.map(([a,b])=>`<div class="detail"><span>${a}</span><span>${esc(b)}</span></div>`).join('')}<div class="detail"><span>${L`Public key`}</span><span class="mono">${esc(p.public_key)}</span></div></div><div class="card" style="padding:4px 0;margin-top:10px">${p.type===1||p.type===3?alertRow(p.id):''}${telemetryRow(p)}</div>${remoteCard(p)}<div class="btns" style="margin-top:12px">${acts.map(([a,t,c])=>`<button class="btn ${c}" data-node="${a}">${t}</button>`).join('')}</div>`;
 if($('remotePass')&&keep.pass)$('remotePass').value=keep.pass;if($('remoteCmd')&&keep.cmd)$('remoteCmd').value=keep.cmd;if(keep.focus&&$(keep.focus))$(keep.focus).focus()}
// What a contact may request of this node's telemetry (USB "telemetry"; off by default). The bits are MeshCore's:
// 1 battery, 2 position, 4 sensors; nothing goes out without the battery bit.
const TELEMETRY=[[0,'none'],[1,'battery'],[3,'battery,position'],[5,'battery,sensors'],[7,'all']];
function telemetryRow(p){const v=p.telemetry&1?p.telemetry:0,names={0:L('Off'),1:L('Battery'),3:L('Battery and position'),5:L('Battery and sensors'),7:L('Battery, position and sensors')};
 return `<div class="set"><span class="name">${L('Telemetry')}<small>${L('What this contact may request; position at your precision')}</small></span><select id="telemetrySel" data-telemetry="${esc(p.id)}">${TELEMETRY.map(([b])=>`<option value="${b}"${b===v?' selected':''}>${names[b]}</option>`).join('')}${names[v]?'':`<option value="${v}" selected>${L('Custom')}</option>`}</select></div>`}
document.addEventListener('change',async e=>{const s=e.target.closest('[data-telemetry]');if(!s)return;const t=TELEMETRY.find(([b])=>b===+s.value);if(!t)return;
 try{await command(`telemetry ${s.dataset.telemetry} ${t[1]}`);notify(+s.value?L('Telemetry shared with this contact'):L('Telemetry off for this contact'),'ok')}catch(e){notify(e.message,'bad')}await refresh()});
async function nodeAction(a){const p=peer(param);if(!p)return;if(a!=='forget')deleteArmed='';
 if(a==='write'){go('chat/'+encodeURIComponent(p.id));return}
 if(a==='map'){mapState={...mapState,lat:p.latitude,lon:p.longitude,center:true,follow:false};go('map');return}
 if(a==='reset'){await run('resetpath '+p.id,L('Path reset: the next message goes flood'));return}
 if(a==='block'){await blockToggle(p.public_key,p.name);return}
 if(a==='fav'){await run(`favourite ${p.id} ${p.favourite?'off':'on'}`,p.favourite?L('No longer a favourite'):L('Favourite: listed first'));return}
 if(['login','status','cli','trace'].includes(a)){const arg=a==='login'?$('remotePass').value:a==='cli'?$('remoteCmd').value.trim():'';if(a==='cli'&&!arg){notify(L('Enter a command, e.g. ver'),'warn');return}
  try{await command(`remote ${a} ${p.id}${arg?' '+arg:''}`);if(a==='login'){$('remotePass').value='';remoteAsk=p.id}if(a==='cli')$('remoteCmd').value='';notify({login:L('Login sent'),status:L('Status requested'),cli:L('Command sent'),trace:L('Trace sent')}[a])}catch(e){notify(e.message,'bad')}loadRemote();return}
 if(deleteArmed!==p.id){deleteArmed=p.id;notify(L('Tap again to delete the contact'),'warn');renderNode();return}
 deleteArmed='';try{await command('forget '+p.id);notify(L('Contact deleted; a new advert will bring it back'),'ok');await refresh();go('nodes')}catch(e){notify(e.message.includes('busy')?L('Radio busy, try again'):L('Cannot delete while sending'),'bad')}}

