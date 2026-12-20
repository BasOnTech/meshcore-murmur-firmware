// Chats.
function renderThreads(){const ids=conversationIds();
 const rows=ids.map(id=>{const rows=history.filter(m=>matches(m,id)).concat(outbox.filter(m=>m.destination===id)),last=rows.at(-1),n=unread(id),p=peer(id),l=last&&parseLink(last.text),a=alertMode(id),paused=chan(id)?.policy?.paused,at=n&&a!=='off'&&!paused&&unreadMentions(id);
  const preview=last?(last.outgoing?L('You: '):isChan(id)?last.name+': ':'')+(l?L`Invitation to channel “${l.name}”`:last.text.replace(/\n/g,' ')):id==='ALL'?L('Public MeshCore channel'):isChan(id)?chanKind(chan(id)):L('No messages yet');
  return `<button class="row${paused?' paused':''}" data-go="chat/${encodeURIComponent(id)}">${avatar(id,nodeName(id),p?p.type:-1)}<span class="main"><b>${esc(nodeName(id))}${a==='off'?ic('belloff','faint'):a==='mention'?ic('bell','faint'):''}${paused?` <span class="small faint">${L`paused`}</span>`:''}</b><small class="${n?'new':''}">${esc(preview)}</small></span><span class="side"><span>${last?timeText(last.time):''}</span>${n?`<span class="pills">${at?'<span class="pill at">@</span>':''}<span class="pill${a==='all'&&!paused?'':' mute'}">${n}</span></span>`:''}</span></button>`});
 const mentions=ids.reduce((n,id)=>n+(alertMode(id)==='off'?0:unreadMentions(id)),0);
 rows.push(`<button class="row" data-go="alerts"><span class="av" style="--s:36px;background:var(--card);color:var(--warn)">${ic('bell')}</span><span class="main"><b>${L`Notifications`}</b><small>${mentions?plural(mentions,'{n} new mention','{n} new mentions'):L('Feed, mentions, what to notify about and from where')}</small></span><span class="side">${mentions?'<span class="pill at">@</span>':''}</span></button>`);
 if(status.channels!==undefined)rows.push(`<button class="row" data-go="addch"><span class="av" style="background:var(--card);color:var(--accent);font-size:24px;font-weight:400">+</span><span class="main"><b>${L`Add channel`}</b><small>${L`Hashtag, link, QR or new`}</small></span><span class="go">${ic('next')}</span></button>`); // always the last row
 $('conversations').innerHTML=rows.join('')}
function routeText(m){if(m.protocol===1||!m.route||m.outgoing&&(m.status===4||isChan(dest(m))))return'';const h=m.hops==null?'':m.hops===0?L('direct'):L`via ${m.hops} rptr.`;let s=m.route==='direct'?(h||L('routed')):!m.outgoing?(h||'flood'):m.status===3&&h?'flood, '+h:'flood';if(m.outgoing&&m.tries>1)s+=m.status===3?L` · attempt ${m.tries}`:` · ${m.tries}/3`;return s}
// Ticks of an outgoing message, as in messengers (legend: TICKS, shown on "Radio"): one — in the air; an orange one — no
// repeat heard for TICK_WAIT s; two — a repeater passed it on; two lilac — only ordinary nodes with relaying did (a mesh
// without repeaters); two green — the node confirmed a direct message. A repeater is told by its key hash in the echoes.
const TICK_WAIT=30,TICKS=[['sent','muted',L('Sent on air')],['failed','warn',L('No repeat heard: nobody passed it on')],['delivered','acc',L('A repeater passed it on')],['delivered','violet',L('Only regular nodes with relaying passed it on — a network without repeaters')],['delivered','ok',L('Delivered: the node confirmed (direct message)')]];
$('tickLegend').innerHTML=TICKS.map(t=>`<div class="tickrow">${ic(t[0],t[1])}<span>${t[2]}</span></div>`).join('')+`<p class="small faint" style="margin:6px 0 0">${L`Orange — no repeat after ${TICK_WAIT} s. The node itself hears the repeat: if nobody nearby passes it on, there will be no repeat even when the message arrived. How many times and who repeated it — in “Packet path”: tap the message time.`}</p>`;
function relayedByNodesOnly(m){const e=m.echoes||[];return e.length>0&&e.every(x=>{const h=String(x.hash).toLowerCase(),ps=peers.filter(p=>String(p.public_key||'').toLowerCase().startsWith(h));return ps.length>0&&ps.every(p=>p.type===1)})}
function tick(m){const s=m.status,flood=isChan(dest(m))||m.route==='flood';
 return m.local&&!s?['queued','faint',L('Sending to the device')]:s===1?['sent','faint',L('The device took it, waiting for the air')]:s===4?['failed','bad',m.outgoing&&!isChan(dest(m))?(m.heard?L('Not confirmed: passed on, no reply from the node'):L('Not confirmed: no repeater heard it, out of range?')):L('Not confirmed')]:s===3?TICKS[4]:m.heard?TICKS[relayedByNodesOnly(m)?3:2]:s===2?TICKS[flood&&m.time&&deviceNow()-m.time>=TICK_WAIT?1:0]:null}
function statusMark(m){const t=tick(m);return t?`<span title="${t[2]}${m.heard&&m.status!==4?L` · repeats: ${m.heard}`:''}">${ic(t[0],t[1])}</span>`:''}
// Opening a chat, as in Telegram: at the first unread message (marked "New messages"), else where it was
// left (the message at the top, kept per chat), else at the end; the round button returns to the end.
let chatOpen=null,chatNewKey='',chatSeenAt=0,chatPos=store('chatpos')||{}; // chatSeenAt: newest message seen at the end; newer ones count on the button
const hudHeight=()=>(document.querySelector('.hud')?.offsetHeight||56)+8;
function saveChatPos(){const near=document.documentElement.scrollHeight-window.scrollY-window.innerHeight<120;
 const b=near?null:[...$('messages').querySelectorAll('.bubble[data-i]')].find(b=>b.getBoundingClientRect().bottom>hudHeight());
 if(b&&chatRows[b.dataset.i])chatPos[recipient]=msgKey(chatRows[b.dataset.i]);else delete chatPos[recipient];store('chatpos',chatPos)}
function placeChat(rows){const o=chatOpen;chatOpen=null;const i=chatNewKey?rows.findIndex(m=>msgKey(m)===chatNewKey):o?.pos?rows.findIndex(m=>msgKey(m)===o.pos):-1;
 const el=i>=0&&$('messages').querySelector(chatNewKey?'.newmark':`.bubble[data-i="${i}"]`);
 window.scrollTo(0,el?el.getBoundingClientRect().top+window.scrollY-hudHeight():document.body.scrollHeight);updateToBottom()}
function updateToBottom(){if(route!=='chat')return;const gap=document.documentElement.scrollHeight-window.scrollY-window.innerHeight,b=$('toBottom');b.hidden=gap<300;
 if(gap<120)for(const m of chatRows)chatSeenAt=Math.max(chatSeenAt,m.time||0);
 if(b.hidden)return;const below=[...$('messages').querySelectorAll('.bubble[data-i]')].filter(e=>{const m=chatRows[e.dataset.i];return m&&!m.outgoing&&m.time>chatSeenAt&&e.getBoundingClientRect().top>window.innerHeight}).length;
 $('toBottomN').hidden=!below;$('toBottomN').textContent=below}
document.addEventListener('scroll',updateToBottom,{passive:true}); // viewport scrolling reaches the document
$('toBottom').onclick=()=>window.scrollTo({top:document.body.scrollHeight,behavior:'smooth'});
function renderChat(){
 const p=peer(recipient),c=chan(recipient);$('chatSub').textContent=isChan(recipient)?(chans&&!c?L('You are not in this channel'):c?.policy?.paused?L('Paused: new messages are not kept'):L`${c?.kind==='private'?L('Private'):L('Public')} channel · names not verified · no confirmations`):p?`${typeText(p.type)} · ${pathText(p)}${p.heard?' · '+ago(age(p)):''}`:L('Not in contacts');
 const readOnly=p?.type===3&&remoteInfo?.sessions?.find(s=>s.id===recipient)?.read_only; // the room ignores our posts
 $('text').placeholder=readOnly?L('Read only: log in with the room password on its card'):L('Message…');
 $('chatHint').textContent=L`✓ on air · ✓✓ passed on${isChan(recipient)?'':L(' or delivered')} · time — packet path`;
 const rows=history.filter(m=>matches(m,recipient)).concat(outbox.filter(m=>m.destination===recipient)),box=$('messages'),fingerprint=recipient+JSON.stringify(rows)+chans?.channels?.length+'|'+peers.length+'|'+rows.filter(m=>m.outgoing&&m.status===2&&!m.heard&&deviceNow()-m.time>=TICK_WAIT).length; // ticks turn red with time
 if(box.dataset.fingerprint!==fingerprint){const near=document.documentElement.scrollHeight-window.scrollY-window.innerHeight<120,first=!box.dataset.fingerprint;box.dataset.fingerprint=fingerprint;
  chatRows=rows;box.innerHTML=rows.length?rows.map((m,i)=>{const named=!m.outgoing&&(isChan(recipient)||peer(recipient)?.type===3),l=parseLink(m.text);return `${chatNewKey&&msgKey(m)===chatNewKey?`<div class="newmark">${L`New messages`}</div>`:''}<div class="bubble${m.outgoing?' out':''}" data-i="${i}">${named?`<span class="from" style="color:${lighten(hue(m.source))}">${esc(m.name)}</span>`:''}${l?inviteCard(m.text,l):messageText(m.text)}<div class="meta"${m.protocol===2?L` data-msg="${esc(msgKey(m))}" title="Packet path"`:''}>${m.outgoing&&m.status===4?`<span class="bad">${L`not confirmed`}</span>`:''}${routeText(m)?`<span class="faint">${routeText(m)}</span>`:''}<span>${stampText(m.time)}</span>${m.outgoing?statusMark(m):''}</div></div>`}).join(''):`<div class="empty">${L`${ic(isChan(recipient)?'hash':'chat')}No messages yet`}<small>${L`Type text and send`}</small></div>`;
  if(first)placeChat(rows);else if(near)window.scrollTo(0,document.body.scrollHeight);updateToBottom()}
 if(route==='chat')markRead();byteCount()}
function byteCount(){const n=bytes(replyPrefix()+$('text').value),l=messageLimit();$('byteCount').textContent=L`${n} / ${l} bytes`;$('byteCount').className='count '+(n>=l?'bad':n*10>=l*9?'warn':'');$('sendButton').disabled=!$('text').value.trim()||n>l;$('composeBox').classList.toggle('typing',n>0);return n}
// Replies: MeshCore has no reply field. In a channel the reply to another sender starts with the
// "@[Name] " mention of MeshCore apps; otherwise with a quote line "> start of the message".
function cutBytes(s,n){s=s.replace(/\s+/g,' ').trim();if(bytes(s)<=n)return s;while(bytes(s+'…')>n)s=[...s].slice(0,-1).join('');return s+'…'}
function replyPrefix(){const m=replyTo;if(!m)return'';return isChan(recipient)&&!m.outgoing?`@[${m.name}] `:`> ${cutBytes(m.text.replace(/^> [^\n]*\n/,''),40)}\n`}
function setReply(m){replyTo=m;$('replyBar').hidden=!m;if(m)$('replyText').innerHTML=`<b>${esc(m.outgoing?L('You'):m.name||nodeName(recipient))}</b> · ${esc(m.text.replace(/^> [^\n]*\n/,'').replace(/^@\[([^\]\n]{1,32})\]/,'@$1').replace(/\s+/g,' '))}`;byteCount()}
function messageText(t){const q=/^> ([^\n]*)\n/.exec(t);if(q)t=t.slice(q[0].length);
 return (q?`<span class="quote">${esc(q[1])}</span>`:'')+`<p>${esc(t).replace(/^@\[([^\]\n]{1,32})\]/,'<span class="mention">@$1</span>')}</p>`}
function startReply(m){if(!m)return;setReply(m);$('text').focus()}
// Swipe a bubble from right to left, as in Telegram; touches at the right edge belong to the system back gesture.
function swipeReply(box){let s=null;const pull=36,max=64;
 box.addEventListener('pointerdown',e=>{const b=e.target.closest('.bubble[data-i]');s=e.pointerType!=='mouse'&&b&&!e.target.closest('button,a')&&e.clientX<window.innerWidth-32?{b,m:chatRows[b.dataset.i],id:e.pointerId,x:e.clientX,y:e.clientY,dx:0,on:false}:null});
 box.addEventListener('pointermove',e=>{if(!s||e.pointerId!==s.id)return;const dx=s.x-e.clientX,dy=Math.abs(e.clientY-s.y);
  if(!s.on){if(dy>10&&dy>dx){s=null;return}if(dx<10||dx<dy*1.5)return;s.on=true}
  s.dx=Math.max(0,Math.min(max,dx));s.b.style.transform=`translateX(${-s.dx}px)`;s.b.style.setProperty('--pull',Math.min(1,s.dx/pull));s.b.classList.toggle('armed',s.dx>=pull)});
 const end=e=>{if(!s||e.pointerId!==s.id)return;const {b,m,dx}=s,ok=e.type==='pointerup'&&dx>=pull;s=null;b.style.transition='transform .15s';b.style.transform='';b.style.removeProperty('--pull');b.classList.remove('armed');setTimeout(()=>b.style.transition='',160);if(ok)startReply(m)};
 box.addEventListener('pointerup',end);box.addEventListener('pointercancel',end);
 box.addEventListener('dblclick',e=>{const b=e.target.closest('.bubble[data-i]');if(b&&!e.target.closest('button,a')){getSelection()?.removeAllRanges();startReply(chatRows[b.dataset.i])}})}
function autosize(){const t=$('text');t.style.height='auto';t.style.height=Math.min(120,t.scrollHeight)+'px'}
// Sending, as in messengers: the bubble appears at once with a clock (the phone or browser still holds it) and gets
// its grey tick when the device has taken the message; the device's own copy replaces it at the first history read
// that starts after that. Over BLE a full refresh takes seconds, so the page does not wait for it. Sends keep their order.
let outbox=[],sendChain=Promise.resolve(),refreshAgain=false;
function send(){if(!$('text').value.trim())return;const text=replyPrefix()+$('text').value;if(byteCount()>messageLimit()){notify(L`UTF-8 byte limit: ${messageLimit()}`,'warn');return}
 const to=recipient,draft=$('text').value,reply=replyTo,m={local:true,outgoing:true,destination:to,text,time:Math.floor(deviceNow()),status:0};
 outbox.push(m);$('text').value='';drafts.delete(to);setReply(null);autosize();render();window.scrollTo(0,document.body.scrollHeight);
 sendChain=sendChain.then(async()=>{try{await request('/api/send',{to,text});m.status=1;m.okAt=Date.now();refreshSoon()}
  catch(e){outbox=outbox.filter(x=>x!==m);notify(e.message.startsWith('ERR')?L('Not sent: text, queue or radio'):e.message,'bad');
   if(route==='chat'&&recipient===to&&!$('text').value.trim()){$('text').value=draft;setReply(reply);autosize()}else if(!drafts.get(to))drafts.set(to,draft)} // the text is not lost
  finally{if(route==='chat'||route==='chats')render()}})}
function refreshSoon(){if(refreshing)refreshAgain=true;else refresh()}

// Channels: joining by hashtag, link (QR), key or a new random key; the channel page with its QR code and invitations.
const chanKind=c=>c?.kind==='public'?L('Public MeshCore channel'):c?.kind==='private'?L('Private channel'):L('Public channel (hashtag)');
function setHtml(el,h){if(el._h!==h){el._h=h;el.innerHTML=h}}
// "#name" as the device derives it (channels::hashtag): no leading '#' or spaces, Latin in lower case, up to 30 bytes.
function hashtag(raw){const s=String(raw).trim().replace(/^#+/,'').replace(/\s/g,'').replace(/[A-Z]/g,c=>c.toLowerCase());return s&&bytes(s)<=30&&!/[\x00-\x1f\x7f]/.test(s)?'#'+s:''}
// meshcore://channel/add?name=…&secret=<32 hex> anywhere in a text (an invitation is a direct message with the link).
function parseLink(text){text=String(text||'');const at=text.toLowerCase().indexOf('meshcore://channel/add?');if(at<0)return null;const link=text.slice(at).split(/\s/)[0],p={};
 for(const kv of link.slice(link.indexOf('?')+1).split('&')){const e=kv.indexOf('=');if(e>0)try{p[kv.slice(0,e)]=decodeURIComponent(kv.slice(e+1).replace(/\+/g,' '))}catch{}}
 return /^[0-9a-f]{32}$/i.test(p.secret)?{link,name:(p.name||'').trim()||'Channel',secret:p.secret.toLowerCase(),region:(p.region_scope||'').trim()}:null}
// A joined channel with this key; without links (private keys over the home network) by name.
function joinedBy(l){return chans?.channels?.find(c=>{const k=parseLink(c.link);return k?k.secret===l.secret:c.name===l.name})}
function inviteCard(text,l){const c=joinedBy(l),rest=text.replace(l.link,'').trim();return `${rest?`<p>${esc(rest)}</p>`:''}<div class="inv">${ic(l.name.startsWith('#')?'hash':'lock','acc')}<b>${L`Invitation to channel “${esc(l.name)}”`}</b><button class="btn${c?'':' primary'}" data-join="${esc(c?c.id:l.link)}">${c?L('Open'):L('Join')}</button></div><span class="mono">${esc(l.link)}</span>`}
async function loadChans(){try{const c=await request('/api/channels');if(c&&Array.isArray(c.channels))chans=c}catch{}}
async function chanDo(body){const r=await request('/api/channels',body);if(typeof r==='string'&&r.startsWith('ERR'))throw Error(r);return r}
function chanError(e){const m=String(e.message),k=(m.match(/^ERR (\w+)/)||[])[1];return {full:L`At most ${chans?.max||8} channels including Public: delete one you don't need`,name:L('Name: 1 to 31 bytes of UTF-8, hashtag up to 30'),key:L('Key: 32 hex digits or base64 of 16 bytes'),link:L('Link not recognized: needs meshcore://channel/add?name=…&secret=…'),mode:L('Channels work in normal mode with working radio'),storage:L('Channel not saved: device memory error'),public:L('Public cannot be deleted'),busy:L('A message is being sent to the channel, try again later'),long:L('Channel name too long for an invitation'),send:L('Not sent: unknown contact, queue full or radio off'),unknown:L('Channel not found'),node:L('Invalid contact')}[k]||m.replace(/^ERR\s*/,L('Failed: '))}
async function chanAdd(body,info){try{const r=await chanDo({action:'add',...body}),id=String(r).split(' ')[3];notify(/exists/.test(r)?L('You are already in this channel'):L('Channel added'),'ok');await loadChans();go((info?'chinfo/':'chat/')+id)}catch(e){notify(chanError(e),'bad')}}
// The device checks a hashtag against stored packets of channels this node has not joined.
function probe(input,out){clearTimeout(probeTimer);const tag=hashtag(input.value);out.textContent='';if(!tag)return;
 probeTimer=setTimeout(async()=>{try{const r=await chanDo({action:'probe',hashtag:tag});if(hashtag(input.value)!==tag)return;
  out.innerHTML=`${L`Channel`} <b>${esc(r.name)}</b> ${L`· hash ${esc(r.hash)}`}`+(r.joined?` · <span class="acc">${L`you're already in it`}</span>`:r.opened?` · <span class="ok">${L`on air: ${plural(r.opened,'{n} message','{n} messages')} of this channel`}</span>`:r.samples?L(' · not found in heard packets'):'')}catch{}},500)}
function renderAddCh(){const c=chans||{channels:[],heard:[],max:8},heard=c.heard||[],full=c.channels.length>=c.max;
 for(const b of document.querySelectorAll('[data-chtab]'))b.classList.toggle('on',b.dataset.chtab===chTab);
 for(const f of document.querySelectorAll('[data-chform]'))f.hidden=f.dataset.chform!==chTab;
 for(const b of document.querySelectorAll('#p-addch .primary'))b.disabled=full;
 $('chCount').textContent=L`Channels: ${c.channels.length} of ${c.max}, including Public`+(full?L('. Delete one you don\'t need to add a new one'):'');
 $('chHeard').innerHTML=heard.length?heard.map(x=>`<div class="row"><span class="av" style="background:var(--bg);color:var(--dim)">${ic(x.name?'hash':'lock')}</span><span class="main"><b>${esc(x.name||L`Hash ${x.hash}`)}</b><small>${plural(x.packets,'{n} packet','{n} packets')} · ${x.age==null?L('saved'):ago(x.age)}${x.rssi?` · ${x.rssi} dBm`:''}${x.name?'':L(' · name and key unknown')}</small></span>${x.name?`<button class="btn primary" data-chjoin="${esc(x.name)}"${full?' disabled':''}>${L`Join`}</button>`:''}</div>`).join(''):`<p class="small faint" style="margin:4px">${L`No other channels heard yet`}</p>`}
const qrSvgs={};
function qrSvg(text){if(qrSvgs[text])return qrSvgs[text];const q=qrCode(text);if(!q)return'';let d='';
 for(let y=0;y<q.n;y++)for(let x=0;x<q.n;){let k=0;while(x+k<q.n&&q.m[y*q.n+x+k])k++;if(k){d+=`M${x} ${y}h${k}v1h-${k}z`;x+=k}else x++}
 return qrSvgs[text]=`<svg viewBox="-4 -4 ${q.n+8} ${q.n+8}" shape-rendering="crispEdges" role="img" aria-label="${L('Channel QR code')}"><path d="${d}"/></svg>`}
// The path of a message (/api/messages: path, snr, rssi, heard, echoes): the repeaters by their key hashes,
// named from the device's contacts; a hash fits several nodes or none (a repeater it has not heard).
const msgKey=m=>`${m.source}.${m.session}.${m.id}`;
function fullStamp(at){const d=local(at);return d?`${two(d.getUTCDate())}.${two(d.getUTCMonth()+1)}.${d.getUTCFullYear()} ${hourText(d.getUTCHours(),d.getUTCMinutes(),d.getUTCSeconds())}`:L('clock was not set')}
// Only repeaters and rooms pass packets on: a chat node with the same hash is not one of them.
const hashMatch=(hash,f)=>peers.filter(p=>(p.public_key||'').toUpperCase().startsWith(hash.toUpperCase())&&f(p.type));
const hashNodes=hash=>hashMatch(hash,t=>t===2||t===3);
function km(a,b){const r=Math.PI/180,x=Math.sin((b.latitude-a.latitude)*r/2)**2+Math.cos(a.latitude*r)*Math.cos(b.latitude*r)*Math.sin((b.longitude-a.longitude)*r/2)**2,m=12742000*Math.atan2(Math.sqrt(x),Math.sqrt(1-x));return lengthText(m)}
const snrText=(snr,rssi)=>`<span class="${snr>=0?'ok':snr>=-7?'warn':'bad'}">${L`SNR ${+Number(snr).toFixed(2)} dB`}</span>${rssi<0?` · ${rssi} dBm`:''}`; // 0: the transceiver gave no RSSI (a very strong signal on the V4)
function hopRow(hash,n,extra,prev){const ps=hashNodes(hash),p=ps.length===1?ps[0]:null;
 const where=p?.position?`${p.latitude.toFixed(5)}, ${p.longitude.toFixed(5)}${prev?.position?L` · ${km(prev,p)} from previous`:''}`:p?L('no location data'):ps.length>1?L`hash matches: ${ps.map(x=>esc(x.name)).join(', ')}`:(c=>c.length?L`chat node ${c.map(x=>esc(x.name)).join(', ')} has the same hash: it may have relayed if relaying is on`:L('not among repeaters in the device contacts'))(hashMatch(hash,t=>t!==2&&t!==3));
 return {node:p,html:`<${p?`button data-go="node/${encodeURIComponent(p.id)}"`:'div'} class="row">${avatar(p?.id||hash,p?.name||'?',p?.type||2)}${n?`<span class="hopn">${n}</span>`:''}<span class="main"><b>${p?esc(p.name):ps.length>1?L`One of ${ps.length} nodes`:L('Unknown repeater')}</b><small class="mono">${hash}</small><small>${where}</small>${extra?`<small>${extra}</small>`:''}</span></${p?'button':'div'}>`}}
function renderMsg(){const m=history.find(x=>msgKey(x)===param),el=$('msgCard');if(!m){setHtml(el,`<div class="empty">${L`${ic('chat')}The message is no longer in history`}<small>${L`The device keeps the last 64`}</small></div>`);return}
 const to=dest(m),incoming=!m.outgoing,size=m.path_len!=null?(m.path_len>>6)+1:1,count=m.path_len!=null?m.path_len&63:0,hashes=(m.path||'').match(new RegExp(`.{${size*2}}`,'g'))||[],hops=m.hops??(m.path_len!=null?count:null);
 const route=m.route==='direct'?(incoming?L('routed (direct)'):L('via known route (direct)')):m.route==='flood'?L('flood — via all repeaters'):'—';
 const rows=[[incoming?L('Sender'):L('Sender'),'<b>'+(incoming?esc(m.name):L('You'))+'</b>'],[L('To'),esc(isChan(to)?L`channel ${nodeName(to)}`:to===status.node?L('you'):nodeName(to))]];
 // A sender without a set clock stamps the MeshCore floor (1 January 2025) plus its uptime.
 if(incoming&&m.session>1700000000)rows.push([L('Packet time'),m.session<1735776000?L('sender\'s clock not set'):`${fullStamp(m.session)} <span class="faint">${L`(sender's clock)`}</span>`]);
 rows.push([incoming?L('Received'):L('Created'),fullStamp(m.time)]);
 if(m.outgoing){const t=tick(m);rows.push([L('Status'),t?`<span class="${t[1]}">${ic(t[0])} ${esc(t[2])}</span>`:'—'])}
 rows.push([L('Route'),route]);if(m.outgoing&&m.tries&&!isChan(to))rows.push([L('Attempts'),L`${m.tries} of 3`]);
 if(incoming||hops!=null)rows.push([L('Path'),hops==null?L('unknown'):hops===0?L('direct, no repeaters'):plural(hops,'{n} hop','{n} hops')]);
 if(m.snr!=null)rows.push([L('Signal'),snrText(m.snr,m.rssi)+(hops?` <span class="faint">${L`(last hop)`}</span>`:'')]);
 if(m.heard!=null||m.route==='flood')rows.push([incoming?L('Copies heard'):L('Repeats heard'),String(m.heard||0)]);
 let h=`<div class="card pad"><div style="display:flex;justify-content:space-between;align-items:center;margin-bottom:4px"><b class="small muted">${L`MESSAGE DETAILS`}</b>${hops!=null?`<span class="small faint">→ ${hops?plural(hops,'{n} hop','{n} hops'):L('direct')}</span>`:''}</div>${rows.map(([a,b])=>`<div class="detail"><span>${a}</span><span>${b}</span></div>`).join('')}</div>`;
 if(hashes.length){let prev=null;const items=hashes.map((x,i)=>{const r=hopRow(x,i+1,incoming&&i===hashes.length-1&&m.snr!=null?L`heard by you: ${snrText(m.snr,m.rssi)}`:'',prev);prev=r.node;return r.html});
  h+=`<h3>${incoming?L('Hops via repeaters'):m.status===3&&m.route==='flood'?L('Route to the recipient (returned with the confirmation)'):L('Route to the recipient')}</h3><div class="list hops path">${items.join('')}</div>`;
  if(count>hashes.length)h+=`<p class="small faint" style="margin:4px">${L`${count-hashes.length} more not saved: the first 24 bytes of the path are kept`}</p>`}
 else if(incoming&&m.route==='direct')h+=`<p class="small muted" style="margin:12px 4px">${L`A routed packet arrives without a list of repeaters: each removes itself from the path. Only the hop count of the known route is visible.`}</p>`;
 else if(incoming&&hops===0)h+=`<p class="small muted" style="margin:12px 4px">${L`The packet was heard directly from the sender, without repeaters.`}</p>`;
 if(m.echoes?.length)h+=`<h3>${incoming?L('Other copies'):L('Heard from repeaters')}</h3><div class="list hops">${m.echoes.map(e=>hopRow(e.hash,0,snrText(e.snr)).html).join('')}</div>`;
 else if(m.outgoing&&m.route==='flood'&&m.status>=2)h+=`<p class="small muted" style="margin:12px 4px">${L`The device has not yet heard repeaters repeat this message.`}</p>`;
 h+=msgActions(m);
 if(incoming&&isChan(to)){if(blocked===null)loadBlocked();h+=`<div class="btns" style="margin-top:10px"><button class="btn" data-blockname="${esc(m.name)}">${blockIndex(null,m.name)>=0?L('Unblock sender'):L('Block sender')}</button></div><p class="small faint" style="margin:6px 4px">${L`Channel posts carry only a name: blocking drops every post under this name on this device.`}</p>`}
 h+=`<p class="small faint" style="margin:12px 4px">${(size>1?L`Repeaters are identified by ${size} bytes of their key among the device contacts (up to 24 nodes); others are shown as unknown.`:L`Repeaters are identified by the first byte of their key among the device contacts (up to 24 nodes); others are shown as unknown.`)}</p>`;
 setHtml(el,h)}
// A message's path for the map (as the M9's "Show path on map"): the sender, the repeaters by their hashes and the
// receiver in the order the packet travelled (this device receives an incoming message and sends its own), then the
// repeaters of other copies or passing ours on. A stop is on the map only when one node fits its hash and shared a
// position; located counts the stops on the map other than this device.
function msgPath(m){const incoming=!m.outgoing,to=dest(m),size=m.path_len!=null?(m.path_len>>6)+1:1,hashes=(m.path||'').match(new RegExp(`.{${size*2}}`,'g'))||[],stops=[];let located=0;
 const fits=hash=>{const ps=hashNodes(hash);return ps.length===1?ps[0]:null},named=name=>{const ps=peers.filter(p=>p.name===name);return ps.length===1?ps[0]:null};
 const add=(kind,p,hop,self)=>{const s={kind,hop,self,name:self?L('You'):p?.name||''};if(self&&status.gps_fix&&!standaloneMode){s.lat=status.latitude;s.lon=status.longitude}else if(p?.position){s.lat=p.latitude;s.lon=p.longitude;located++}stops.push(s)};
 const other=isChan(to)?(incoming?named(m.name):null):peer(incoming?m.source:to);
 if(incoming)add('sender',other);else add('sender',null,0,true);
 hashes.forEach((h,i)=>add('hop',fits(h),i+1));
 if(incoming)add('receiver',null,0,true);else if(!isChan(to))add('receiver',other);
 for(const e of m.echoes||[])add('echo',fits(e.hash));
 const hops=stops.filter(s=>s.kind==='hop');return{key:msgKey(m),stops,located,hops:hops.length,hopsLocated:hops.filter(s=>s.lat!=null).length}}
// A message's actions, as the M9's message menu: reply, copy into the composer or the clipboard, send an own settled
// message once more as a new one, and delete it from this device (a second tap; one still being sent stays).
let msgArmed='';
const msgChat=m=>{const d=dest(m);return isChan(d)||m.outgoing?d:m.source};
function msgActions(m){const settled=m.status===3||m.status===4||(m.status===2&&isChan(dest(m))),k=msgKey(m),acts=[];
 if(!m.outgoing)acts.push(['reply',L('Reply'),'primary']);
 if(msgPath(m).located)acts.push(['map',L('Show path on map'),'']);
 acts.push(['compose',L('Copy into message'),''],['copy',L('Copy text'),'']);
 if(m.outgoing&&settled)acts.push(['resend',L('Send again'),'']);
 acts.push(['delete',msgArmed===k?L('Delete?'):L('Delete'),'danger'+(msgArmed===k?' armed':'')]);
 return `<div class="btns" style="margin-top:10px">${acts.map(([a,t,c])=>`<button class="btn ${c}" data-msgact="${a}">${t}</button>`).join('')}</div>`}
async function msgAction(a){const m=history.find(x=>msgKey(x)===param);if(!m)return;const k=msgKey(m),chat=msgChat(m);if(a!=='delete')msgArmed='';
 if(a==='copy'){copyText(m.text,L('Message copied'));return}
 if(a==='map'){mapPath=msgPath(m);mapFit(false,mapPath.stops.filter(s=>s.lat!=null).map(s=>[s.lat,s.lon]));go('map/path');return}
 if(a==='reply'||a==='compose'){go('chat/'+encodeURIComponent(chat));if(a==='reply')startReply(m);else{$('text').value=m.text;autosize();byteCount();$('text').focus()}return}
 if(a==='resend'){try{await request('/api/send',{to:chat,text:m.text});notify(L('Message queued'),'ok');refreshSoon();go('chat/'+encodeURIComponent(chat))}catch(e){notify(e.message.startsWith('ERR')?L('Not sent: text, queue or radio'):e.message,'bad')}return}
 if(msgArmed!==k){msgArmed=k;notify(L('Tap again to delete the message from this device'),'warn');renderMsg();return}
 msgArmed='';try{await command(`message delete ${m.source} ${m.session} ${m.id}`);notify(L('Message deleted'),'ok');await refresh();go('chat/'+encodeURIComponent(chat))}catch(e){notify(e.message.includes('being sent')?L('A message being sent cannot be deleted'):e.message,'bad')}}
document.addEventListener('click',e=>{const b=e.target.closest('[data-msgact]');if(b)msgAction(b.dataset.msgact)});
function renderChanInfo(){const c=chan(param),el=$('chanCard');if(!c){setHtml(el,`<div class="empty">${L`${ic('hash')}Channel not on the device`}</div>`);return}
 const pub=c.kind==='public',stage=deleteArmed===c.id+1?1:deleteArmed===c.id+2?2:0,contacts=peers.filter(p=>p.type===1);
 let h=`<div class="head">${avatar(c.id,c.name,0,52)}<div><span class="big">${esc(c.name)}</span><span class="small muted">${chanKind(c)}</span></div></div><div class="card" style="padding:0 12px">${[[L('Key'),pub?L('known to all nodes'):c.kind==='hashtag'?L('from the channel name'):L('random')],[L('Hash in packets'),c.hash],[L('Messages'),history.filter(m=>matches(m,c.id)).length],['ID',c.id]].map(([a,b])=>`<div class="detail"><span>${a}</span><span>${esc(b)}</span></div>`).join('')}</div><div class="card" style="padding:4px 0;margin-top:10px">${alertRow(c.id)}${c.policy?.paused===undefined?'':`<div class="set"><span class="name">${L`Pause channel`}<small>${L`Stays in the list; the device drops its new messages`}</small></span><button type="button" class="sw${c.policy.paused?' on':''}" data-chpause="${c.policy.paused?0:1}" role="switch" aria-checked="${!!c.policy.paused}" aria-label="${L`Pause channel`}"></button></div>`}</div>`;
 const policy=c.policy||{};h+=`<h3>${L`Channel history`}</h3><div class="card pad">${[['priority',L('Priority'),[[0,L('Low')],[1,L('Normal')],[2,L('High')]]],['device_limit',L('On device'),[[0,L('Automatic')],[8,L('8 messages')],[16,L('16 messages')]]]].map(([key,label,options])=>`<label>${label}<select data-chpolicy="${key}" data-channel="${esc(c.id)}">${options.map(([value,name])=>`<option value="${value}" ${(policy[key]??(key==='priority'?1:0))===value?'selected':''}>${name}</option>`).join('')}</select></label>`).join('')}<p class="small faint">${L`Every chat keeps up to 64 messages of its own; “Automatic” keeps 16 for a low-priority channel. A new message replaces the oldest of the same chat.`}</p></div>`;

 if(c.policy){const modes=[[3,L('General settings')],[0,L('Off')],[1,L('All messages')],[2,L('Mentions')]];h+=`<h3>${L`Board notifications`}</h3><div class="card" style="padding:4px 0">${[['led',L('LED')],['wake',L('Turn on screen')],['popup',L('Pop-up window')]].map(([k,n])=>`<div class="set"><span class="name">${n}</span><select data-chpolicy="${k}" data-channel="${c.id}">${modes.map(([v,n])=>`<option value="${v}"${c.policy[k]===v?' selected':''}>${n}</option>`).join('')}</select></div>`).join('')}</div>`;}
 if(c.region!==undefined){fillRegionNames();const def=chans?.region;
  h+=`<h3>${L`Region`}</h3><div class="card pad"><p class="small muted" style="margin:0 0 8px">${L`Channel messages carry this region: repeaters with regions relay them only within it. Empty — default region from radio settings (${def?esc(def):L('none')}), * — no region.`}</p><div style="display:flex;gap:8px"><input id="chRegion" list="regionNames" value="${esc(c.region)}" maxlength="30" autocomplete="off" autocapitalize="none" spellcheck="false" placeholder="${L('default')}" style="flex:1;min-width:0"><button class="btn" data-chregion="1">${L`Save`}</button></div></div>`}
 h+=c.link?`<h3>${L`QR code and link`}</h3><div class="card pad"><div class="qrbox">${qrSvg(c.link)}</div><p class="mono" style="margin:0 0 8px">${esc(c.link)}</p><button class="btn save" style="margin:0" data-copy="${esc(c.link)}">${L`Copy link`}</button><p class="small muted" style="margin:8px 0 0">${L`${c.kind==='private'?`<span class="warn">${L`The code and link contain the key: show them only to members.`}</span> `:''}Scan the code in MeshCore or in the Murmur app to add the channel.`}</p></div>`
  :`<h3>${L`Key`}</h3><div class="card pad small muted">${L`${ic('lock','warn')} The private channel key is shown only via the device access point or in the app: on a home network the page is sent unencrypted.`}</div>`;
 if(!pub)h+=`<h3>${L`Invite a contact`}</h3><p class="small muted" style="margin:0 4px 6px">${L`A direct message with the channel link${c.kind==='private'?L(' and its key'):''}; in Murmur it will have a “Join” button.`}</p><div class="list">${contacts.length?contacts.map(p=>`<div class="row">${avatar(p.id,p.name,p.type)}<span class="main"><b>${esc(p.name)}</b><small>${pathText(p)}</small></span><button class="btn" data-chinv="${p.id}">${L`Invite`}</button></div>`).join(''):`<p class="small faint" style="margin:4px">${L`Contacts appear after node adverts`}</p>`}</div>
  <div class="btns" style="margin-top:14px"><button class="btn danger${stage?' armed':''}" data-chdel="1">${[L('Delete channel'),L('Delete? History will remain'),L`Really delete “${esc(c.name)}”`][stage]}</button></div>`;
 const typing=document.activeElement?.id==='chRegion'?document.activeElement.value:null;
 setHtml(el,h);if(typing!==null&&document.activeElement?.id!=='chRegion'){const i=$('chRegion');if(i){i.value=typing;i.focus()}}}
async function copyText(t,done=L('Link copied')){try{await navigator.clipboard.writeText(t)}catch{const a=document.createElement('textarea');a.value=t;document.body.append(a);a.select();document.execCommand('copy');a.remove()}notify(done,'ok')}
async function chanClick(d){
 if(d.chtab){chTab=d.chtab;renderAddCh();return}
 if(d.chjoin){chanAdd({hashtag:d.chjoin});return}
 if(d.join){if(d.join.startsWith('meshcore'))chanAdd({link:d.join});else go('chat/'+d.join);return}
 if(d.copy){copyText(d.copy);return}
 const c=chan(param);if(!c)return;
 if(d.chpause){const on=d.chpause==='1';try{await chanDo({action:'policy',channel:c.id,paused:on?1:0});notify(on?L('Channel paused'):L('Channel resumed'),'ok');await loadChans();renderChanInfo()}catch(e){notify(chanError(e),'bad')}return}
 if(d.chregion){try{await chanDo({action:'region',channel:c.id,region:$('chRegion').value.trim()});notify(L('Channel region saved'),'ok');await loadChans();renderChanInfo()}catch(e){notify(/^ERR region/.test(e.message)?L`${REGION_RULE}; * — no region`:chanError(e),'bad')}return}
 if(d.chinv){try{await chanDo({action:'invite',channel:c.id,to:d.chinv});notify(L`Invitation sent: ${nodeName(d.chinv)}`,'ok');await refresh()}catch(e){notify(chanError(e),'bad')}return}
 const s=deleteArmed===c.id+1?1:deleteArmed===c.id+2?2:0;
 if(s<2){const a=deleteArmed=c.id+(s+1);notify(s?L('Tap again to delete the channel'):L('Deleting channel: confirm twice more'),'warn');setTimeout(()=>{if(deleteArmed===a){deleteArmed='';render()}},5000);renderChanInfo();return}
 deleteArmed='';try{await chanDo({action:'remove',channel:c.id});notify(L('Channel deleted; history remains and returns if you join again'),'ok');await loadChans();go('chats')}catch(e){notify(chanError(e),'bad')}}
// QR code of a channel link: channels::qr() of src/mesh/Channels.cpp, module for module (byte mode, level M, versions 1-10).
function qrCode(text){
 const d=new TextEncoder().encode(text),len=d.length,EC=[0,10,16,26,18,24,16,18,22,22,26],BL=[0,1,1,1,2,2,4,4,4,5,5],abs=Math.abs,max=Math.max;
 const rawBits=v=>{let n=(16*v+128)*v+64;if(v>=2){const a=(v/7|0)+2;n-=(25*a-10)*a-55;if(v>=7)n-=36}return n};
 let v=1;for(;v<=10&&4+(v<10?8:16)+len*8>((rawBits(v)>>3)-EC[v]*BL[v])*8;v++);if(v>10)return null;
 const n=v*4+17,raw=rawBits(v)>>3,ecc=EC[v],blocks=BL[v],dataLen=raw-ecc*blocks,data=new Uint8Array(raw),m=new Uint8Array(n*n),fn=new Uint8Array(n*n);
 let bit=0;const push=(x,k)=>{while(k--){if(x>>k&1)data[bit>>3]|=128>>(bit&7);bit++}};
 push(4,4);push(len,v<10?8:16);d.forEach(b=>push(b,8));push(0,Math.min(4,dataLen*8-bit));bit=bit+7&~7;for(let pad=236;bit<dataLen*8;pad^=253)push(pad,8);
 const mul=(x,y)=>{let z=0;for(let i=7;i>=0;i--){z=z<<1^(z>>7)*285;z^=(y>>i&1)*x}return z},div=new Uint8Array(ecc);div[ecc-1]=1;
 for(let i=0,root=1;i<ecc;i++,root=mul(root,2))for(let j=0;j<ecc;j++){div[j]=mul(div[j],root);if(j+1<ecc)div[j]^=div[j+1]}
 const shortBlocks=blocks-raw%blocks,shortLen=raw/blocks|0,parts=[],all=[];
 for(let b=0,at=0;b<blocks;b++){const k=shortLen-ecc+(b<shortBlocks?0:1),r=new Uint8Array(ecc),part=data.slice(at,at+k);
  for(const x of part){const f=x^r[0];r.copyWithin(0,1);r[ecc-1]=0;for(let j=0;j<ecc;j++)r[j]^=mul(div[j],f)}parts.push([part,r]);at+=k}
 for(let i=0;i<=shortLen-ecc;i++)for(const [p] of parts)if(i<p.length)all.push(p[i]);
 for(let i=0;i<ecc;i++)for(const [,r] of parts)all.push(r[i]);
 const get=(x,y)=>m[y*n+x],set=(x,y,on)=>{m[y*n+x]=on;fn[y*n+x]=1};
 for(let i=0;i<n;i++){set(6,i,i%2==0);set(i,6,i%2==0)}
 for(const [cx,cy] of [[3,3],[n-4,3],[3,n-4]])for(let dy=-4;dy<=4;dy++)for(let dx=-4;dx<=4;dx++){const q=max(abs(dx),abs(dy)),x=cx+dx,y=cy+dy;if(x>=0&&x<n&&y>=0&&y<n)set(x,y,q!=2&&q!=4)}
 if(v>=2){const count=(v/7|0)+2,step=((v*4+count*2+1)/(count*2-2)|0)*2,pos=[6];for(let i=count-1,p=n-7;i>=1;i--,p-=step)pos[i]=p;
  for(let i=0;i<count;i++)for(let j=0;j<count;j++)if(!(!i&&!j||!i&&j==count-1||i==count-1&&!j))for(let dy=-2;dy<=2;dy++)for(let dx=-2;dx<=2;dx++)set(pos[i]+dx,pos[j]+dy,max(abs(dx),abs(dy))!=1)}
 const format=mask=>{let rem=mask;for(let i=0;i<10;i++)rem=rem<<1^(rem>>9)*1335;const bits=(mask<<10|rem)^21522,b=i=>bits>>i&1;
  for(let i=0;i<=5;i++)set(8,i,b(i));set(8,7,b(6));set(8,8,b(7));set(7,8,b(8));for(let i=9;i<15;i++)set(14-i,8,b(i));
  for(let i=0;i<8;i++)set(n-1-i,8,b(i));for(let i=8;i<15;i++)set(8,n-15+i,b(i));set(8,n-8,1)};
 format(0);
 if(v>=7){let rem=v;for(let i=0;i<12;i++)rem=rem<<1^(rem>>11)*7973;const bits=v<<12|rem;for(let i=0;i<18;i++){const on=bits>>i&1,a=n-11+i%3,b=i/3|0;set(a,b,on);set(b,a,on)}}
 for(let i=0,right=n-1;right>=1;right-=2){if(right==6)right=5;
  for(let vert=0;vert<n;vert++)for(let j=0;j<2;j++){const x=right-j,y=(right+1&2)==0?n-1-vert:vert;if(!fn[y*n+x]&&i<raw*8){m[y*n+x]=all[i>>3]>>7-(i&7)&1;i++}}}
 const masked=(k,x,y)=>[(x+y)%2,y%2,x%3,(x+y)%3,((x/3|0)+(y/2|0))%2,x*y%2+x*y%3,(x*y%2+x*y%3)%2,((x+y)%2+x*y%3)%2][k]==0;
 const apply=k=>{for(let y=0;y<n;y++)for(let x=0;x<n;x++)if(!fn[y*n+x]&&masked(k,x,y))m[y*n+x]^=1};
 const penalty=()=>{let p=0,dark=0;const at=(pass,a,b)=>pass?get(a,b):get(b,a);
  for(let pass=0;pass<2;pass++)for(let a=0;a<n;a++){let run=0,last=0,w=0;
   for(let b=0;b<n;b++){const c=at(pass,a,b);if(!pass&&c)dark++;if(b&&c==last){run++;if(run==5)p+=3;else if(run>5)p++}else{run=1;last=c}
    w=(w<<1|c)&2047;if(b>=10&&(w==93||w==1488))p+=40}
   for(let e=0;e<2;e++){let w=0;for(let k=0;k<7;k++)w=w<<1|at(pass,a,e?n-7+k:k);if(w==93){let clear=1;for(let k=0;k<4&&clear;k++)clear=!at(pass,a,e?n-8-k:7+k);if(clear)p+=40}}}
  for(let y=0;y+1<n;y++)for(let x=0;x+1<n;x++){const c=get(x,y);if(c==get(x+1,y)&&c==get(x,y+1)&&c==get(x+1,y+1))p+=3}
  return p+max(0,Math.floor((abs(dark*20-n*n*10)+n*n-1)/(n*n))-1)*10};
 let best=0,score=Infinity;for(let k=0;k<8;k++){apply(k);format(k);const s=penalty();if(s<score){score=s;best=k}apply(k)}
 apply(best);format(best);return {n,m}}

