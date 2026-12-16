// Map: tiles from the device SD, the nodes over them or over a bare
// grid, own position, direct links and a scale bar. A missing zoom shows the nearest saved parent tile enlarged.
// mapPath: a message's path (msgPath in chats.js), shown while the page is map/path; BACK returns to the message.
let mapPick='',mapHits=[],mapPath=null,mapTypes=store('map-types')||{1:true,2:true,3:true,4:true};
const ZMIN=3,ZMAX=18,boardMaps=()=>!!(auth&&!standaloneMode&&mapInfo.available);
const mapKind=p=>[2,3,4].includes(p.type)?p.type:1,mapPeers=()=>peers.filter(p=>p.position&&mapTypes[mapKind(p)]);
function fmtSize(n){return n>=1073741824?L`${(n/1073741824).toFixed(1)} GB`:L`${Math.max(1,Math.round(n/1048576))} MB`}
let areasTimer=0,areasCounting=false;
const areaName=a=>a.id==='web'?L('Loaded over Wi-Fi'):a.name;
async function loadAreas(){if(boardMaps())try{areas=await request('/api/maps/areas')}catch{areas=[]}else areas=[];
 // The tiles the map loaded over Wi-Fi are one entry, "web": the board counts them in the background.
 const web=areas.find(a=>a.id==='web');clearTimeout(areasTimer);if(web?.counting)areasTimer=setTimeout(loadAreas,1500);if(web&&!web.tiles)areas=areas.filter(a=>a!==web);areasCounting=!!web?.counting;
 mapForms();if(route==='library')renderLibrary();if(route==='map')drawMap()}
// Where a new map goes: the device SD over the current link, or a .mmmap file (builder only).
function mapDests(id,file){const el=$(id),was=el.value,o=[];
 if(boardMaps())o.push(['sd',L('Device SD card')]);if(file)o.push(['file',L('.mmmap file')]);
 setHtml(el,o.map(([v,t])=>`<option value="${v}">${esc(t)}</option>`).join(''));if(o.some(x=>x[0]===was))el.value=was;return o.length}
function mapForms(){mapDests('areaDest',true);$('uploader').hidden=!mapDests('uploadDest',false)}
function renderLibrary(){const sd=boardMaps();let h='';
 if(sd)h+=`<div class="list">${areas.length?areas.map(a=>`<button class="row" data-area="${esc(a.id)}"><span style="width:36px;height:36px;border-radius:8px;background:var(--card);display:grid;place-items:center;font-size:18px;flex:none">${ic('pin','ok')}</span><span class="main"><b>${esc(areaName(a))}</b><small>${plural(a.tiles,'{n} tile on SD','{n} tiles on SD')}${a.id==='web'?' · '+L`zoom ${a.min_zoom===a.max_zoom?a.max_zoom:a.min_zoom+'–'+a.max_zoom}`:''}</small></span>${a.id!=='web'&&a.name===mapInfo.name?`<span class="acc" style="font-size:20px">${ic('sent')}</span>`:''}</button>`).join(''):areasCounting?`<div class="empty">${ic('pin')}${L`Looking for maps on the SD…`}</div>`:`<div class="empty">${L`${ic('pin')}No saved maps`}<small>${L`Download or upload an area in “Map”, or look at the map on the device with Wi-Fi internet on`}</small></div>`}</div>`;
 else h+=`<div class="empty">${L`${ic('pin')}No SD card`}<small>${L`Maps are stored on the device SD card`}</small></div>`;
 setHtml($('areaList'),h);$('libNote').textContent=L('Maps are stored on the device SD card. Upload a new map in “Map”.')}
async function selectArea(id){try{await command('map select '+id);mapInfo=await request('/api/maps');mapState={lat:mapInfo.latitude,lon:mapInfo.longitude,z:mapInfo.zoom,center:true,follow:false};tileCache.clear();go('map')}catch(e){notify(L`Map unavailable: ${e.message}`,'bad')}}
const scale=z=>256*2**z;function pixel(lat,lon,z){const r=Math.max(-85.05112878,Math.min(85.05112878,lat))*Math.PI/180,n=scale(z);return[(lon+180)/360*n,(1-Math.asinh(Math.tan(r))/Math.PI)/2*n]}function unpixel(x,y,z){const n=scale(z);return[Math.atan(Math.sinh(Math.PI*(1-2*y/n)))*180/Math.PI,x/n*360-180]}
const CRC_TABLE=(()=>{const t=new Uint32Array(256);for(let n=0;n<256;n++){let c=n;for(let k=0;k<8;k++)c=c&1?0xedb88320^(c>>>1):c>>>1;t[n]=c>>>0}return t})();
function crc32(a){let crc=0xffffffff;for(let i=0;i<a.length;i++)crc=CRC_TABLE[(crc^a[i])&255]^(crc>>>8);return(crc^0xffffffff)>>>0}
function decodeTile(a){if(!a.length||a.length%4)throw Error(L('Corrupted tile'));const d=new DataView(a.buffer,a.byteOffset,a.byteLength),canvas=document.createElement('canvas');canvas.width=canvas.height=256;const ctx=canvas.getContext('2d'),image=ctx.createImageData(256,256);let at=0;for(let i=0;i<a.length;i+=4){const n=d.getUint16(i,true),p=d.getUint16(i+2,true);if(!n||at+n>65536)throw Error(L('Invalid tile size'));for(let j=0;j<n;j++){const k=at++*4;image.data[k]=(p>>>11)*255/31;image.data[k+1]=((p>>>5)&63)*255/63;image.data[k+2]=(p&31)*255/31;image.data[k+3]=255}}if(at!==65536)throw Error(L('Incomplete tile'));ctx.putImageData(image,0,0);return canvas}
async function getTile(z,x,y){const key=`${z}/${x}/${y}`;if(tileCache.has(key)||tilePending.has(key))return;const sd=boardMaps();if(!sd){tileCache.set(key,null);return}tilePending.add(key);
 try{let data=null;
  {const r=await fetch(`/api/maps/tile?z=${z}&x=${x}&y=${y}`,{headers:{Authorization:auth}});if(r.ok)data=new Uint8Array(await r.arrayBuffer());else if(r.status!==404)throw Error(L('Map read error'))}
  if(!data){tileCache.set(key,null);return}
  if(data.length<24)throw Error(L('Corrupted map'));const header=new DataView(data.buffer,data.byteOffset,data.byteLength);if(new TextDecoder().decode(data.slice(0,4))!=='MMT1'||data[4]!==z||header.getUint32(8,true)!==x||header.getUint32(12,true)!==y||header.getUint32(16,true)!==data.length-24||header.getUint32(20,true)!==crc32(data.subarray(24)))throw Error(L('Map checksum error'));tileCache.set(key,decodeTile(data.slice(24)));while(tileCache.size>80)tileCache.delete(tileCache.keys().next().value)}catch(e){tileCache.set(key,null);notify(e.message,'bad')}finally{tilePending.delete(key);drawMap()}}
// A tile to draw: its own, or a part of the nearest loaded parent; asks for the next parent once this one is known missing.
function tileFor(z,x,y){const key=`${z}/${x}/${y}`,t=tileCache.get(key);if(t)return{img:t,sx:0,sy:0,s:256};let wait=!tileCache.has(key);if(wait&&!uploading)getTile(z,x,y);
 for(let d=1;d<=6&&z-d>=0;d++){const pz=z-d,px=x>>d,py=y>>d,k=`${pz}/${px}/${py}`,p=tileCache.get(k);if(p){const s=256>>d;return{img:p,sx:(x-(px<<d))*s,sy:(y-(py<<d))*s,s,wait}}if(!tileCache.has(k)){if(!wait&&!uploading){getTile(pz,px,py);wait=true}break}}
 return{img:null,wait}}
const mapHeight=()=>Math.round(Math.min(Math.max(window.innerHeight*.58,280),560));
function mapZoom(d){mapState.z=Math.max(ZMIN,Math.min(ZMAX,mapState.z+d));drawMap()}
// The first view: own GPS or the device's area, the nodes with positions, the wardrive log.
function mapHome(){
 if(!standaloneMode&&(mapInfo.center||status.gps_fix)){const f=mapInfo.follow!==false&&!!status.gps_fix;mapState={lat:f||!mapInfo.center?status.latitude:mapInfo.latitude,lon:f||!mapInfo.center?status.longitude:mapInfo.longitude,z:mapInfo.center?mapInfo.zoom:15,center:true,follow:f};return}
 if(mapFit(false))return;
 if(wdPoints.length){const p=wdPoints.at(-1);mapState={lat:p[1]/1e6,lon:p[2]/1e6,z:15,center:true,follow:false}}}
// All shown nodes with positions (and own GPS) in view, or the points given (a message's path).
function mapFit(manual,given){const pts=given||mapPeers().map(p=>[p.latitude,p.longitude]);if(!given&&status.gps_fix&&!standaloneMode)pts.push([status.latitude,status.longitude]);if(!pts.length){if(manual)notify(L('No nodes with a position'),'warn');return false}
 const w=$('mapBox').clientWidth||360,h=mapHeight(),bound=z=>{const xy=pts.map(p=>pixel(p[0],p[1],z)),xs=xy.map(p=>p[0]),ys=xy.map(p=>p[1]);return[Math.min(...xs),Math.max(...xs),Math.min(...ys),Math.max(...ys)]};
 let z=16,b=bound(z);while(z>ZMIN&&(b[1]-b[0]>w-70||b[3]-b[2]>h-70)){z--;b=bound(z)}
 const [lat,lon]=unpixel((b[0]+b[1])/2,(b[2]+b[3])/2,z);mapState={lat,lon,z,center:true,follow:false};if(manual)drawMap();return true}
function renderMapFilter(){const n={1:0,2:0,3:0,4:0};for(const p of peers)if(p.position)n[mapKind(p)]++;
 setHtml($('mapFilter'),[[1,L('Chats'),'acc'],[2,L('Repeaters'),'violet'],[3,L('Rooms'),'warn'],[4,L('Sensors'),'info']].map(([t,name,c])=>`<button class="mf${mapTypes[t]?' on':''}" data-mtype="${t}"><i class="${c}"></i>${name} <span class="faint">${n[t]}</span></button>`).join(''))}
function renderMapPop(){const p=mapPick&&peer(mapPick);if(!p||!p.position||!mapTypes[mapKind(p)]){$('mapPop').hidden=true;return}const a=age(p),d=distance(p);
 setHtml($('mapPop'),`<div class="main"><b>${esc(p.name)}</b><small>${esc([typeText(p.type),p.heard?(a<60?L('now'):L`${ago(a)} ago`):L('not heard since start'),p.heard?`${Math.round(p.rssi)} dBm · SNR ${Number(p.snr).toFixed(1)}`:'',pathText(p),d].filter(Boolean).join(' · '))}</small></div><div class="btns">${p.type===1||p.type===3?`<button class="btn primary" data-go="chat/${encodeURIComponent(p.id)}">${p.type===3?L('Room'):L('Message')}</button>`:''}<button class="btn" data-go="node/${esc(p.id)}" style="background:var(--bg)">${L`Node`}</button></div>`);$('mapPop').hidden=false}
// The path's chain: a line between the stops on the map, dashed across stops that are not (an unknown repeater).
function drawPathLines(ctx,point){const route=getComputedStyle(document.documentElement).getPropertyValue('--route').trim()||'#ff3d9a';let prev=-1;
 mapPath.stops.forEach((s,i)=>{if(s.kind==='echo'||s.lat==null)return;if(prev>=0){const p=mapPath.stops[prev],[ax,ay]=point(p.lat,p.lon),[bx,by]=point(s.lat,s.lon);ctx.setLineDash(i-prev>1?[8,6]:[]);
  for(const [c,lw] of [['#000',6],[route,3]]){ctx.strokeStyle=c;ctx.lineWidth=lw;ctx.beginPath();ctx.moveTo(ax,ay);ctx.lineTo(bx,by);ctx.stroke()}}prev=i});ctx.setLineDash([]);ctx.lineWidth=1}
// Over the node dots: the repeaters numbered in order, a ring on the other end, rings on the repeaters of other copies.
function drawPathStops(ctx,point,w,h){const css=getComputedStyle(document.documentElement),route=css.getPropertyValue('--route').trim()||'#ff3d9a',echo=css.getPropertyValue('--violet').trim()||'#a78bfa';
 for(const s of [...mapPath.stops.filter(s=>s.kind==='echo'),...mapPath.stops.filter(s=>s.kind!=='echo')]){if(s.lat==null||s.self)continue;const [x,y]=point(s.lat,s.lon);if(x<-12||y<-12||x>w+12||y>h+12)continue;
  if(s.kind==='hop'){ctx.fillStyle='#000';ctx.beginPath();ctx.arc(x,y,11,0,7);ctx.fill();ctx.fillStyle=route;ctx.beginPath();ctx.arc(x,y,9,0,7);ctx.fill();ctx.fillStyle='#000';ctx.font='bold 11px system-ui';ctx.textAlign='center';ctx.fillText(s.hop,x,y+4);ctx.textAlign='start';ctx.font='12px system-ui'}
  else{ctx.lineWidth=3;ctx.strokeStyle=s.kind==='echo'?echo:route;ctx.beginPath();ctx.arc(x,y,11,0,7);ctx.stroke();ctx.lineWidth=1}}}
function drawMap(){if(route!=='map')return;const c=$('mapCanvas'),box=$('mapBox'),dpr=window.devicePixelRatio||1,w=box.clientWidth||640,h=mapHeight();
 if(c.width!==Math.round(w*dpr)||c.height!==Math.round(h*dpr)){c.width=Math.round(w*dpr);c.height=Math.round(h*dpr);c.style.height=h+'px'}
 const ctx=c.getContext('2d');ctx.setTransform(dpr,0,0,dpr,0,0);ctx.fillStyle='#ecebdc';ctx.fillRect(0,0,w,h);
 if(!mapState.center)mapHome();
 const sources=boardMaps(),gps=!standaloneMode;renderMapFilter();
 const empty=!mapState.center?[L('No position for the map'),sources?L('GPS: waiting for position'):L('Nodes with a position and your GPS will appear here. A base map can be saved in “Maps”.')]:null;
 $('mapEmpty').hidden=!empty;if(empty)$('mapEmpty').innerHTML=`${ic('pin')}<p style="margin:8px 0 2px">${empty[0]}</p><small class="muted">${empty[1]}</small>`;
 const fix=gps&&status.gps_fix,gtext=!config.gps?[L('GPS off'),'muted']:fix?['GPS '+status.satellites,'ok']:status.clock_conflict?[L('GPS: old date'),'warn']:[L('GPS: searching'),'warn'];
 $('chipArea').innerHTML=`${ic('pin',sources?'ok':'faint')}${esc((boardMaps()&&mapInfo.name)||(sources?L('Offline map'):L('No base map')))} <span class="muted">z${mapState.z}</span>`;$('chipGps').innerHTML=`<span class="${gtext[1]}">${gtext[0]}</span>`;$('chipGps').hidden=!gps;
 $('chipCopy').textContent='© OpenStreetMap';$('chipCopy').hidden=!sources;
 $('chipHeading').hidden=!navInfo.heading_valid;if(navInfo.heading_valid)$('chipHeading').innerHTML=`<svg class="ic bad" style="transform:rotate(${navInfo.magnetic_heading}deg)"><use href="#i-up"/></svg>${Math.round(navInfo.magnetic_heading)%360}°`;
 $('followLabel').textContent=mapState.follow?L('Following'):L('To GPS');
 if(empty){$('chipScale').hidden=true;$('chipZoom').hidden=true;$('mapPop').hidden=true;return}
 const z=mapState.z,[cx,cy]=pixel(mapState.lat,mapState.lon,z),left=cx-w/2,top=cy-h/2;let visible=0,waiting=false;
 for(let y=Math.floor(top/256);y<=Math.floor((top+h-1)/256);y++)for(let x=Math.floor(left/256);x<=Math.floor((left+w-1)/256);x++){if(x<0||y<0||x>=2**z||y>=2**z)continue;const a=x*256-left,b=y*256-top,t=sources?tileFor(z,x,y):{};
  if(t.img){ctx.drawImage(t.img,t.sx,t.sy,t.s,t.s,a,b,256,256);visible++}else{ctx.strokeStyle='#d7d8c9';ctx.strokeRect(a,b,256,256)}if(t.wait)waiting=true}
 const point=(lat,lon)=>{const [a,b]=pixel(lat,lon,z);return[a-left,b-top]};
 wdDraw(ctx,point,w,h);
 const list=mapPeers(),own=fix?point(status.latitude,status.longitude):null,path=param==='path'&&mapPath;mapHits=[];
 if(path)drawPathLines(ctx,point);
 // Nodes heard without repeaters in the last hour: a dashed line from own position, coloured by SNR.
 if(own){ctx.setLineDash([6,4]);ctx.lineWidth=2;for(const p of list){if(!p.heard||p.hops!==0||age(p)>3600)continue;const [x,y]=point(p.latitude,p.longitude);ctx.strokeStyle=['#d64545','#e0812f','#c9a227','#4caf50','#0e9f8a'][snrLevel(p.snr)];ctx.beginPath();ctx.moveTo(own[0],own[1]);ctx.lineTo(x,y);ctx.stroke()}ctx.setLineDash([]);ctx.lineWidth=1}
 ctx.font='12px system-ui';for(const p of list){const [x,y]=point(p.latitude,p.longitude);if(x<-10||y<-10||x>w+10||y>h+10)continue;const a=p.heard?age(p):Infinity;ctx.globalAlpha=a<3600?1:a<86400?.8:.55;
  if(p.id===mapPick){ctx.strokeStyle='#fff';ctx.lineWidth=3;ctx.beginPath();ctx.arc(x,y,11,0,7);ctx.stroke();ctx.lineWidth=1}
  ctx.fillStyle='#000';ctx.beginPath();ctx.arc(x,y,7,0,7);ctx.fill();ctx.fillStyle={2:'#a78bfa',3:'#e9b13b',4:'#4f9df7'}[p.type]||'#1fc2ae';ctx.beginPath();ctx.arc(x,y,5,0,7);ctx.fill();
  const label=p.heard?`${p.name} · ${ago(a)}`:p.name,tw=ctx.measureText(label).width+8;ctx.fillStyle='#000';ctx.beginPath();ctx.roundRect?ctx.roundRect(x+9,y-8,tw,16,3):ctx.rect(x+9,y-8,tw,16);ctx.fill();ctx.fillStyle='#e4e9ee';ctx.fillText(label,x+13,y+4);ctx.globalAlpha=1;mapHits.push([x,y,p.id])}
 if(path)drawPathStops(ctx,point,w,h);
 if(own){const [x,y]=own;if(navInfo.heading_valid){const a=navInfo.magnetic_heading*Math.PI/180;ctx.fillStyle='#4f9df7';ctx.beginPath();ctx.moveTo(x+20*Math.sin(a),y-20*Math.cos(a));ctx.lineTo(x+9*Math.sin(a-.6),y-9*Math.cos(a-.6));ctx.lineTo(x+9*Math.sin(a+.6),y-9*Math.cos(a+.6));ctx.fill()}
  ctx.fillStyle='#e4e9ee';ctx.beginPath();ctx.arc(x,y,10,0,7);ctx.fill();ctx.fillStyle='#4f9df7';ctx.beginPath();ctx.arc(x,y,7,0,7);ctx.fill()}
 if(!mapState.follow){ctx.beginPath();for(const [dx,dy] of [[1,0],[-1,0],[0,1],[0,-1]]){ctx.moveTo(w/2+dx*13,h/2+dy*13);ctx.lineTo(w/2+dx*24,h/2+dy*24)}ctx.strokeStyle='#000';ctx.lineWidth=4;ctx.stroke();ctx.strokeStyle='#e4e9ee';ctx.lineWidth=1.5;ctx.stroke();ctx.lineWidth=1}
 $('chipPath').hidden=!path;if(path)$('chipPath').innerHTML=path.hops?`<span class="${path.hopsLocated===path.hops?'':'warn'}">${path.hopsLocated} / ${plural(path.hops,'{n} repeater on the map','{n} repeaters on the map')}</span>`:L('No repeaters on the path');
 const unloaded=sources&&!visible&&!waiting;$('chipZoom').hidden=!unloaded;$('chipZoom').style.top=path?'84px':'58px';if(unloaded)$('chipZoom').innerHTML=`<span class="warn">${L('This zoom level is not loaded')}</span> <span class="muted">${L('+/− zoom · “Maps” — map list')}</span>`;
 renderMapPop();
 const mpp=Math.cos(mapState.lat*Math.PI/180)*40075016.686/scale(mapState.z);let dist=5;for(const v of [5,10,20,50,100,200,500,1000,2000,5000,10000,20000,50000,100000])if(v/mpp<=110)dist=v;
 $('chipScale').hidden=false;$('chipScale').innerHTML=`<span style="display:inline-block;width:${Math.max(8,Math.round(dist/mpp))}px;height:5px;border:2px solid var(--ink);border-top:0"></span>${dist>=1000?L`${dist/1000} km`:L`${dist} m`}`}

