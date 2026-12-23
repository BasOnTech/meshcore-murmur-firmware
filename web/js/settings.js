// Screen languages of the firmware (src/i18n/I18n.h).
const SCREEN_LANGS=[['en','English']];
function langName(){const l=SCREEN_LANGS.find(x=>x[0]===config.lang);return l?l[1]:'English'}
// Settings: the M9 settings list and its two editors.
function renderSettings(){
 const items=[['radio','radio','acc',L('Radio'),L`${Number(config.frequency).toFixed(3)} MHz · SF${config.sf} · ${config.power} dBm`],['device','screen','info',L('Screen and device'),`${heltec()?L('Contrast'):L('Brightness')} ${config.brightness} · ${langName()}`],
  ...config.apps===undefined?[]:[['apps','cards','violet',L('Apps on screen'),(()=>{const a=appsAll(appsParse(config.apps));return L`${a.filter(x=>x.shown).length} of ${a.length} in the device menu`})()]],
  ['nav','compass','warn',L('GPS and compass'),`GPS ${config.gps?L('on'):L('off')} · ${navInfo.calibrated?L('compass calibrated'):navInfo.available?L('compass not calibrated'):L('no compass')}`],['alerts','bell','warn',L('Notifications'),L`Direct: ${ALERT_MODES[alerts.dm].toLowerCase()} · Public: ${ALERT_MODES[alerts.pub].toLowerCase()}`],['connect','wifi','info',L('Connections'),`${noWifi()?'':`Wi-Fi ${status.wifi?L('on'):L('off')} · `}BLE ${status.ble?L('on'):L('off')}`],
  ['modules','pulse','ok',L('Module status'),L`RX ${status.rx} · TX ${status.tx} · ${status.relayed} relayed`],['help','help','muted',L('Keys and hints'),L('What each key does')],['library','pin','ok',L('Saved maps'),mapInfo.name?`${mapInfo.name} · ${plural(mapInfo.tiles,'{n} tile','{n} tiles')}`:L('No maps')],['role','tower','violet',L('Operating mode'),status.role==='repeater'?L('MeshCore repeater'):status.role==='room'?L('MeshCore room'):L('Normal: chats, maps, radar')],['backup','down','info',L('Backup'),L('Save settings to a file or restore them')]];
 const off=status.power_on!==undefined;$('powerOff').hidden=$('powerOffHint').hidden=!off;if(off)$('powerOffHint').textContent=powerOnText();
 if(areaCardFocus())return; // the area list is open: redrawn later
 $('settingsList').innerHTML=storageCard()+areaCard()+items.map(([go,i,c,n,d])=>`<button class="row" data-go="${go}"><span class="icbox" style="width:34px;height:34px;border-radius:8px;background:var(--card);display:grid;place-items:center;font-size:18px;flex:none">${ic(i,c)}</span><span class="main"><b>${n}</b><small>${esc(d)}</small></span><span class="go">${ic('next')}</span></button>`).join('')}
// Apps of the device's screen menu (firmware "apps" setting, src/core/Apps.cpp): IDs separated by spaces, "-" before one
// hides it; "{NAME id id}" is a folder ("_" for the spaces of its name, "games" the games folder in the interface
// language), "-{NAME ...}" hides the folder with its apps. Settings stay at the top level and shown.
const APP_NAMES={chats:['chat',L('Chats')],map:['pin',L('Map')],nodes:['mesh',L('Nodes')],nav:['compass',L('Navigation')],connect:['wifi',L('Connectivity')],radar:['radar',L('Radar')],spectrum:['radar',L('Spectrum')],health:['pulse',L('Modules')],battery:['battery',L('Battery')],help:['help',L('Keys & help')],about:['info',L('About')],settings:['gear',L('Settings')],solitaire:['cards',L('Solitaire')],chess:['chess',L('Chess')],checkers:['checkers',L('Checkers')],sea:['ship',L('Sea battle')],pet:['paw',L('Pet')],dice:['dice',L('Dice')],quick:['send',L('Quick Send')],people:['tally',L('Quick counter')],wardrive:['tower',L('Wardrive')],gps:['compass','GPS'],wifi:['wifi','Wi-Fi'],ble:['ble','Bluetooth']};
let appsDraft=[],appsEdit=-1,appsArmed=-1;
const isFolder=x=>x.folder!==undefined,APPS_BYTES=240; // the firmware keeps 255 bytes; "set {JSON}" over Bluetooth takes 255 in all
function appsParse(t){const out=[];let open=null;
 for(let x of String(t||'').split(/[ ,]+/).filter(Boolean)){const off=x.startsWith('-');if(off)x=x.slice(1);const close=x.endsWith('}');if(close)x=x.slice(0,-1);
  if(x.startsWith('{')){open={folder:x.slice(1),on:!off,apps:[]};out.push(open);if(close)open=null;continue}
  if(x){const a={id:x,on:!off||x==='settings'};if(open&&x!=='settings')open.apps.push(a);else out.push(a)}
  if(close)open=null}
 const s=out.findIndex(x=>x.id==='settings');if(s>=0&&s<out.length-1)out.push(...out.splice(s,1)); // Settings: always the menu's last item (src/core/Apps.cpp)
 return out}
const appsText=a=>a.map(x=>isFolder(x)?`${x.on?'':'-'}{${x.folder}${x.apps.map(p=>' '+(p.on?'':'-')+p.id).join('')}}`:(x.on?'':'-')+x.id).join(' ');
const appsAll=a=>a.flatMap(x=>isFolder(x)?x.apps.map(p=>({...p,shown:p.on&&x.on})):[{...x,shown:x.on}]);
const folderName=n=>n==='games'?L('Games'):String(n).replace(/_/g,' ');
// Firmware 0.33.0 brought the folders (its "apps" always names the games folder unless removed).
const appsFolders=()=>String(config.apps||'').includes('{')||(String(status.version||'').split('.').map(Number).reduce((v,x,i)=>v+(x||0)*[1e6,1e3,1][i],0)>=33000);
// A folder name as the firmware takes it: up to 23 bytes, "_" for spaces, no braces or commas, not starting with "-".
function folderCheck(raw,except){const n=String(raw||'').trim().replace(/\s+/g,'_');
 if(!n)return [null,L('Enter a folder name')];if(/[{},]/.test(n)||n.startsWith('-'))return [null,L('The name cannot contain { } , or start with a minus')];
 if(bytes(n)>23)return [null,L('Name: 23 bytes at most')];if(appsDraft.some((x,k)=>isFolder(x)&&k!==except&&x.folder===n))return [null,L('This folder already exists')];return [n,'']}
// Moves: an app steps over its neighbours; at a folder it goes into it (out of it at the folder's edge); settings step over folders.
function appsMove(i,j,step){const d=appsDraft;
 if(j<0){const x=d[i],k=i+step;if(k<0||k>=d.length)return;const y=d[k];if(x.id==='settings'||y.id==='settings')return; // Settings stays last
  if(!isFolder(x)&&isFolder(y)&&x.id!=='settings'){d.splice(i,1);if(step<0)y.apps.push(x);else y.apps.unshift(x);return}
  [d[i],d[k]]=[d[k],d[i]];return}
 const f=d[i].apps,k=j+step;if(k>=0&&k<f.length){[f[j],f[k]]=[f[k],f[j]];return}
 const [x]=f.splice(j,1);d.splice(step<0?i:i+1,0,x)}
function appsMoveTo(i,j,to){const d=appsDraft,x=j<0?d[i]:d[i].apps[j];if(to===(j<0?-1:i))return;
 if(to<0){d[i].apps.splice(j,1);d.splice(i+1,0,x);return}
 const target=d[to];if(j<0)d.splice(i,1);else d[i].apps.splice(j,1);target.apps.push(x)}
function renderApps(){const text=appsText(appsDraft),changed=text!==config.apps,can=appsFolders(),folders=appsDraft.filter(isFolder),last=appsDraft.length-1,big=bytes(text)>APPS_BYTES;
 const mv=(i,j,step,ok)=>`<button type="button" class="btn mv" data-mv="${i}:${j}" data-step="${step}" aria-label="${step<0?L('Up'):L('Down')}"${ok?'':' disabled'}>${ic(step<0?'up':'down')}</button>`;
 const app=(a,i,j)=>{const [icon,name]=APP_NAMES[a.id]||['help',a.id],fixed=a.id==='settings',f=j>=0?appsDraft[i]:null;
  const where=can&&!fixed&&folders.length?`<select class="appdir" data-appdir="${i}:${j}" aria-label="${L`${name}: folder`}"><option value="-1">${L('No folder')}</option>${appsDraft.map((x,k)=>isFolder(x)?`<option value="${k}"${f&&k===i?' selected':''}>${esc(folderName(x.folder))}</option>`:'').join('')}</select>`:'';
  return `<div class="set app${a.on&&(!f||f.on)?'':' off'}${f?' infolder':''}"><span style="width:30px;display:grid;place-items:center;font-size:18px;flex:none">${ic(icon,a.on?'acc':'faint')}</span><span class="name">${name}<small>${fixed?L('Always in menu'):!a.on?L('Hidden'):f&&!f.on?L('Hidden with its folder'):L('In menu')}</small>${where}</span>${fixed?'':mv(i,j,-1,j>=0||i>0)+mv(i,j,1,j>=0||i<last-(appsDraft[last]?.id==='settings'?1:0))}<button type="button" class="sw${a.on?' on':''}" data-app="${i}:${j}" role="switch" aria-checked="${a.on}" aria-label="${L`${name}: in menu`}"${fixed?' disabled':''}></button></div>`};
 const folder=(f,i)=>{const name=folderName(f.folder),edit=appsEdit===i;
  return `<div class="set app folder${f.on?'':' off'}"><span style="width:30px;display:grid;place-items:center;font-size:18px;flex:none">${ic('folder',f.on?'violet':'faint')}</span><span class="name">${edit?`<input id="appsRename" value="${esc(name)}" maxlength="23" aria-label="${L('Folder name')}" autocomplete="off">`:esc(name)}<small>${edit?`<button type="button" class="lnk" data-fsave="${i}">${L('Save')}</button><button type="button" class="lnk" data-fcancel="1">${L('Cancel')}</button>`:`${plural(f.apps.length,'{n} app','{n} apps')}${f.on?'':' · '+L('hidden')} <button type="button" class="lnk" data-fren="${i}">${L('Rename')}</button><button type="button" class="lnk danger${appsArmed===i?' armed':''}" data-fdel="${i}">${appsArmed===i?L('Really delete?'):L('Delete')}</button>`}</small></span>${mv(i,-1,-1,i>0)}${mv(i,-1,1,i<last)}<button type="button" class="sw${f.on?' on':''}" data-fsw="${i}" role="switch" aria-checked="${f.on}" aria-label="${L`Folder “${esc(name)}”: in menu`}"></button></div>`};
 let h=appsDraft.map((x,i)=>isFolder(x)?folder(x,i)+x.apps.map((a,j)=>app(a,i,j)).join(''):app(x,i,-1)).join('');
 if(can)h+=folders.length<6?`<div class="appsnew"><input id="appsNewName" maxlength="23" placeholder="${L('New folder name')}" autocomplete="off"><button type="button" class="btn" data-fnew="1">${ic('folder')}${L('Create folder')}</button></div>`:`<p class="small faint" style="margin:8px 12px">${L('There are already six folders — the firmware keeps no more.')}</p>`;
 if(big)h+=`<p class="small bad" style="margin:8px 12px">${L`The list is longer than ${APPS_BYTES} bytes: shorten the folder names.`}</p>`;
 const keep=document.activeElement?.id;$('appsList').innerHTML=h;if(keep==='appsRename'||keep==='appsNewName')$(keep)?.focus();
 $('appsNote').textContent=L`${heltec()?L('Order of pages after the home screen: a short button press cycles through them in this order. '):L('Order of the device main menu tiles, left to right and top to bottom. ')}A hidden app stays in the firmware: a new message or chess challenge will still open its screen. Settings cannot be hidden and always comes last.${serverRole()?L(' In repeater or room mode the screen shows only some apps.'):''}`+(can?' '+(heltec()?L('A folder is a separate page in the same row: holding the button enters it, a click pages through its apps. A hidden folder hides everything in it.'):L('A folder is a menu tile that opens and shows its apps. A hidden folder hides everything in it.')):'');
 const b=$('appsSave');b.disabled=!changed||big;b.className='btn save'+(changed&&!big?' primary':'');b.textContent=changed?L('Save'):L('No changes')}
async function saveApps(text){try{await request('/api/config',{apps:text});notify(L('Device menu updated'),'ok');config=await request('/api/config');appsDraft=appsParse(config.apps);appsEdit=appsArmed=-1;renderApps()}catch(e){notify(e.message.replace(/^ERR /,''),'bad')}}
function appsClick(e){const t=e.target.closest('[data-mv],[data-app],[data-fsw],[data-fren],[data-fdel],[data-fsave],[data-fcancel],[data-fnew]');if(!t||t.disabled)return;const d=t.dataset,ij=v=>v.split(':').map(Number);
 if(!d.fdel)appsArmed=-1;
 if(d.mv){const [i,j]=ij(d.mv);appsMove(i,j,+d.step)}
 else if(d.app){const [i,j]=ij(d.app),a=j<0?appsDraft[i]:appsDraft[i].apps[j];a.on=!a.on}
 else if(d.fsw){const f=appsDraft[+d.fsw];f.on=!f.on}
 else if(d.fren){appsEdit=+d.fren;renderApps();const f=$('appsRename');f.focus();f.select();return}
 else if(d.fcancel)appsEdit=-1;
 else if(d.fsave){const i=+d.fsave,f=appsDraft[i],v=$('appsRename').value;if(f.folder==='games'&&v.trim()===folderName('games')){appsEdit=-1;renderApps();return}const [n,err]=folderCheck(v,i);if(!n){notify(err,'warn');return}f.folder=n;appsEdit=-1}
 else if(d.fdel){const i=+d.fdel;if(appsArmed!==i){appsArmed=i;renderApps();setTimeout(()=>{if(appsArmed===i){appsArmed=-1;if(route==='apps')renderApps()}},4000);return}appsArmed=-1;appsEdit=-1;const [f]=appsDraft.splice(i,1);appsDraft.splice(i,0,...f.apps)}
 else if(d.fnew){const [n,err]=folderCheck($('appsNewName').value,-1);if(!n){notify(err,'warn');$('appsNewName').focus();return}appsDraft.push({folder:n,on:true,apps:[]});appsEdit=-1;notify(L`Folder “${folderName(n)}” created: move apps into it`,'muted')}
 renderApps()}
// Power off (firmware 0.8.0+): deep sleep or System OFF; status.power_on tells what turns the board on again.
function powerOnText(){const b=status.power_button;return status.power_on==='button'?L`Power on: hold ${L`button ${b}`} for about a second or press RESET.`:L('Power on: RESET button or power switch.')}
// Two presses, as the device screens confirm erasing: the first arms the button for 5 s.
async function powerOffDevice(){const b=$('powerOff');if(!powerOffDevice.armed){powerOffDevice.armed=true;b.textContent=L('Tap again — the device will turn off');b.className='btn primary';setTimeout(()=>{powerOffDevice.armed=false;b.textContent=L('Turn off device');b.className='btn'},5000);return}
 powerOffDevice.armed=false;b.disabled=true;try{await command('poweroff');notify(L`The device is turning off. ${powerOnText()}`,'ok')}catch(e){notify(e.message,'bad')}finally{setTimeout(()=>{b.disabled=false;b.textContent=L('Turn off device');b.className='btn'},5000)}}
// Backup (docs/backup.md): one JSON file of the settings, the node key, channels, contacts, Quick Send, counters and
// character sheets, read with the ordinary commands. Restore writes back only what is ticked, the node key last (a restart).
let backupFile=null,backupBusy=false;
const BK_SKIP=['radio_prev','radio_trial','russian','key'],BK_RADIO=['frequency','bandwidth','sf','cr'],BK_BOARD=['power','brightness','key_light','apps','gps','battery_volts'];
const bkJson=r=>{if(typeof r!=='string')return r;const a=[r.indexOf('{'),r.indexOf('[')].filter(i=>i>=0);return JSON.parse(r.slice(Math.min(...a)))};
async function bkCommand(line){const r=await command(line);if(typeof r==='string'&&r.startsWith('Commands:'))throw Error(L('Requires firmware 0.30.0 or newer'));return r}
const bkErr=e=>String(e.message||e).replace(/^ERR /,'');
// Text pieces of "dice sheet put K/N": 180 bytes each, a piece does not end with a space (a command line loses it).
function sheetPieces(text){const enc=new TextEncoder(),pieces=[];let cur='';for(const ch of text){if(enc.encode(cur+ch).length>180){const sp=cur.match(/ +$/)?.[0]||'';if(sp.length<cur.length){pieces.push(cur.slice(0,cur.length-sp.length));cur=sp}else{pieces.push(cur);cur=''}}cur+=ch}if(cur)pieces.push(cur);return pieces}
function bkLabels(){const l={apps:L('Apps on screen')};for(const p of ['radio','device'])for(const f of fields(p))if(f&&f.k)l[f.k]=f.n;return l}
const bkValue=v=>v===true?L('on'):v===false?L('off'):v===''||v==null?'—':String(v);
function renderBackup(){
 const key=!noWifi()&&!status.wifi;
 $('bkSave').innerHTML=`<p class="small muted" style="margin:0 0 8px">${L('A JSON file: settings, channels with keys, contacts, renamed chats, Quick Send templates, counters and character sheets. Messages, maps, the wardrive log, the pet and chess are not included.')}</p>
  <label class="small" style="display:flex;align-items:center;gap:8px;margin:0 0 6px"><input type="checkbox" id="bkKey" checked style="width:20px;flex:none">${L('Node key: the restored board stays the same node for contacts')}</label>
  <p class="small ${key?'warn':'faint'}" style="margin:0 0 8px">${key?L('The node key is only given out via the device\'s access point, the app or USB: over a home network the backup is saved without it.'):L('Keep the file like a password: its keys can be used to read your direct messages and private channels.')}</p>
  <div class="btns"><button class="btn primary" id="bkDo">${L('Save backup')}</button></div><p class="small muted" id="bkTask"></p>`;
 $('bkDo').onclick=backupSave;renderBackupFile()}
async function backupSave(){
 if(backupBusy)return;backupBusy=true;const task=t=>{const e=$('bkTask');if(e)e.textContent=t},normal=!serverRole();$('bkDo').disabled=true;
 try{
  const b={format:'murmur-backup',version:1,created:new Date().toISOString(),firmware:status.version,board:status.board,board_name:boardName(),role:status.role,node:{id:status.node,name:config.name,public_key:status.public_key}};
  task(L('Settings…'));const c=await request('/api/config');b.settings={};for(const k in c)if(!BK_SKIP.includes(k))b.settings[k]=c[k];
  if($('bkKey').checked){task(L('Node key…'));try{b.identity={private_key:bkJson(await bkCommand('identity')).private_key}}catch(e){b.identity_error=bkErr(e)}}
  if(normal){task(L('Channels…'));b.channels=bkJson(await command('channels')).channels.map(x=>({id:x.id,name:x.name,kind:x.kind,link:x.link,region:x.region,policy:x.policy}));
   task(L('Contacts…'));b.contacts=bkJson(await command('nodes')).filter(p=>p.public_key&&p.type).map(p=>({key:p.public_key,name:p.name,type:p.type,...p.position?{lat:p.latitude,lon:p.longitude}:{},...p.telemetry?{telemetry:p.telemetry}:{},...p.favourite?{favourite:true}:{}}))}
  task(L('Renamed chats…'));try{const a=bkJson(await command('alias')).aliases;if(a.length)b.aliases=a.map(x=>({id:x.id,name:x.name}))}catch(e){} // firmware before renaming: none
  if(status.quick_send){task(L('Quick Send…'));const q=bkJson(await command('quick'));b.quick={to:q.to,gps:q.gps,presets:q.presets}}
  if(status.people_counter){task(L('Counters…'));const p=bkJson(await command('people'));b.counters={current:p.current,counters:p.counters,settings:{ble:p.ble,...p.wifi_supported?{wifi:p.wifi}:{},personal_only:p.personal_only,window:p.window,rssi:p.rssi}}}
  if(hasModule('dice')){const d=diceJson(await command('dice')),now=d.character;b.sheets=[];
   try{for(let i=0;i<d.characters.length;i++){task(L`Character sheets: ${i+1} of ${d.characters.length}`);await command('dice char use '+i);b.sheets.push({name:d.characters[i],general:!i,text:diceJson(await command('dice sheet export')).text})}}
   finally{await command('dice char use '+now).catch(()=>{})}}
  const now=new Date(),stamp=[now.getFullYear(),two(now.getMonth()+1),two(now.getDate()),two(now.getHours()),two(now.getMinutes())].join('-'),file=`murmur-backup-${String(config.name||status.node||'').replace(/[^\p{L}\p{N}_-]+/gu,'_')}-${stamp}.json`;
  download(JSON.stringify(b,null,1),file,'application/json');
  task(b.identity_error?L`Backup saved without the node key: ${b.identity_error}`:L`Backup saved: ${file}`);notify(L('Backup saved'),b.identity_error?'warn':'ok')
 }catch(e){task(bkErr(e));notify(bkErr(e),'bad')}finally{backupBusy=false;const x=$('bkDo');if(x)x.disabled=false}}
async function backupOpen(input){
 const f=input.files&&input.files[0];if(!f)return;
 try{const b=JSON.parse(await f.text());if(!['murmur-backup','meshmesh-backup'].includes(b.format)||!b.settings)throw Error(L('This is not a Murmur backup'));
  const normal=!serverRole(),cur={chans:[],nodes:[],quick:null,people:null,dice:null,aliases:null};
  if(normal){cur.chans=bkJson(await command('channels')).channels;cur.nodes=bkJson(await command('nodes'))}
  if(status.quick_send&&b.quick)cur.quick=bkJson(await command('quick'));
  if(status.people_counter&&b.counters)cur.people=bkJson(await command('people'));
  if(hasModule('dice')&&b.sheets)cur.dice=diceJson(await command('dice'));
  if(b.aliases)try{cur.aliases=bkJson(await command('alias')).aliases}catch(e){} // firmware before renaming: nothing to restore them to
  config=await request('/api/config');backupFile={b,cur,name:f.name};renderBackupFile()}
 catch(e){backupFile=null;notify(e instanceof SyntaxError?L('This is not a Murmur backup'):bkErr(e),'bad');renderBackupFile()}}
function renderBackupFile(){
 const box=$('bkRestore');if(!backupFile){box.innerHTML=`<p class="small muted" style="margin:0 0 8px">${L('Choose a backup file: you will see what changes before anything is written.')}</p><input type="file" id="bkFile" accept=".json,application/json">`;$('bkFile').onchange=e=>backupOpen(e.target);return}
 const {b,cur}=backupFile,labels=bkLabels(),other=b.board&&b.board!==status.board,normal=!serverRole(),rows=[];
 const sect=(k,title,detail,on=true,extra='')=>rows.push(`<div style="padding:10px 0;border-top:1px solid var(--line)"><label style="display:flex;align-items:center;gap:8px;margin:0"><input type="checkbox" data-bk="${k}"${on?' checked':''} style="width:20px;flex:none"><b>${title}</b></label><p class="small muted" style="margin:4px 0 0 28px">${detail}</p>${extra}</div>`);
 const diff=Object.keys(b.settings).filter(k=>k in config&&!BK_SKIP.includes(k)&&JSON.stringify(b.settings[k])!==JSON.stringify(config[k])),unknown=Object.keys(b.settings).filter(k=>!(k in config)&&!BK_SKIP.includes(k));
 if(diff.length)sect('settings',L('Settings'),L`Will change: ${diff.length}`,true,`<div style="margin:6px 0 0 28px">${diff.map(k=>`<label class="small" style="display:flex;align-items:center;gap:8px;margin:4px 0"><input type="checkbox" data-bkset="${esc(k)}"${other&&BK_BOARD.includes(k)?'':' checked'} style="width:18px;flex:none"><span>${esc(labels[k]||k)}: ${esc(bkValue(config[k]))} → <b>${esc(bkValue(b.settings[k]))}</b></span></label>`).join('')}${other?`<p class="small warn" style="margin:4px 0">${L`Backup from another board (${b.board_name||b.board}): power, brightness, menu and GPS are not selected.`}</p>`:''}${diff.some(k=>BK_RADIO.includes(k))?`<p class="small warn" style="margin:4px 0">${L('The radio profile will change: nodes on the previous profile will no longer be heard.')}</p>`:''}${unknown.length?`<p class="small faint" style="margin:4px 0">${L`Not supported by this firmware: ${unknown.join(', ')}`}</p>`:''}</div>`);
 const ids=new Set(cur.chans.map(c=>c.id)),chans=(b.channels||[]).filter(c=>c.kind!=='public'&&c.link),newCh=chans.filter(c=>!ids.has(c.id));
 const curCh=new Map(cur.chans.map(c=>[c.id,c])),chDiff=(b.channels||[]).filter(c=>{const o=curCh.get(c.kind==='public'?'ALL':c.id);return o&&(o.region!==c.region||JSON.stringify(o.policy)!==JSON.stringify(c.policy))});
 if(b.channels&&normal&&(newCh.length||chDiff.length))sect('channels',L('Channels'),newCh.length?L`New: ${newCh.map(c=>c.name).join(', ')}; the others get region and notifications from the backup`:L`Region and notifications from the backup: ${chDiff.map(c=>c.name).join(', ')}`);
 const keys=new Set(cur.nodes.map(p=>p.public_key)),contacts=(b.contacts||[]).filter(p=>!keys.has(p.key)&&p.key!==status.public_key);
 if(b.contacts&&normal&&contacts.length)sect('contacts',L('Contacts'),L`New: ${contacts.length}. Paths to them will be found again: the first message goes through the whole network.`);
 const curAl=new Map((cur.aliases||[]).map(a=>[a.id,a.name])),aliases=cur.aliases?(b.aliases||[]).filter(a=>curAl.get(a.id)!==a.name):[];
 if(aliases.length)sect('aliases',L('Renamed chats'),L`Names of your own, on this board only: ${aliases.map(a=>esc(a.name)).join(', ')}`);
 if(b.quick&&cur.quick){const n=b.quick.presets.filter((t,i)=>t!==cur.quick.presets[i]).length;if(n||b.quick.to!==cur.quick.to||b.quick.gps!==cur.quick.gps)sect('quick',L('Quick Send'),L`Templates changing: ${n}; recipient ${b.quick.to}`)}
 const tally=x=>JSON.stringify([x.current,x.counters.map(c=>[c.name,c.value,c.color])]);
 if(b.counters&&cur.people&&tally(b.counters)!==tally(cur.people))sect('counters',L('Quick counter'),b.counters.counters.map(c=>`${esc(c.name||L('Counter'))}: ${c.value}`).join(' · '));
 const have=new Set(cur.dice?cur.dice.characters:[]),sheets=(b.sheets||[]).filter(s=>!s.general&&!have.has(s.name));
 if(cur.dice&&sheets.length)sect('sheets',L('Character sheets'),L`Will be added: ${sheets.map(s=>s.name).join(', ')}`);
 const bkPub=String(b.identity&&b.identity.public_key||b.node&&b.node.public_key||''); // files before 0.30.1 repeat the public key in identity
 if(b.identity&&b.identity.private_key&&bkPub!==status.public_key)sect('identity',L('Node key'),L`Node ${bkPub.slice(0,8)||'?'}… instead of ${String(status.public_key||'').slice(0,8)}…: contacts will recognise this board as the previous node. The board will restart. Do not run two boards with the same key.`,true);
 const note=b.identity_error?`<p class="small warn">${L`No node key in the backup: ${b.identity_error}`}</p>`:'';
 box.innerHTML=`<p class="small muted" style="margin:0 0 8px">${esc(backupFile.name)} · ${esc(b.node?.name||'')} · ${esc(b.board_name||b.board||'')} · ${esc(String(b.created||'').slice(0,16).replace('T',' '))}</p>${note}${rows.length?rows.join('')+`<div class="btns"><button class="btn primary" id="bkApply">${L('Restore selected')}</button><button class="btn" id="bkCancel">${L('Another file')}</button></div>`:`<p class="small ok">${L('Everything in the backup is already on the device.')}</p><div class="btns"><button class="btn" id="bkCancel">${L('Another file')}</button></div>`}<div id="bkLog" class="small" style="margin-top:8px"></div>`;
 $('bkCancel').onclick=()=>{backupFile=null;renderBackupFile()};if($('bkApply'))$('bkApply').onclick=()=>backupRestore({chans,contacts,sheets,aliases})}
async function backupRestore(todo){
 const {b,cur}=backupFile,on=k=>$('bkRestore').querySelector(`[data-bk="${k}"]`)?.checked,log=[],labels=bkLabels();
 if(backupBusy||![...$('bkRestore').querySelectorAll('[data-bk]')].some(e=>e.checked))return;
 if(!confirm(L('Write the selected items from the backup to the device?')))return;
 backupBusy=true;$('bkApply').disabled=$('bkCancel').disabled=true;let restart=false;
 const say=(ok,text)=>{log.push(`<div class="${ok?'ok':'bad'}">${ok?'✓':'✕'} ${esc(text)}</div>`);$('bkLog').innerHTML=log.join('')};
 try{
  if(on('settings')){const keys=[...$('bkRestore').querySelectorAll('[data-bkset]:checked')].map(e=>e.dataset.bkset),radio=keys.filter(k=>BK_RADIO.includes(k)),batches=[];let set={},done=0,failed=[];
   if(keys.includes('area')&&b.settings.area)batches.push({area:b.settings.area}); // first: the radio profile must fit it
   if(radio.length)batches.push(Object.fromEntries(BK_RADIO.map(k=>[k,keys.includes(k)?b.settings[k]:config[k]])));
   for(const k of keys.filter(k=>!BK_RADIO.includes(k)&&k!=='area')){const next={...set,[k]:b.settings[k]};if(Object.keys(set).length&&bytes('set '+JSON.stringify(next))>200){batches.push(set);set={[k]:b.settings[k]}}else set=next}
   if(Object.keys(set).length)batches.push(set);
   for(const s of batches){const ks=Object.keys(s),radioSet=ks.length===4&&BK_RADIO.every(k=>k in s);
    try{await command('set '+JSON.stringify(s));done+=radioSet?radio.length:ks.length}
    catch(e){if(radioSet){failed.push(L('Radio profile')+': '+bkErr(e));continue}for(const k of ks)try{await command('set '+JSON.stringify({[k]:s[k]}));done++}catch(e2){failed.push((labels[k]||k)+': '+bkErr(e2))}}}
   say(!failed.length,L`Settings: ${done} of ${keys.length}`);for(const f of failed)say(false,f)}
  if(on('channels')){const have=new Map(cur.chans.map(c=>[c.id,c]));let added=0,failed=0;
   for(const c of (b.channels||[])){let id=c.kind==='public'?'ALL':c.id;
    try{if(c.kind!=='public'){if(!c.link)continue;const r=await command('channel do '+JSON.stringify({action:'add',link:c.link}));if(/added/.test(r))added++;id=String(r).trim().split(' ').pop()}
     const old=have.get(id)||have.get(c.id);if(c.region!==undefined&&(!old||old.region!==c.region))await command('channel do '+JSON.stringify({action:'region',channel:id,region:c.region}));
     if(c.policy&&(!old||JSON.stringify(old.policy)!==JSON.stringify(c.policy)))await command('channel do '+JSON.stringify({action:'policy',channel:id,...c.policy}))}
    catch(e){failed++;say(false,`${c.name}: ${bkErr(e)}`)}}
   say(!failed,L`Channels: ${added} added`);chans=null}
  if(on('contacts')){let n=0;for(const p of todo.contacts)try{await bkCommand('contact add '+JSON.stringify({key:p.key,name:p.name,type:p.type,...p.lat!==undefined?{lat:p.lat,lon:p.lon}:{},...p.telemetry?{telemetry:p.telemetry}:{},...p.favourite?{favourite:true}:{}}));n++}catch(e){say(false,`${p.name}: ${bkErr(e)}`)}
   say(n===todo.contacts.length,L`Contacts: ${n} of ${todo.contacts.length}`)}
  if(on('aliases')){let n=0;for(const a of todo.aliases)try{await command('alias set '+JSON.stringify({id:a.id,name:a.name}));n++}catch(e){say(false,`${a.name}: ${bkErr(e)}`)}
   say(n===todo.aliases.length,L`Renamed chats: ${n} of ${todo.aliases.length}`)}
  if(on('quick')){const q=b.quick,failed=[];
   for(let i=0;i<q.presets.length;i++)if(q.presets[i]!==cur.quick.presets[i])try{await command('quick do '+JSON.stringify({action:'set',index:i,text:q.presets[i]}))}catch(e){failed.push(bkErr(e))}
   if(q.gps!==cur.quick.gps)try{await command('quick do '+JSON.stringify({action:'gps',enabled:q.gps}))}catch(e){failed.push(bkErr(e))}
   if(q.to!==cur.quick.to)try{await command('quick do '+JSON.stringify({action:'target',to:q.to}))}catch(e){failed.push(L`Recipient ${q.to}: ${bkErr(e)}`)}
   say(!failed.length,L('Quick Send'));for(const f of failed)say(false,f)}
  if(on('counters')){const c=b.counters,act=a=>command('people do '+JSON.stringify(a));let failed=[];
   try{let have=cur.people.counters.length;
    for(let i=0;i<c.counters.length;i++){const x=c.counters[i],old=i<have?cur.people.counters[i]:{name:x.name,value:0,color:-1};if(i>=have){await act({action:'add',name:x.name});have++}else if(old.name!==x.name)await act({action:'rename',index:i,name:x.name});if(old.color!==x.color)await act({action:'color',index:i,color:x.color});if(old.value!==x.value)await act({action:'set',index:i,value:x.value})}
    for(let i=have-1;i>=c.counters.length;i--)await act({action:'delete',index:i});
    if(c.current<c.counters.length&&(c.current!==cur.people.current||have>cur.people.counters.length))await act({action:'select',index:c.current})}catch(e){failed.push(bkErr(e))}
   if(c.settings&&Object.keys(c.settings).some(k=>c.settings[k]!==cur.people[k]))try{await act({action:'settings',...c.settings})}catch(e){failed.push(bkErr(e))}
   say(!failed.length,L('Quick counter'));for(const f of failed)say(false,f)}
  if(on('sheets')){const now=cur.dice.character;let n=0;
   for(const s of todo.sheets)try{const pieces=sheetPieces(s.text);for(let k=0;k<pieces.length;k++)await command(`dice sheet put ${k+1}/${pieces.length} ${pieces[k]}`);n++}catch(e){say(false,`${s.name}: ${bkErr(e)}`)}
   await command('dice char use '+now).catch(()=>{});say(n===todo.sheets.length,L`Character sheets: ${n} of ${todo.sheets.length}`)}
  if(on('identity'))try{const r=await bkCommand('identity set '+b.identity.private_key);restart=/restarting/.test(r);say(true,restart?L('Node key written; the board is restarting. Reconnect to it: the Wi-Fi access point will have a new password.'):L('Node key is already the same'))}catch(e){say(false,L('Node key')+': '+bkErr(e))}
  notify(L('Restore finished'),'ok');
 }finally{backupBusy=false;const a=$('bkApply'),x=$('bkCancel');if(a)a.disabled=true;if(x)x.disabled=false}
 if(!restart){try{config=await request('/api/config')}catch{}refresh()}}
function utcOptions(){const o=[];for(let m=-720;m<=840;m+=15){const a=Math.abs(m);o.push([m,(m<0?'−':'+')+two(a/60|0)+':'+two(a%60)])}return o}
function dayOptions(){const o=[];for(let m=0;m<1440;m+=30)o.push([m,hourText(m/60|0,m%60)]);return o}
// Regional presets (radio presets, src/mesh/RadioPresets.h): Custom first, then those this board's radio takes. A
// preset fills in the radio values; changing one so that it no longer fits turns the choice into Custom ('').
let radioPresets=null,radioPresetsAsked=false;
const PRESET_KEYS=['frequency','bandwidth','sf','cr','path_hash','region'];
// A preset with a region (Netherlands: nl) is current only with it: otherwise the list shows Custom, so choosing the
// preset is a change that fills the region (a select does not report choosing the option it already shows).
const presetFits=(p,c)=>!!p&&Math.abs(c.frequency-p.frequency)<.0005&&c.bandwidth===p.bandwidth&&c.sf===p.sf&&c.cr===p.cr&&(!p.path_hash||c.path_hash===p.path_hash)&&(!p.region||c.region===undefined||c.region===p.region);
function presetMatch(c){const l=radioPresets||[],hint=l.find(p=>p.name===c.preset);if(c.preset==='')return'';
 return(presetFits(hint,c)?hint:l.find(p=>p.path_hash===c.path_hash&&presetFits(p,c))||l.find(p=>presetFits(p,c)))?.name||''}
async function loadRadioPresets(){if(radioPresetsAsked)return;radioPresetsAsked=true;
 try{radioPresets=bkJson(await command('radio presets')).presets||[];if(route==='radio')buildEditor('radio')}catch{radioPresets=[]}}
function radioPresetSync(k){
 if(k==='area'){const others=fields('radio').some(f=>f.k!=='area'&&!same(f.k,draft[f.k],config[f.k]));
  if(others||!draft.area){notify(L('Save or cancel the other changes first'),'warn');draft.area=config.area;$('set-area').value=JSON.stringify(config.area);editorState('radio');return}
  areaChoose(draft.area).then(()=>{if(route==='radio')buildEditor('radio')});return}
 const sel=$('set-preset');if(!sel)return;
 if(k==='preset'){const p=radioPresets.find(x=>x.name===draft.preset);if(!p){$('set-frequency')?.focus();return}
  for(const f of PRESET_KEYS){if(p[f]===undefined||!(f in draft))continue;draft[f]=f==='frequency'?Math.round(p[f]*1000)/1000:p[f];const el=$('set-'+f);if(el)el.value=el.tagName==='SELECT'?JSON.stringify(draft[f]):f==='frequency'?draft[f].toFixed(3):draft[f]}return}
 if(PRESET_KEYS.includes(k)&&draft.preset&&!presetFits(radioPresets.find(x=>x.name===draft.preset),draft)){draft.preset='';sel.value=JSON.stringify('')}}
// Time zones (core/TimeZone.h) as the board lists them ("timezone list"); loaded once for the Screen settings.
let timeZoneList=null,timeZonesAsked=false;
async function loadTimeZones(page){if(timeZonesAsked)return;timeZonesAsked=true;try{timeZoneList=bkJson(await command('timezone list'))}catch{timeZoneList=[]}if(route===page)buildEditor(page)}
const offsetText=m=>(m<0?'−':'+')+two(Math.abs(m)/60|0)+':'+two(Math.abs(m)%60);
function fields(page){const h=heltec();return page==='radio'?[
 ...config.area===undefined||!radioAreaList?.length?[]:[{k:'area',n:L('Radio area'),h:L('The country where this device is used: it sends only on its frequencies. Saved at once; a new area may move the radio to its preset'),t:'sel',o:[...config.area===''?[['',L('Not chosen')]]:[],...RADIO_AREAS().map(([k,n,d])=>[k,`${n} — ${d}`])]}],
 ...radioPresets?.length?[{k:'preset',n:L('Preset'),h:L('MeshCore regional settings. Custom: type your own values below'),t:'sel',o:[['',L('Custom')],...radioPresets.map(p=>[p.name,p.name])]}]:[],
 {k:'frequency',n:L('Frequency, MHz'),h:L('1 kHz step; must match on all nodes'),t:'num',min:150,max:960,step:.001},
 {k:'bandwidth',n:L('Bandwidth'),h:L('62.5 / 125 / 250 / 500 kHz'),t:'sel',o:[[62.5,L('62.5 kHz')],[125,L('125 kHz')],[250,L('250 kHz')],[500,L('500 kHz')]]},
 {k:'sf',n:L('Spreading factor'),h:L('Higher SF — longer range, but slower'),t:'sel',o:[7,8,9,10,11,12].map(v=>[v,'SF'+v])},
 {k:'cr',n:L('Coding rate'),h:L('Code redundancy 4/5 … 4/8'),t:'sel',o:[5,6,7,8].map(v=>[v,'4/'+v])},
 {k:'power',n:L('TX power, dBm'),h:L`Chip setting, 0–${status.max_power||22} dBm`,t:'num',min:0,max:status.max_power||22,step:1},
 {k:'relay',n:L('Relaying'),h:L('Relay other nodes\' MeshCore packets'),t:'sw'},
 {k:'hops',n:L('Relay hop limit'),h:L('When relaying: forward another node\'s packet only if it has passed fewer repeaters. 0 — do not forward. Does not affect your own messages'),t:'num',min:0,max:7,step:1},
 ...config.path_hash===undefined?[]:[{k:'path_hash',n:L('Path hash size'),h:L('Bytes per hop in our flood packets; 2–3 confuse nodes less often in a large network, but older MeshCore firmware does not relay such packets'),t:'sel',o:[[1,L('1 byte')],[2,L('2 bytes')],[3,L('3 bytes')]]}],
 ...config.region===undefined?[]:[{k:'region',n:L('Region'),h:L('Region of our flood packets: repeaters with regions relay them only within it. Empty — no region; a channel can have its own'),t:'text',max:30,list:'regionNames',ph:L('none')}]]:[
 {k:'name',n:L('Name'),h:L('1–24 bytes of UTF-8'),t:'text'},
 {k:'lang',n:L('Screen language'),h:status.langs?L('Device menu language; other languages — firmware with that language from the website'):L('Device menu language'),t:'sel',o:status.langs?SCREEN_LANGS.filter(x=>status.langs.split(' ').includes(x[0])):SCREEN_LANGS},
 {k:'brightness',n:h?L('Contrast'):L('Brightness'),h:'10–255',t:'range',min:10,max:255,step:1},
 ...config.theme===undefined?[]:[{k:'theme',n:L('Screen theme'),h:L('Colours of the board screen'),t:'sel',o:[['midnight',L('Midnight: dark')],['daylight',L('Daylight: light')],['sunlight',L('Sunlight: light, high contrast')],['contrast',L('High contrast: dark')],['night',L('Night red: red on black')],['green',L('Night green: green on black')],['dos',L('Retro DOS: 16 colours')]]}],
 ...config.key_light===undefined?[]:[{k:'key_light',n:L('Keyboard light, %'),h:L('Keys light when pressed, for 10 s; 0 = off'),t:'range',min:0,max:100,step:10}],
 ...h?[]:[{k:'sound',n:L('Sounds'),h:L('Sound for messages and confirmations'),t:'sw'},
 ...config.quiet===undefined?[]:[{k:'quiet',n:L('Quiet hours'),h:L('No sounds in these hours, even with sounds on'),t:'sw'},
 {k:'quiet_from',n:L('Quiet from'),h:L('Local time'),t:'sel',o:dayOptions()},{k:'quiet_until',n:L('Quiet until'),h:L('Local time; may pass midnight'),t:'sel',o:dayOptions()}],{k:'auto_lock',n:L('Auto-lock, s'),h:L('0 = off, 30–600 s'),t:'num',min:0,max:600,step:30}],
 ...config.notify_wake===undefined?[]:[
 {k:'notify_led',n:L('LED on message'),h:status.notification_led===false?L('This board has no software-controlled LED'):L('Incoming message indication mode'),t:'sel',o:[[0,L('Off')],[1,L('All messages')],[2,L('Mentions only')]]},
 {k:'notify_wake',n:L('Turn on screen'),h:L('Incoming messages; independent of LED and pop-up'),t:'sel',o:[[0,L('Never')],[1,L('All messages')],[2,L('Mentions only')]]},
 {k:'notify_popup',n:L('Pop-up on the board screen'),h:L('Show an incoming message over the current screen'),t:'sel',o:[[0,L('Off')],[1,L('All messages')],[2,L('Mentions only')]]},
 {k:'notify_failed',n:L('Send problem alert'),h:L('Transmitter error or no ACK for a direct message'),t:'sw'},
 {k:'notify_words',n:L('Board keywords'),h:L('Count as mentions; comma-separated, up to 96 bytes of UTF-8'),t:'text',max:96}],
 {k:'dim_after',n:L('Screen off, s'),h:L('0 = off, 10–600 s'),t:'num',min:0,max:600,step:10},
 ...config.double_back===undefined?[]:[{k:'double_back',n:L('Double click — back'),h:L('As in stock MeshCore; a single click acts 0.4 s later'),t:'sw'}],
 ...h||config.lock_details===undefined?[]:[{k:'lock_details',n:L('Lock screen'),h:L('Chess opponent and move, message sender'),t:'sel',o:[[true,L('Detailed')],[false,L('Hidden')]]}],
 ...h||config.merge_messages===undefined?[]:[{k:'merge_messages',n:L('Merge messages of same sender'),h:L('On the board screen: a sender\'s messages in a row share one header'),t:'sw'}],
 ...absent(5)?[]:[{k:'gps',n:extGps()?L('External GPS'):L('GPS receiver'),h:L('Receiver power'),t:'sw'}],
 ...config.pos_advert===undefined?[]:[{k:'pos_advert',n:L('Position in adverts'),h:L('Off: only Send position tells others where you are'),t:'sw'},
 {k:'pos_precision',n:L('Position precision'),h:L('Grid for every position sent: adverts, quick send, wardrive pings'),t:'sel',o:[['exact',L('Exact')],['100m',config.units==='imperial'?L('About 330 ft'):L('About 100 m')],['1km',config.units==='imperial'?L('About 0.6 mi'):L('About 1 km')],['5km',config.units==='imperial'?L('About 3 mi'):L('About 5 km')]]}],
 ...config.time_zone===undefined||!timeZoneList?.length?[]:[{k:'time_zone',n:L('Time zone'),h:L('The clock follows the zone\'s summer time; Fixed keeps the UTC offset below all year'),t:'sel',o:timeZoneList.map(z=>[z.code,z.code?`${z.name} (UTC${offsetText(z.now)})`:L('Fixed UTC offset')])}],
 ...config.time_format===undefined?[]:[{k:'time_format',n:L('Time format'),h:L('21:05 or 9:05 PM, on the board and this page'),t:'sel',o:[['24h',L('24-hour')],['12h',L('12-hour')]]}],
 ...config.units===undefined?[]:[{k:'units',n:L('Units'),h:L('How distances read on the board and this page'),t:'sel',o:[['metric',L('Metres, km')],['imperial',L('Feet, miles')]]}],
 {k:'utc_offset',n:L('UTC offset'),h:config.time_zone===undefined?L('Local time, 15-minute steps'):L('Used with Fixed UTC offset; 15-minute steps'),t:'sel',o:utcOptions()},
 {k:'battery_volts',n:L('Battery in status bar'),h:L('Node battery level: on the board screen and in this page\'s status bar'),t:'sel',o:[[false,L('Percent')],[true,L('Volts')]]}]}
document.addEventListener('change',async e=>{const k=e.target.dataset.chpolicy;if(!k)return;try{await chanDo({action:'policy',channel:e.target.dataset.channel,[k]:Number(e.target.value)});await loadChans();render()}catch(error){notify(error.message,'bad')}});
let draft={};
const same=(k,a,b)=>k==='frequency'?Math.abs(a-b)<.0005:a===b;
function buildEditor(page){if(page==='radio'){if(radioPresets)config.preset=presetMatch(config);else loadRadioPresets();if(config.area!==undefined)loadRadioAreas()}else if(page!=='gps'&&config.time_zone!==undefined)loadTimeZones(page);draft={...config};const form=$(page+'Form');
 form.innerHTML=fields(page).map(f=>{const v=config[f.k],id='set-'+f.k;let c;
  if(f.t==='sel')c=`<select id="${id}" data-k="${f.k}">${f.o.map(([val,label])=>`<option value='${JSON.stringify(val)}'${same(f.k,val,v)?' selected':''}>${label}</option>`).join('')}</select>`;
  else if(f.t==='sw')c=`<button type="button" id="${id}" class="sw${v?' on':''}" data-k="${f.k}" role="switch" aria-checked="${!!v}"></button>`;
  else if(f.t==='range')c=`<input type="range" id="${id}" data-k="${f.k}" min="${f.min}" max="${f.max}" step="${f.step}" value="${v}"><b style="width:34px;text-align:right" id="${id}-v">${v}</b>`;
  else if(f.t==='text')c=`<input id="${id}" data-k="${f.k}" value="${esc(v)}" maxlength="${f.max||24}" autocomplete="off"${f.list?` list="${f.list}" autocapitalize="none" spellcheck="false"`:''}${f.ph?` placeholder="${f.ph}"`:''}>`;
  else c=`<input type="number" id="${id}" data-k="${f.k}" min="${f.min}" max="${f.max}" step="${f.step}" value="${f.k==='frequency'?Number(v).toFixed(3):v}" inputmode="decimal" style="width:110px">`;
  return `<div class="set" data-row="${f.k}"><span class="dot"></span><label class="name" for="${id}">${f.n}<small>${f.h}</small></label>${c}</div>`}).join('');
 editorState(page)}
function editorValue(el){if(el.tagName==='SELECT')return JSON.parse(el.value);return el.dataset.k==='name'?el.value:el.dataset.k==='region'?el.value.trim():Number(el.value)}
function editorState(page){let changed=0;for(const f of fields(page)){const row=document.querySelector(`[data-row="${f.k}"]`),diff=!same(f.k,draft[f.k],config[f.k]);if(row)row.classList.toggle('changed',diff);changed+=diff}
 const b=$(page+'Save');b.disabled=!changed;b.className='btn save'+(changed?' primary':'');b.textContent=changed?L('Save changes'):L('No changes')}
async function saveEditor(page){const changes={};for(const f of fields(page))if(!same(f.k,draft[f.k],config[f.k]))changes[f.k]=draft[f.k];
 if('name' in changes){const n=bytes(changes.name);if(!changes.name.trim()||n>24){notify(L('Name: 1–24 bytes of UTF-8'),'bad');return}}
 if(changes.auto_lock&&changes.auto_lock<30){notify(L('Auto-lock: 0 or 30–600 s'),'bad');return}if(changes.dim_after&&changes.dim_after<10){notify(L('Screen off: 0 or 10–600 s'),'bad');return}
 try{await request('/api/config',changes);notify(L('Settings saved'),'ok');config=await request('/api/config');await refresh();go('settings')}catch(e){notify(/^ERR region/.test(e.message)?REGION_RULE:e.message.replace(/^ERR /,''),'bad')}}
// Regions (channels JSON "regions", firmware 0.15.0+): the repeaters that hear the device directly list the regions they pass on.
const REGION_RULE=L('Region: Latin letters, digits and “-”, up to 30 bytes, as on repeaters');
function fillRegionNames(){$('regionNames').innerHTML=['*',...(chans?.regions?.found||[]).map(r=>r.name)].map(n=>`<option value="${esc(n)}">`).join('')}
function regionBusy(){const s=chans?.regions?.state;return s==='listening'||s==='asking'}
function renderRegions(){const r=chans?.regions,show=!!r&&!serverRole(),box=$('regionBox');box.hidden=$('regionHead').hidden=!show;if(!show)return;fillRegionNames();
 const busy=regionBusy(),found=r.found||[];
 setHtml(box,`<p class="small muted" style="margin:0 0 8px">${L`A region limits where repeaters relay flood packets (MeshCore 1.10+). Search asks repeaters that hear the device directly which regions they serve.`}</p>`+
  (r.state==='idle'?'':busy?`<p class="small">${L`${ic('radar','acc')} Search: ${r.repeaters} repeaters, ${r.answered} replied`}</p>`
  :found.length?`<div class="btns" style="flex-wrap:wrap;margin:0 0 6px">${found.map(f=>`<button class="btn" data-region="${esc(f.name)}" title="${L`Repeaters: ${f.repeaters}`}">${esc(f.name)}</button>`).join('')}</div><p class="small faint" style="margin:0 0 8px">${L`${r.answered} of ${r.repeaters} repeaters replied · ${ago(r.age)}. Tap a region to select it above.`}</p>`
  :`<p class="small faint" style="margin:0 0 8px">${!r.repeaters?L('No repeaters found nearby'):r.answered?L`${r.answered} of ${r.repeaters} repeaters replied: no regions configured on them`:L`Repeaters (${r.repeaters}) did not reply to the region request`} · ${ago(r.age)}</p>`)+
  `<button class="btn save" style="margin:0" id="regionFind"${busy?' disabled':''}>${busy?L('Searching…'):L('Find regions')}</button>`)}
async function findRegions(){try{await chanDo({action:'regions'})}catch(e){notify(e.message.replace(/^ERR \w+: /,''),'bad');return}
 await loadChans();renderRegions();
 for(let i=0;i<25&&regionBusy();i++){await new Promise(r=>setTimeout(r,2000));await loadChans();if(route==='radio')renderRegions()}
 const n=chans?.regions?.found?.length||0;notify(n?L`Regions found: ${n}`:L('No regions found'),n?'ok':'warn')}
// The radio settings test and the previous profile (radio try|keep|revert|previous; Config::trial, previous): a test
// is not saved until "Keep", a board restart returns the saved settings; "Check" asks the repeaters that hear it.
let netCheck=null;
const netText=r=>L`${Number(r.frequency).toFixed(3)} MHz · BW ${r.bandwidth} · SF${r.sf} · CR 4/${r.cr}`;
function renderNet(){const box=$('netBox');if(!box)return;const trial=config.radio_trial,prev=config.radio_prev,ch=netCheck;
 let head='';
 if(trial)head=`<p style="margin:0 0 6px"><b>${L('Radio settings test')}</b></p><p class="small" style="margin:0 0 4px">${L`Now: ${netText(config)}`}</p><p class="small faint" style="margin:0 0 8px">${L`Saved: ${netText(trial)}. A board restart returns them.`}</p>
  ${ch?`<p class="small${ch.busy?'':ch.n?' ok':' warn'}" style="margin:0 0 8px">${ch.busy?L('Asking repeaters…'):ch.n?L`Repeaters answered: ${ch.n}`:L('No repeater answered')}</p>`:''}
  <div class="btns" style="margin-bottom:8px"><button class="btn primary" data-net-do="keep">${L('Keep')}</button><button class="btn" data-net-do="revert">${L('Revert')}</button>${serverRole()?'':`<button class="btn" data-net-do="check"${ch?.busy?' disabled':''}>${L('Check')}</button>`}</div>`;
 else if(prev)head=`<p class="small" style="margin:0 0 8px">${L`Previous: ${netText(prev)}`}</p><div class="btns" style="margin-bottom:8px"><button class="btn" data-net-do="previous">${L('Restore previous')}</button></div>`;
 box.hidden=!head;box.innerHTML=head}
async function netReload(){config=await request('/api/config');buildEditor('radio');renderNet()}
async function netAction(a,b){
 if(a==='check'){netCheck={busy:true};renderNet();try{await chanDo({action:'regions'});await loadChans();for(let i=0;i<25&&regionBusy();i++){await new Promise(r=>setTimeout(r,2000));await loadChans()}netCheck={n:chans?.regions?.repeaters||0}}catch(e){netCheck=null;notify(e.message.replace(/^ERR \w+: /,''),'bad')}renderNet();if(route==='radio')renderRegions();return}
 if(a==='keep'||a==='revert'||a==='previous'){b.disabled=true;try{await command('radio '+a);netCheck=null;await netReload();notify(a==='keep'?L('Settings saved'):L('Previous radio settings restored'),'ok')}catch(e){b.disabled=false;notify(e.message.replace(/^ERR (radio: )?/,''),'bad')}}}
function renderHelp(){
 const btn=status.button||'PRG',keys=heltec()?[[btn,L('short press — next page')],[btn,L('hold — page action or action menu')]]:[['MSG',L('Chats')],['MAP',L('Map; there L — map list, MNU — nodes')],['HOME',L('Main menu')],['BACK',L('Previous screen')],['CTRL',L('Settings')],['GPS',L('GPS on/off; hold — advertise node')],['MNU',L('Page menu: a chat’s settings, the map’s nodes')],status.mic_key===false?[L('hold OK'),L('Lock screen')]:['MIC',L('Lock (no microphone)')],['OK',L('Open / send; hold — enter')],['← →',L('in text: move the cursor')]];
 $('helpKeys').innerHTML=`<h3>${heltec()?L`Button ${boardName()}`:L`M9 keys`}</h3><div class="card" style="padding:6px 10px">${keys.map(([k,a],i)=>`<div class="keyrow"><span class="key">${k}</span><span class="${i%2?'muted':''}">${a}</span></div>`).join('')}</div>`;
}

