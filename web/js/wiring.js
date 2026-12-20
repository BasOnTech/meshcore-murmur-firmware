// Wiring. Skipped outside a browser: tests/web/*_check.cjs run the functions of the earlier parts in Node.
if(typeof window!=='undefined'&&window.addEventListener){
 window.addEventListener('hashchange',show);
 $('back').onclick=()=>go(parent());
 document.addEventListener('click',e=>{const t=e.target.closest('[data-go],[data-cmd],[data-node],[data-toggle],[data-sig],[data-area],[data-csi],[data-sq],[data-chess],[data-invite],[data-chesscolor],[data-chessview],[data-chessrated],[data-tour],[data-ledger],[data-arch],[data-promo],[data-chtab],[data-chjoin],[data-join],[data-chinv],[data-chregion],[data-chpause],[data-chdel],[data-copy],[data-msg]');if(!t)return;const d=t.dataset;
  if(d.msg){go('msg/'+encodeURIComponent(d.msg));return}
  if(d.chtab||d.chjoin||d.join||d.chinv||d.chdel||d.copy||d.chregion||d.chpause){chanClick(d);return}
  if(d.sq!==undefined||d.chess||d.invite||d.chesscolor!==undefined||d.chessview||d.chessrated!==undefined||d.tour!==undefined||d.ledger||d.arch||d.promo){chessClick(d);return}
  if(d.go)go(d.go);else if(d.cmd)run(d.cmd,{hello:L('Node advertised'),position:L('Position sent'),selftest:L('Encryption test passed')}[d.cmd]);else if(d.node)nodeAction(d.node);else if(d.toggle)toggle(d.toggle);else if(d.area)selectArea(d.area);
  else if(d.sig){const x=radarData?.targets[+d.sig];if(x){scopeManual=true;scopeRef={ref:x.ref,kind:x.kind};renderScope()}}
  else if(d.csi)radarAction({action:'csi',role:d.csi}).then(pollRadar)});
 $('signalList').ondblclick=()=>$('startHoming').click();
 $('startHoming').onclick=async()=>{const i=scopeSelected(),x=radarData?.targets[i];if(!x){notify(L('No signal selected'),'warn');return}scopeManual=true;const r=await radarAction({action:'track',ref:x.ref,kind:x.kind});if(r&&String(r).startsWith('OK')){trackAt=Date.now();go('homing')}};
 $('stopHoming').onclick=()=>go('radar');$('resetPeak').onclick=()=>radarAction({action:'peak'}).then(()=>notify(L('Peak reset'),'muted'));
 $('pingToggle').onclick=()=>{ping.on=!ping.on;if(ping.on&&!ping.ctx){try{ping.ctx=new (window.AudioContext||window.webkitAudioContext)()}catch{ping.on=false;notify(L('Sound is not available in this browser'),'warn')}}if(ping.ctx&&ping.ctx.state==='suspended')ping.ctx.resume();notify(ping.on?L('Bearing sound on'):L('Bearing sound off'),'muted');renderHoming()};setInterval(pingTick,50);
 $('csiCalibrate').onclick=()=>radarAction({action:'calibrate'}).then(r=>{if(r)notify(L('Calibration: 10 s with no motion in the zone'),'info')});
 $('text').oninput=()=>{autosize();byteCount()};$('text').onkeydown=e=>{if(e.key==='Enter'&&!e.shiftKey&&!e.isComposing){e.preventDefault();send()}};$('chatForm').onsubmit=e=>{e.preventDefault();send()};$('replyCancel').onclick=()=>{setReply(null);$('text').focus()};swipeReply($('messages'));
 $('chanInfo').onclick=()=>go('chinfo/'+recipient);$('myQrBtn').onclick=()=>{$('myQr').hidden=!$('myQr').hidden;renderMyQr()};
 $('p-addch').oninput=e=>{if(e.target.id==='chTag'||e.target.id==='chTry')probe(e.target,$(e.target.id==='chTag'?'chProbe':'chTryOut'))};
 $('p-addch').onsubmit=e=>{e.preventDefault();const f=e.target.dataset.chform,v=id=>$(id).value.trim();
  if(f==='tag'||f==='air'){const t=v(f==='tag'?'chTag':'chTry');if(hashtag(t))chanAdd({hashtag:t});else notify(L('Hashtag: 1 to 30 bytes, no spaces'),'warn')}
  else if(f==='link'){if(parseLink(v('chLink')))chanAdd({link:v('chLink')});else notify(chanError(Error('ERR link')),'warn')}
  else if(f==='key')chanAdd({name:v('chName'),key:v('chKey')});else if(f==='new')chanAdd({create:v('chNew')},true)};
 $('sharePosition').onclick=()=>run('position',L('Position sent'));
 $('calibrate').onclick=()=>run(navInfo.calibrating?'calibrate finish':'calibrate start',navInfo.calibrating?L('Calibration saved'):L('Rotate the device in all directions'));
 $('syncClock').onclick=()=>run('clock '+JSON.stringify({unix:Math.floor(Date.now()/1000)}),L('Device time set'));
 // The tournament form keeps what was typed and chosen across the page's refreshes.
 $('chessToursView').addEventListener('change',e=>{const f=tourForm;if(!f)return;const el=e.target;
  if(el.dataset.tourpick){const id=el.dataset.tourpick;if(el.checked){if(f.picked.length>=9){el.checked=false;notify(L('At most 9 opponents'),'warn');return}f.picked.push(id)}else f.picked=f.picked.filter(x=>x!==id);renderTours()}
  else if(el.id==='tourRounds')f.rounds=+el.value;else if(el.id==='tourHours')f.hours=+el.value});
 $('chessArchive').addEventListener('toggle',()=>{if($('chessArchive').open)loadArchive()});
 $('nodeSearch').addEventListener('input',renderNodes);
 $('chessToursView').addEventListener('input',e=>{if(e.target.id==='tourName'&&tourForm)tourForm.name=e.target.value});
 $('netBox').onclick=e=>{const b=e.target.closest('[data-net-do]');if(!b||b.disabled)return;netAction(b.dataset.netDo,b)};
 $('regionBox').onclick=e=>{if(e.target.id==='regionFind'){findRegions();return}const b=e.target.closest('[data-region]'),f=$('set-region');if(b&&f){f.value=b.dataset.region;draft.region=b.dataset.region;editorState('radio');f.scrollIntoView({block:'center'})}};
 for(const page of ['radio','device']){$(page+'Form').addEventListener('input',e=>{const el=e.target.closest('[data-k]');if(!el)return;draft[el.dataset.k]=editorValue(el);if(page==='radio')radioPresetSync(el.dataset.k);if(el.type==='range')$(el.id+'-v').textContent=el.value;editorState(page)});
  $(page+'Form').addEventListener('click',e=>{const el=e.target.closest('.sw[data-k]');if(!el)return;const k=el.dataset.k;draft[k]=!draft[k];el.classList.toggle('on',draft[k]);el.setAttribute('aria-checked',draft[k]);editorState(page)});$(page+'Save').onclick=()=>saveEditor(page)}
 $('appsList').addEventListener('click',appsClick);
 $('appsList').addEventListener('change',e=>{const t=e.target.closest('[data-appdir]');if(!t)return;const [i,j]=t.dataset.appdir.split(':').map(Number);appsArmed=-1;appsMoveTo(i,j,+t.value);renderApps()});
 $('appsList').addEventListener('keydown',e=>{if(e.key!=='Enter'||e.isComposing)return;if(e.target.id==='appsRename'){e.preventDefault();$('appsList').querySelector('[data-fsave]')?.click()}else if(e.target.id==='appsNewName'){e.preventDefault();$('appsList').querySelector('[data-fnew]')?.click()}});
 $('appsSave').onclick=()=>saveApps(appsText(appsDraft));$('appsDefault').onclick=()=>saveApps('');
 $('roleList').onclick=e=>{const t=e.target.closest('[data-role]');if(t){roleChoice=t.dataset.role;renderRole()}};$('roleApply').onclick=applyRole;$('powerOff').onclick=powerOffDevice;
 $('rptForm').addEventListener('click',e=>{if(e.target.id==='rptFwd')rptRun(rpt.forwarding?'set repeat off':'set repeat on',rpt.forwarding?L('Relaying off'):L('Relaying on'));if(e.target.id==='rptRead')rptRun(rpt.read_only_login?'set allow.read.only off':'set allow.read.only on',L('Saved'));const b=e.target.closest('[data-pw]');if(b)rptPassword(b.dataset.pw)});
 $('rptForm').addEventListener('change',e=>{if(e.target.id==='rptAdv')rptRun('set advert.interval '+e.target.value,L('Interval saved'));if(e.target.id==='rptFlood')rptRun('set flood.advert.interval '+e.target.value,L('Interval saved'))});
 $('rptAdvert').onclick=()=>run('hello',L('Node advertised'));$('roomPost').onsubmit=e=>{e.preventDefault();roomPost()};$('roomText').onkeydown=e=>{if(e.key==='Enter'&&!e.shiftKey&&!e.isComposing){e.preventDefault();roomPost()}};
 $('rptCli').onsubmit=async e=>{e.preventDefault();const line=$('rptLine').value.trim();if(!line)return;try{const r=await command('server cli '+line);$('rptOut').textContent=`> ${line}\n${r}\n`+$('rptOut').textContent;$('rptLine').value='';rptFormBuilt=false;loadServer(true)}catch(err){$('rptOut').textContent=`> ${line}\n${err.message}\n`+$('rptOut').textContent}};
 $('mapMinus').onclick=()=>mapZoom(-1);$('mapPlus').onclick=()=>mapZoom(1);$('mapFit').onclick=()=>{mapPick='';mapFit(true)};
 $('mapGps').onclick=()=>{mapState.follow=true;if(status.gps_fix)mapState={...mapState,lat:status.latitude,lon:status.longitude,center:true};else notify(L('Waiting for GPS position'),'warn');drawMap()};
 // Map gestures: drag moves, two fingers zoom by steps, a tap picks the nearest node (or clears the pick).
 const ptrs=new Map(),box=$('mapBox');let drag=null,pinch=null;
 box.onpointerdown=e=>{if(!mapState.center||e.target.closest('#mapPop'))return;ptrs.set(e.pointerId,[e.clientX,e.clientY]);box.setPointerCapture(e.pointerId);
  if(ptrs.size===1)drag={x:e.clientX,y:e.clientY,lat:mapState.lat,lon:mapState.lon,moved:false};else if(ptrs.size===2){drag=null;const [a,b]=[...ptrs.values()];pinch={d:Math.hypot(a[0]-b[0],a[1]-b[1])}}};
 box.onpointermove=e=>{if(!ptrs.has(e.pointerId))return;ptrs.set(e.pointerId,[e.clientX,e.clientY]);
  if(pinch&&ptrs.size===2){const [a,b]=[...ptrs.values()],d=Math.hypot(a[0]-b[0],a[1]-b[1]);if(d>pinch.d*1.4||d<pinch.d/1.4){const step=d>pinch.d?1:-1;pinch.d=d;mapZoom(step)}return}
  if(!drag)return;const dx=e.clientX-drag.x,dy=e.clientY-drag.y;if(!drag.moved&&Math.abs(dx)+Math.abs(dy)>5){drag.moved=true;mapState.follow=false}if(!drag.moved)return;const [x,y]=pixel(drag.lat,drag.lon,mapState.z),[lat,lon]=unpixel(x-dx,y-dy,mapState.z);mapState.lat=lat;mapState.lon=lon;drawMap()};
 box.onpointerup=box.onpointercancel=e=>{const tap=e.type==='pointerup'&&drag&&!drag.moved&&ptrs.size===1;ptrs.delete(e.pointerId);if(ptrs.size<2)pinch=null;if(!ptrs.size)drag=null;
  if(tap){const r=$('mapCanvas').getBoundingClientRect(),x=e.clientX-r.left,y=e.clientY-r.top;let best='',bd=22*22;for(const [hx,hy,id] of mapHits){const d=(hx-x)**2+(hy-y)**2;if(d<bd){bd=d;best=id}}mapPick=best;drawMap()}};
 box.addEventListener('wheel',e=>{e.preventDefault();mapZoom(e.deltaY<0?1:-1)},{passive:false});
 $('mapFilter').onclick=e=>{const t=e.target.closest('[data-mtype]');if(!t)return;const k=t.dataset.mtype;mapTypes={...mapTypes,[k]:!mapTypes[k]};store('map-types',mapTypes);drawMap()};
 $('areaHere').onclick=()=>{if(!mapState.center){notify(L('First open the map at the place you want'),'warn');return}$('areaLat').value=mapState.lat.toFixed(5);$('areaLon').value=mapState.lon.toFixed(5)};
 window.addEventListener('resize',()=>{if(route==='map')drawMap();if(route==='game')renderGame()});
 $('uploadMap').onclick=uploadMap;$('buildForm').onsubmit=buildMap;$('saveBuilder').onclick=()=>download(DICT?originalHtml.replace('<script id="i18n">',`<script data-dict>globalThis.MeshMeshWebDict=${JSON.stringify(DICT).replace(/</g,'\\u003c')}<\/script><script id="i18n">`):originalHtml,'meshmesh-maps.html','text/html');
 $('standalone').onclick=()=>{standaloneMode=true;$('login').hidden=true;$('app').hidden=false;$('builder').open=true;loadAreas();go('map')};
 $('chessSound').onclick=()=>{chessSound=!chessSound;store('chess-sound',chessSound);if(chessSound)chessBeep(true);renderChessList()};
 $('chessAlerts').onclick=async()=>{if(chessAlerts){chessAlerts=false}else{let p=Notification.permission;if(p==='default')try{p=await Notification.requestPermission()}catch{}chessAlerts=p==='granted';if(!chessAlerts)notify(L('The browser did not allow notifications: allow them in site settings'),'warn')}store('chess-alerts',chessAlerts);renderChessList()};
 $('game').onclick=e=>gameClick(e.target.closest('[data-pile]'),false);
 $('gameUndo').onclick=()=>{if(collecting)return;if(undoMove(game)){pick=null;saveGame();renderGame()}else notify(L('Nothing to undo'),'warn')};
 $('gameHint').onclick=()=>{const h=hint(game);if(!h){notify(L('No useful moves: undo or start over'),'warn');return}if(h[0]===0)notify(game.pile[0].length?L('Hint: deal from the deck'):L('Hint: turn over the deck'));hintMove=h;renderGame();setTimeout(()=>{hintMove=null;renderGame()},1600)};
 $('gameCollect').onclick=()=>{let n=0;while(collect(game))n++;if(!n)notify(L('Nothing to put on foundations now'),'warn');afterMove()};$('gameNew').onclick=newGame;
 $('gameDraw').onclick=()=>{drawNext=drawNext===1?3:1;store('draw',drawNext);if(game&&!game.counted){game=deal(drawNext);notify(L`Draw ${drawNext}: cards redealt`);saveGame();renderGame()}else{notify(L`Next game: draw ${drawNext}`);gameStats()}};
 window.addEventListener('pagehide',()=>{if(radarTimer&&auth)fetch('/api/radar',{method:'POST',keepalive:true,headers:{Authorization:auth,'Content-Type':'application/json'},body:'{"action":"close"}'}).catch(()=>{})});
 setInterval(()=>{const c=$('clock');if(c)c.textContent=clockText()},1000);
 // The page's language: the same 15 as the screens; a change reloads the page. The device login is kept for the tab.
 for(const s of document.querySelectorAll('select[data-pagelang]'))s.innerHTML=SCREEN_LANGS.map(([c,n])=>`<option value="${c}"${c===LANG?' selected':''}>${n}</option>`).join('');
 document.addEventListener('change',e=>{if(!e.target.matches('select[data-pagelang]'))return;try{localStorage.setItem('mm-lang',e.target.value)}catch{}location.reload()});
 const login=async()=>{try{config=await request('/api/config');try{sessionStorage.setItem('mm-auth',auth)}catch{}$('login').hidden=true;$('app').hidden=false;await refresh();clearInterval(timer);timer=setInterval(refresh,3000);route='';show()}catch(err){auth='';try{sessionStorage.removeItem('mm-auth')}catch{}notify(L`Could not connect: ${err.message}`,'bad')}};
 $('loginForm').onsubmit=e=>{e.preventDefault();auth='Basic '+btoa('meshmesh:'+$('password').value.trim().toLowerCase());login()}; // the device's password is lowercase
 let kept=null;try{kept=sessionStorage.getItem('mm-auth')}catch{}
 // The device's QR code opens the page as http://192.168.4.1/#pw=PASSWORD: the part after # never leaves the browser.
 const qrPw=/^#pw=([A-Za-z0-9]{8,63})$/.exec(location.hash);if(qrPw){kept='Basic '+btoa('meshmesh:'+qrPw[1].toLowerCase());history.replaceState(null,'',location.pathname+location.search)}
 if(kept&&!$('login').hidden){auth=kept;login()}
}
