// Checkers and sea battle with contacts (firmware "duel", src/games/duel/Duel.cpp, docs/games.md): no rating, just a game.
// The device keeps the games and sends every move or shot as a direct message; this page shows them, sends the
// player's moves and shots through /api/command and announces the other side's (compared with the previous list).
let duel=null,duelOk=null,duelAt=0,duelBusy=false,duelDetail=null,duelSel=null,duelPaths=null,duelAim='',duelArmed='',duelQuiet=false,duelColor=store('duel-color')??2;
const DUEL_KINDS={checkers:[L('Checkers'),'checkers','acc'],sea:[L('Sea battle'),'ship','info']},DUEL_PAGES=['games','checkers','sea','duel'];
const duelGame=id=>duel?.games.find(g=>g.id===id);
const duelHas=k=>!!duel&&(duel.kinds||[]).includes(k)&&hasModule(k);
const duelNeeds=g=>g.state==='invited'||g.my_turn||g.unseen||g.draw_offer==='theirs';
const duelWaiting=k=>duel?duel.games.filter(g=>(!k||g.kind===k)&&duelNeeds(g)).length:0;
const gamesWaiting=()=>(hasModule('chess')?chess.waiting||0:0)+duelWaiting();
const ckSq=n=>(n.charCodeAt(1)-49)*4+((n.charCodeAt(0)-97)>>1),ckPath=m=>String(m).split(/[-:]/); // a square name → its index among the 32 dark squares
const seaCell=n=>n?(+n.slice(1)-1)*10+n.charCodeAt(0)-97:-1;
function duelState(g){
 const sea=g.kind==='sea',r=g.result;
 if(g.state==='inviting')return L('Challenge sent, waiting for reply');
 if(g.state==='invited')return sea?L('Invites you to a sea battle'):L`Invites you to checkers: you play ${g.color==='white'?L('white'):L('black')}`;
 if(g.state==='playing'){if(sea)return g.aim?L`Shot at ${g.aim.toUpperCase()}: waiting for the answer`:g.my_turn?L('Your shot'):L('Opponent\'s shot');
  return g.draw_offer==='theirs'?L('Offers a draw'):g.my_turn?L('Your move'):L('Opponent\'s move')}
 if(g.reason==='declined')return L('Challenge declined');if(g.reason==='cancelled')return L('Game cancelled');
 const why={rules:sea?(r==='won'?L(': opponent\'s fleet sunk'):L(': your fleet sunk')):r==='won'?L(': the opponent cannot move'):L(': you cannot move'),resigned:r==='won'?L(': opponent resigned'):L(': you resigned'),agreed:L(' by agreement'),quiet:L(': 15 king moves without captures')}[g.reason]||'';
 return (r==='won'?L('Win'):r==='lost'?L('Loss'):L('Draw'))+why}
function duelTone(g){if(g.state==='over')return g.result==='won'?'ok':g.result==='lost'?'bad':'muted';return duelNeeds(g)?'acc':'muted'}
function duelTileText(k){const w=duelWaiting(k),n=duel?duel.games.filter(g=>g.kind===k&&g.state!=='over').length:0;return w?plural(w,'{n} awaiting move','{n} awaiting move'):n?plural(n,'{n} game','{n} games'):L('With contacts')}
// The games page: the quick counter, chess and checkers with contacts, solitaire, sea battle, the pet and dice (those
// this board has), as in the device's games folder (src/core/Apps.cpp).
function gameTiles(){
 const t=status.people_counter?[['people','tally','ok',L('Quick counter'),tallyTile()]]:[];if(hasModule('chess'))t.push(['chess','chess','',L('Chess'),chessTileText(),chess.waiting]);
 const duelTile=k=>duelHas(k)?[[k,DUEL_KINDS[k][1],DUEL_KINDS[k][2],DUEL_KINDS[k][0],duelTileText(k),duelWaiting(k)]]:[];
 return [...t,...duelTile('checkers'),['game','cards','warn',L('Solitaire'),gameDetail()],...duelTile('sea'),...petTile(),...diceTile()]}
function gamesTile(){const w=gamesWaiting(),n=gameTiles().filter(t=>t[0]!=='people').length;return ['games','games','violet',L('Games'),w?plural(w,'{n} awaiting move','{n} awaiting move'):plural(n,'{n} game','{n} games'),w]}
function renderGames(){$('gameTiles').innerHTML=tilesHtml(gameTiles());
 $('gamesNote').textContent=duelHas('checkers')||duelHas('sea')?L('Chess, checkers and sea battle are games with chat contacts over MeshCore direct messages. Checkers and sea battle have no rating or points, just play; the opponent needs Murmur.'):''}

// News: what changed for the player since the previous list (in the page's language, not the device's).
function duelNews(before,after){
 const out=[];let act=false,game='',any='';
 for(const g of after){const o=before.find(x=>x.id===g.id),n=g.name,was=out.length,sea=g.kind==='sea';
  if(!o){if(g.state==='invited'){out.push(sea?L`${n} invites you to a sea battle`:L`${n} invites you to checkers`);act=true;game=game||g.id}continue}
  if(sea){
   if(g.last_in&&g.last_in!==o.last_in){const c=g.last_in.toUpperCase();out.push(g.result==='lost'&&g.state==='over'?L`${n}: ${c} — fleet sunk, you lost`:g.ships_left<o.ships_left?L`${n}: ${c} — your ship sunk`:g.my_turn?L`${n}: ${c} — miss, your shot`:L`${n}: ${c} — hit`);act=act||g.my_turn||g.state==='over'} // their hit lets them shoot on: an alert only when the turn comes back
   else if(o.aim&&!g.aim&&g.last_out===o.aim){const c=o.aim.toUpperCase();out.push(g.result==='won'&&g.state==='over'?L`${c}: the whole fleet sunk, you won`:g.sunk>o.sunk?L`${c}: ship sunk! Shoot again`:g.my_turn?L`${c}: hit! Shoot again`:L`${c}: miss, opponent's shot`)}
   if(g.fair===false&&o.fair!==false)out.push(L`${n}: the fleet does not match the answers`)}
  else if(g.plies>o.plies&&lastByThem(g)){out.push(`${n}: ${g.last}`+(g.state==='over'?' — '+duelState(g).toLowerCase():L(' — your move')));act=true}
  if(o.state!=='over'&&g.state==='over'&&out.length===was)out.push(`${n}: ${duelState(g).toLowerCase()}`);
  if(o.state==='inviting'&&g.state==='playing'&&out.length===was){out.push(L`${n} accepted the challenge`+(g.my_turn?sea?L(' — your shot'):L(' — your move'):''));act=act||g.my_turn}
  if(!sea&&o.draw_offer!=='theirs'&&g.draw_offer==='theirs'&&g.state==='playing'){out.push(L`${n} offers a draw`);act=true}
  if(o.out_status!==4&&g.out_status===4)out.push(L`${n}: not confirmed, will retry automatically`);
  if(out.length>was){any=any||g.id;if(duelNeeds(g))game=game||g.id}}
 return {text:out.join(' · '),act,game:game||any}}
async function refreshDuel(quiet,draw=true){
 if(duelBusy)return;duelBusy=true;duelAt=Date.now();let next=null;
 try{next=await request('/api/duel')}catch{}finally{duelBusy=false}
 if(!next||!Array.isArray(next.games)){if(duel===null)duelOk=false;return} // firmware without the games (or a lost answer: the next poll)
 duelOk=true;
 if(duel&&!quiet&&!duelQuiet){const news=duelNews(duel.games,next.games),here=DUEL_PAGES.includes(route),g=next.games.find(x=>x.id===news.game),title=g?DUEL_KINDS[g.kind][0]:L('Games'),to=news.game?'duel/'+news.game:'games';
  if(news.text&&news.act&&alerts.chess){logAlert('chess',title,news.text,to,g?DUEL_KINDS[g.kind][1]:'games');systemAlert(title,news.text,to,'mm-duel')}
  if(news.text&&(alerts.chess||here)){notify(news.text,news.act?'accent':'muted');if(news.act)alertCue(false)}}
 duel=next;
 if(route==='duel'&&duelGame(param)){try{const d=await request('/api/duel?id='+param);duelDetail={...d,at:Date.now()}}catch{duelDetail=null}
  const g=duelGame(param);if(g?.unseen){g.unseen=false;command('duel seen '+param).catch(()=>{})}} // the open game is seen at once
 if(draw){if(route==='duel')renderDuel();else if(['games','checkers','sea','home'].includes(route))render();hud()}}
async function duelCommand(line,ok,tone='ok'){duelQuiet=true;try{const r=await command(line);if(ok)notify(ok,tone);return r}catch(e){notify(String(e.message).replace(/^ERR\s*/,L('Failed: ')),'bad');return null}finally{duelBusy=false;await refreshDuel(true);duelQuiet=false}}

// A list of one kind with the new game form: the colour (checkers) and the chat contacts.
function duelRow(g){const p=peer(g.peer),bad=g.out_status===4&&g.state!=='over',sea=g.kind==='sea';
 const more=sea?(g.state==='playing'?L` · ships ${g.ships_left}/10, sunk ${g.sunk}`:''):g.last&&g.state!=='invited'?' · '+g.last:'';
 return `<button class="row" data-go="duel/${g.id}">${avatar(g.peer,g.name,p?p.type:-1)}<span class="main"><b>${sea?'':`<span class="disc ${g.color[0]}"></span>`}${esc(g.name)}</b><small class="${bad?'bad':duelTone(g)}">${esc(bad?deliveryText(g):duelState(g)+more)}</small></span><span class="side"><span>${timeText(g.updated)}</span>${duelNeeds(g)?'<span class="pill">!</span>':''}</span></button>`}
function renderDuelList(kind){
 const v=$(kind==='sea'?'seaView':'ckView'),sea=kind==='sea';
 if(!duel){setHtml(v,`<div class="empty">${duelOk===false?L`${ic(DUEL_KINDS[kind][1])}This game is not in the device firmware`:L('Loading…')}</div>`);return}
 const rank=g=>duelNeeds(g)?0:g.state==='over'?2:1,games=duel.games.filter(g=>g.kind===kind).sort((a,b)=>rank(a)-rank(b)||(b.updated||0)-(a.updated||0));
 let h=games.length?`<div class="list">${games.map(duelRow).join('')}</div>`:`<div class="empty" style="padding:28px 16px">${L`${ic(DUEL_KINDS[kind][1])}No games yet`}<small>${sea?L('Challenge a chat contact below: the fleet places itself, the challenger shoots first.'):L('Choose a color and challenge a chat contact below.')}</small></div>`;
 h+=`<h3>${L('New game')}</h3>`;
 if(!sea)h+=`<div class="tabs">${[L('White'),L('Black'),L('Random')].map((n,i)=>`<button data-duelcolor="${i}" class="${i===duelColor?'on':''}">${i<2?`<span class="disc ${'wb'[i]}"></span>`:''}${n}</button>`).join('')}</div>`;
 const contacts=peers.filter(p=>p.type===1).sort((a,b)=>(b.heard?1:0)-(a.heard?1:0)||(a.heard?age(a)-age(b):0));
 h+=contacts.length?`<div class="list">${contacts.map(p=>`<button class="row" data-duelinvite="${p.id} ${kind}">${avatar(p.id,p.name,1)}<span class="main"><b>${esc(p.name)}</b><small>${p.heard?(age(p)<60?L('now'):L`${ago(age(p))} ago`)+' · ':''}${pathText(p)}</small></span><span class="side acc">${L`Challenge ${ic('next')}`}</span></button>`).join('')}</div>`
  :`<p class="small muted" style="margin:8px 4px">${L`No chat contacts yet: advertise ${L('the node in “Nodes”')} and wait for the opponent's advert.`}</p>`;
 h+=`<p class="small faint" style="margin:10px 4px">${sea?L('A 10×10 field and a fleet of ten ships (4, 3, 3, 2, 2, 2, 1, 1, 1, 1 cells) placed at random; until it is shot at, it can be reshuffled. A hit gives another shot. The opponent\'s device answers by itself, and at the end the winner shows their fleet for checking.'):L('Russian draughts: capturing is compulsory, a man also captures backwards, a king moves and captures any distance along a diagonal.')} ${L('Moves go as MeshCore direct messages with delivery confirmation; the opponent needs Murmur with this game. No rating or points, up to six games at once.')}</p>`;
 setHtml(v,h)}

// A checkers board: the own side at the bottom, men and kings (a crown), the last move's squares, the pieces that
// can move, and after a tap the destinations of the chosen piece (the stops of a capture marked on the way).
function ckPiece(c){
 const white=c==='w'||c==='W',king=c==='W'||c==='B',[fill,rim,ink]=white?['#f8f4ea','#1c2026','#b9ae98']:['#2b3038','#0b0d10','#5d6874'];
 return `<svg viewBox="0 0 20 20" aria-hidden="true"><circle cx="10" cy="10.8" r="8.6" fill="${rim}"/><circle cx="10" cy="10" r="8.1" fill="${fill}" stroke="${rim}" stroke-width=".9"/><circle cx="10" cy="10" r="5.5" fill="none" stroke="${ink}" stroke-width="1.1"/>${king?`<path d="M5.5 12.8l-.8-5.6 3 2.5L10 5.4l2.3 4.3 3-2.5-.8 5.6z" fill="#e9b13b" stroke="${rim}" stroke-width=".7" stroke-linejoin="round"/>`:''}</svg>`}
function ckBoard(g,d){
 const b=d&&d.board||'',flip=g.color==='black',legal=d&&g.my_turn?d.legal||[]:[],last=new Set((d&&d.last_path||[]).map(ckSq)),from=new Set(legal.map(m=>ckSq(ckPath(m)[0])));
 if(duelSel!==null&&!from.has(duelSel)){duelSel=null;duelPaths=null}
 const moves=duelSel===null?[]:(duelPaths||legal.filter(m=>ckSq(ckPath(m)[0])===duelSel)),to=new Set(moves.map(m=>ckSq(ckPath(m).at(-1)))),via=new Set(moves.flatMap(m=>ckPath(m).slice(1,-1).map(ckSq)));
 const names={w:L('white man'),W:L('white king'),b:L('black man'),B:L('black king')};let h='';
 for(let row=0;row<8;row++)for(let col=0;col<8;col++){
  const r=flip?row:7-row,c=flip?7-col:col,lab=(col===0?`<i class="rk">${r+1}</i>`:'')+(row===7?`<i class="fl">${'abcdefgh'[c]}</i>`:'');
  if((r+c)%2){h+=`<span class="sq l">${lab}</span>`;continue}
  const s=r*4+(c>>1),p=b[s]&&b[s]!=='.'?b[s]:'',cls=['sq','d',last.has(s)?'last':'',s===duelSel?'sel':'',duelSel===null&&from.has(s)?'can':'',to.has(s)?'to':'',via.has(s)&&!to.has(s)?'via':''].filter(Boolean).join(' ');
  h+=`<button class="${cls}" data-ck="${s}" aria-label="${'abcdefgh'[c]}${r+1}${p?' '+names[p]:''}">${p?ckPiece(p):''}${lab}</button>`}
 return `<div class="board ck">${h}</div>`}
// A sea field: columns a..j, rows 1..10 from the top. Theirs is clickable on my shot: the first tap aims, the second fires.
const SEA_MARK={'.':'','o':'mo','~':'mn','s':'ms','x':'mx','X':'mk','*':'ma'};
function seaGrid(cells,theirs,g,small){
 const live=theirs&&g.my_turn&&g.state==='playing',last=seaCell(theirs?g.last_out:g.last_in);
 let h='<i></i>'+[...'abcdefghij'].map(c=>`<i>${c}</i>`).join('');
 for(let r=0;r<10;r++){h+=`<i>${r+1}</i>`;for(let c=0;c<10;c++){const i=r*10+c,m=cells?cells[i]:'.',name='abcdefghij'[c]+(r+1),cls=['sc',SEA_MARK[m]||'',i===last?'last':'',live&&duelAim===name?'pick':''].filter(Boolean).join(' ');
  h+=live&&m==='.'?`<button class="${cls} open" data-shoot="${name}" aria-label="${name}"></button>`:`<span class="${cls}" title="${name}"></span>`}}
 return `<div class="sea${small?' small':''}">${h}</div>`}
function renderDuel(){
 const v=$('duelView'),g=duelGame(param);
 if(!g){setHtml(v,`<div class="empty">${duel?L('Game deleted'):L('Loading…')}</div>`);return}
 const d=duelDetail&&duelDetail.id===g.id?duelDetail:null,sea=g.kind==='sea',p=peer(g.peer),fresh=g.state==='playing'&&(sea?!g.shots&&!g.aim:!g.plies);
 if(!sea&&duelPaths&&!g.my_turn)duelPaths=null;if(sea&&(!g.my_turn||!d||d.theirs[seaCell(duelAim)]!=='.'))duelAim='';
 const heard=p&&p.heard?(age(p)<60?L('opponent heard now'):L`opponent heard ${ago(age(p))} ago`):L('opponent not heard since start');
 let sub=g.out_status===4&&g.state!=='over'?`<small class="bad">${deliveryText(g)}</small><small>${heard}</small>`:!g.my_turn&&g.state!=='over'&&g.out_status?`<small>${deliveryText(g)}</small>`:'';
 if(!sea&&g.draw_offer==='mine'&&g.state==='playing')sub+=`<small>${L`You offered a draw`}</small>`;
 if(!sea&&g.last&&g.state!=='invited')sub+=`<small>${L`Last move: ${g.last}`}</small>`;
 if(sea&&g.state!=='over'&&!g.shots&&!g.aim)sub+=`<small>${g.first?L('You shoot first'):L('The opponent shoots first')}</small>`;
 if(sea&&(g.last_out||g.last_in))sub+=`<small>${[g.last_out&&L`Your last shot: ${g.last_out.toUpperCase()}`,g.last_in&&L`Opponent shot at ${g.last_in.toUpperCase()}`].filter(Boolean).join(' · ')}</small>`;
 const acts=[],armed=a=>duelArmed===a?' armed':'';
 if(g.out_status===4&&g.state!=='over')acts.push(['resend',L('Resend'),'primary']);
 if(g.state==='invited')acts.push(['accept',L('Accept challenge'),'primary'],['decline',L('Decline'),'danger']);
 if(g.state==='inviting')acts.push(['decline',L('Cancel challenge'),'danger']);
 if(sea&&g.can_shuffle)acts.push(['shuffle',L('Reshuffle the fleet'),'']);
 if(g.state==='playing'){if(!sea&&g.draw_offer!=='theirs'&&!fresh)acts.push(['draw',g.draw_offer==='mine'?L('Draw offered'):L('Offer a draw'),'']);
  acts.push(fresh?['decline',L('Cancel the game'),'danger']:['resign',duelArmed==='resign'?L('Really resign?'):L('Resign'),'danger'+armed('resign')])}
 if(g.state==='over'){if(g.out_status===4)acts.push(['resend',L('Resend'),'']);acts.push(['again',sea?L('Another game'):L('Rematch (colors swap)'),'primary'],['remove',duelArmed==='remove'?L('Really delete?'):L('Delete game'),'danger'+armed('remove')])}
 const state=`<div class="card cstate"><b class="${duelTone(g)}">${esc(duelState(g))}</b>${sub}</div>`
  +(!sea&&g.state==='playing'&&g.draw_offer==='theirs'?`<div class="offer"><span>${L`${esc(g.name)} offers a draw`}</span><button class="btn primary" data-duel="draw">${L`Accept`}</button></div>`:'')
  +(duelPaths?`<div class="card pad" style="margin-bottom:8px"><b>${L`Several ways to capture: choose the path`}</b><div class="btns" style="margin-top:8px">${duelPaths.map(m=>`<button class="btn primary" data-ckpath="${esc(m)}">${esc(m)}</button>`).join('')}<button class="btn" data-ckpath="">${L`Cancel`}</button></div></div>`:'')
  +(sea&&duelAim?`<div class="offer"><span>${L`Target: ${duelAim.toUpperCase()}`}</span><button class="btn primary" data-shoot="${duelAim}">${L`Fire`}</button></div>`:'')
  +(acts.length?`<div class="btns" style="margin-bottom:8px">${acts.map(([a,t,c])=>`<button class="btn ${c}" data-duel="${a}"${a==='draw'&&g.draw_offer==='mine'?' disabled':''}>${t}</button>`).join('')}</div>`:'');
 let h;
 if(!sea){const mine=g.color==='white';
  h=`<div class="chessgrid"><div><div class="card pside"><span class="disc ${mine?'b':'w'}"></span><b>${esc(g.name)}</b><small class="muted">${plural(g.their_left??12,'{n} man','{n} men')}</small></div><div class="bwrap">${ckBoard(g,d)}</div><div class="card pside" style="margin:8px 0 0"><span class="disc ${mine?'w':'b'}"></span><b>${L`You`}</b><small class="muted">${plural(g.mine_left??12,'{n} man','{n} men')}</small></div></div><div>${state}</div></div>`}
 else{
  const fair=g.state==='over'?g.fair===false?`<div class="card pad" style="border:1px solid var(--bad);margin-bottom:8px"><b class="bad">${L`The opponent's fleet does not match their answers`}</b><p class="small" style="margin:4px 0 0">${L`The fleet shown at the end contradicts the answers to the shots: the game may have been unfair.`}</p></div>`
   :g.fair===true?`<p class="small ok" style="margin:0 4px 8px">${L`The opponent's fleet is shown and matches their answers.`}</p>`:g.result==='lost'?`<p class="small muted" style="margin:0 4px 8px">${L`Waiting for the opponent's fleet to check the answers.`}</p>`:'':'';
  const legend=[['mo',L('miss')],['mn',L('empty next to a sunk ship')],['mx',L('hit')],['mk',L('sunk')],['ms',L('ship')]].map(([c,t])=>`<span><i class="sc ${c}"></i>${t}</span>`).join('');
  h=`<div class="chessgrid"><div><h3 style="margin-top:4px">${L`Opponent's field`} · ${L`sunk ${g.sunk??0} of 10`}</h3>${seaGrid(d&&d.theirs,true,g)}<div class="sealeg">${legend}</div>${g.my_turn?`<p class="small acc" style="margin:8px 4px 0">${L`Tap a cell, then again or “Fire” to shoot.`}</p>`:''}</div>
<div>${state}${fair}<h3>${L`Your fleet`} · ${L`${g.ships_left??10} of 10 left`}</h3>${seaGrid(d&&d.mine,false,g,true)}</div></div>`}
 setHtml(v,h)}
function enterDuel(){duelSel=null;duelPaths=null;duelAim='';duelArmed='';duelDetail=null;refreshDuel(true)}
async function ckTap(s,g){
 if(!g.my_turn){notify(g.state==='playing'?L('It\'s the opponent\'s move'):g.state==='invited'?L('Accept the challenge first'):g.state==='inviting'?L('Waiting for a reply to the challenge'):L('Game over'),'muted');return}
 const d=duelDetail;if(!d||d.id!==g.id){notify(L('Loading game…'),'muted');return}
 const legal=d.legal||[],start=m=>ckSq(ckPath(m)[0]);
 if(duelSel!==null&&s!==duelSel){const moves=legal.filter(m=>start(m)===duelSel&&ckSq(ckPath(m).at(-1))===s);
  if(moves.length>1){duelPaths=moves;renderDuel();return}
  if(moves.length===1){await duelMove(g,moves[0]);return}}
 const own=/[wW]/.test(d.board[s])===(g.color==='white')&&d.board[s]!=='.';duelPaths=null;
 if(legal.some(m=>start(m)===s))duelSel=s===duelSel?null:s;
 else{if(own)notify(legal.some(m=>m.includes(':'))?L('Capture is compulsory: choose a man that captures'):L('This man cannot move'),'muted');else if(duelSel!==null)notify(L('Can\'t move here'),'warn');duelSel=null}
 renderDuel()}
async function duelMove(g,m){duelSel=null;duelPaths=null;await duelCommand(`duel move ${g.id} ${m}`)}
async function duelClick(d){
 if(d.duelcolor!==undefined){duelColor=+d.duelcolor;store('duel-color',duelColor);render();return}
 const say=r=>notify(/ sea$/.test(r)?L('Challenge sent: you shoot first'):L`Challenge sent: you play ${/ white$/.test(r)?L('white'):L('black')}`,'ok');
 if(d.duelinvite){const [id,kind]=d.duelinvite.split(' '),r=await duelCommand(`duel invite ${id} ${kind}${kind==='checkers'?' '+'wbr'[duelColor]:''}`);if(r){say(r);go('duel/'+r.split(' ')[2])}return}
 const g=duelGame(param);if(!g)return;
 if(d.ck!==undefined){await ckTap(+d.ck,g);return}
 if(d.ckpath!==undefined){if(d.ckpath)await duelMove(g,d.ckpath);else{duelPaths=null;duelSel=null;renderDuel()}return}
 if(d.shoot){if(!g.my_turn)return;if(duelAim!==d.shoot){duelAim=d.shoot;renderDuel();return}duelAim='';await duelCommand(`duel shoot ${g.id} ${d.shoot}`);return}
 const a=d.duel;
 if((a==='resign'||a==='remove')&&duelArmed!==a){duelArmed=a;renderDuel();setTimeout(()=>{if(duelArmed===a){duelArmed='';if(route==='duel')renderDuel()}},4000);return}
 duelArmed='';
 if(a==='again'){const r=await duelCommand(`duel invite ${g.peer} ${g.kind}${g.kind==='checkers'?' '+(g.color==='white'?'b':'w'):''}`);if(r){say(r);go('duel/'+r.split(' ')[2])}return}
 const said={accept:[L('Challenge accepted'),'ok'],decline:[g.state==='invited'?L('Challenge declined'):g.state==='inviting'?L('Challenge cancelled'):L('Game cancelled'),'muted'],draw:[g.draw_offer==='theirs'?L('Draw accepted'):L('Draw offered'),'ok'],resign:[L('You resigned'),'muted'],resend:[L('Resent'),'ok'],remove:[L('Game deleted'),'muted'],shuffle:[L('Fleet reshuffled'),'ok']}[a];
 if(!said)return;const r=await duelCommand(`duel ${a} ${g.id}`,said[0],said[1]);if(r&&a==='remove')go(g.kind)}
if(typeof document!=='undefined')document.addEventListener('click',e=>{const t=e.target.closest('[data-duel],[data-ck],[data-ckpath],[data-shoot],[data-duelinvite],[data-duelcolor]');if(t&&!t.disabled)duelClick(t.dataset)});

