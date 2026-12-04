// Chess with contacts. The device keeps the rules, the games and the radio commands (src/games/chess/ChessNet.cpp);
// this page shows them, sends moves through /api/command and announces the other player's moves.
let chess={games:[],events:0,event:'',waiting:0},chessLoaded=false,chessDetail=null,chessSel=null,chessPromo=null,chessArmed='',chessQuiet=false;
// Rating (firmware with "chess rating"; the companion page has none): the tab, the rated choice for new games and the last answer of "chess rating".
let chessTab=store('chess-tab')||'games',chessRated=store('chess-rated')??true,chessRating=null,chessRatingAt='';
let tours=null,tourForm=null,tourArmed=''; // tournaments (firmware with "tour"): the list, the creation form, a confirmation
let chessColor=store('chess-color')??2,chessSound=store('chess-sound')||false,chessAudio=null;
// System notifications while the tab is in the background: only on HTTPS (the site's chess page).
const chessAlertsUsable=typeof Notification!=='undefined'&&typeof window!=='undefined'&&window.isSecureContext;let chessAlerts=chessAlertsUsable&&!!store('chess-alerts')&&Notification.permission==='granted';
const CHESS_ART=['..................|..................|..................|........##........|.......####.......|......######......|......######......|.......####.......|......######......|.......####.......|.......####.......|......######......|.....########.....|....##########....|...############...|...############...','........#.#.......|.......#####......|......########....|.....##+#######...|....############..|...#############..|..###############.|.#######..#######.|.#####....#######.|..###....#######..|........#######...|.......#######....|......########....|....#++++++++#....|...############...|..##############..','........##........|........##........|.......####.......|......###+##......|.....###+####.....|.....##+#####.....|.....########.....|......######......|.......####.......|......#++++#......|.....########.....|......######......|.....########.....|....##########....|..##############..|..##############..','..................|..##...####...##..|..##...####...##..|..##############..|..##############..|...#++++++++++#...|....##########....|....##########....|....##########....|....##########....|....##########....|...#++++++++++#...|..##############..|..##############..|.################.|.################.','.#......##......#.|.##....####....##.|.###..######..###.|.####.######.####.|.################.|..##############..|...############...|....##########....|.....########.....|.....########.....|....#++++++++#....|....##########....|.....########.....|...############...|..##############..|..##############..','........##........|......######......|........##........|....###.##.###....|..######++######..|.#######++#######.|.################.|.################.|..##############..|...############...|....#++++++++#....|....##########....|.....########.....|...############...|..##############..|..##############..'].map(a=>a.split('|')); // P N B R Q K, as src/games/chess/UiChess.inc
const pieceCache={};
function pieceSvg(letter){ // a FEN letter: upper case is White
 if(pieceCache[letter])return pieceCache[letter];
 const white=letter===letter.toUpperCase(),art=CHESS_ART['PNBRQK'.indexOf(letter.toUpperCase())],at=(r,c)=>r>=0&&r<16&&c>=0&&c<18&&art[r][c]!=='.';
 let body='',line='',edge='';
 for(let r=-1;r<=16;r++)for(let c=-1;c<=18;c++){const px=`M${c} ${r}h1v1h-1z`;
  if(at(r,c)){if(art[r][c]==='#')body+=px;else line+=px}else{let near=false;for(let dr=-1;dr<=1;dr++)for(let dc=-1;dc<=1;dc++)near=near||at(r+dr,c+dc);if(near)edge+=px}}
 const [fill,ink,rim]=white?['#f8f4ea','#1c2026','#1c2026']:['#2b3038','#c5ccd4','#0b0d10'];
 return pieceCache[letter]=`<svg viewBox="-1 -1 20 18" shape-rendering="crispEdges" aria-hidden="true"><path fill="${rim}" d="${edge}"/><path fill="${fill}" d="${body}"/><path fill="${ink}" d="${line}"/></svg>`}
function fenBoard(fen){const b=Array(64).fill('');String(fen||'').split(' ')[0].split('/').forEach((row,i)=>{let f=0;for(const c of row){if(c>='1'&&c<='8')f+=+c;else if(f<8)b[(7-i)*8+f++]=c}});return b}
const sqIndex=n=>(n.charCodeAt(0)-97)+(n.charCodeAt(1)-49)*8,sqName=s=>'abcdefgh'[s&7]+((s>>3)+1);
// Piece letters of the move notation: English K Q R B N, another language's from its "_pieces".
const PIECES=String(DICT&&DICT._pieces||'K Q R B N').split(' ');
const localSan=s=>String(s||'').replace(/[KQRBN]/g,(c,i,all)=>i===0||all[i-1]==='='?PIECES['KQRBN'.indexOf(c)]:c);
const chessGame=id=>chess.games.find(g=>g.id===id);
const lastByThem=g=>g.plies>0&&((g.plies%2===1)?'white':'black')!==g.color;
const needsMe=g=>g.state==='invited'||g.my_turn||g.unseen||g.draw_offer==='theirs';
function material(fen,white){const v={p:1,n:3,b:3,r:5,q:9};return fenBoard(fen).reduce((n,c)=>n+(c&&(c===c.toUpperCase())===white?v[c.toLowerCase()]||0:0),0)}
function chessState(g,board){
 if(g.state==='inviting')return L('Challenge sent, waiting for reply');
 if(g.state==='invited')return L`Challenges you: you play ${g.color==='white'?L('white'):L('black')}`;
 if(g.state==='playing'){if(g.draw_offer==='theirs'&&!board)return L('Offers a draw');return g.my_turn?(g.check?L('Your move: check!'):L('Your move')):L('Opponent\'s move')}
 if(g.reason==='declined')return L('Challenge declined');if(g.reason==='cancelled')return L('Game cancelled');
 const won=g.result===g.color,lost=!!g.result&&g.result!=='draw'&&!won;
 return (won?L('Win'):lost?L('Loss'):L('Draw'))+({mate:L(': checkmate'),resigned:won?L(': opponent resigned'):L(': you resigned'),stalemate:L(': stalemate'),repetition:L(': threefold repetition'),fifty:L(': 50 moves without captures'),material:L(': insufficient material'),too_long:L(': move limit'),agreed:L(' by agreement')}[g.reason]||'')}
function chessTone(g){if(g.state==='over'){const won=g.result===g.color;return won?'ok':g.result&&g.result!=='draw'&&g.reason!=='declined'&&g.reason!=='cancelled'?'bad':'muted'}return needsMe(g)?'acc':'muted'}
function deliveryText(g){if(g.out_status!==4)return {1:L('sending…'),2:L('sent, waiting for confirmation'),3:L('delivered')}[g.out_status]||'';
 if(g.auto_stopped)return L('not delivered within a day — tap “Resend”');const s=g.retry_in;return s<0?L('not delivered, retrying'):s<60?L('not delivered, retrying now'):L`not delivered, retry in ${Math.ceil(s/60)} min`}
function ratingText(g){if(g.rated===undefined)return'';if(!g.rated)return L('Friendly');if(g.state!=='over')return L('Rated');
 if(g.sign==='stored'){if(g.elo_before===undefined)return L('Rated');const d=g.elo_after-g.elo_before;return g.elo_counted?`ELO ${g.elo_before} → ${g.elo_after} (${d>=0?'+':''}${d})`:L('Over the daily limit: unrated')}
 if(g.sign==='bad')return L('Unrated: signatures did not match');if(g.sign==='none')return L('Unrated');return g.their_signed?L('Rating: checking signature'):L('Rating: waiting for opponent\'s signature')}
function chessTileText(){const w=chess.waiting,n=chess.games.length;return w?plural(w,'{n} awaiting move','{n} awaiting move'):n?plural(n,'{n} game','{n} games'):L('With contacts')}

// News: compared with the previous list, so it does not depend on the device's menu language.
function chessNews(before,after){
 const out=[];let act=false,game='';
 for(const g of after){const o=before.find(x=>x.id===g.id),n=g.name;
  const was=out.length;
  if(!o){if(g.state==='invited'){out.push(L`${n} challenges you to a game`);act=true;game=game||g.id}continue}
  if(g.plies>o.plies&&lastByThem(g)){out.push(`${n}: ${localSan(g.last_san)}`+(g.state==='over'?' — '+chessState(g).toLowerCase():g.check?L(' — check, your move'):L(' — your move')));act=true}
  else if(o.state!=='over'&&g.state==='over')out.push(`${n}: ${chessState(g).toLowerCase()}`);
  if(o.state==='inviting'&&g.state==='playing'&&!(g.plies>o.plies)){out.push(L`${n} accepted the challenge`+(g.my_turn?L(' — your move'):''));act=act||g.my_turn}
  if(o.draw_offer!=='theirs'&&g.draw_offer==='theirs'&&g.state==='playing'){out.push(L`${n} offers a draw`);act=true}
  if(o.out_status!==4&&g.out_status===4&&!g.retries)out.push(L`${n}: not confirmed, will retry automatically`);
  if(out.length>was&&needsMe(g))game=game||g.id}
 return {text:out.join(' · '),act,game}}
function chessBeep(test){
 try{if(!chessAudio)chessAudio=new (window.AudioContext||window.webkitAudioContext)();if(chessAudio.state==='suspended')chessAudio.resume();
  [[880,0],[1175,.16]].forEach(([f,t])=>{const o=chessAudio.createOscillator(),g=chessAudio.createGain();o.frequency.value=f;g.gain.setValueAtTime(.18,chessAudio.currentTime+t);g.gain.exponentialRampToValueAtTime(.001,chessAudio.currentTime+t+.14);o.connect(g).connect(chessAudio.destination);o.start(chessAudio.currentTime+t);o.stop(chessAudio.currentTime+t+.15)})}
 catch{if(test)notify(L('Sound is not available in this browser'),'warn')}}
async function refreshChess(quiet,draw=true){
 let next;try{next=await request('/api/chess')}catch{return}
 if(chessLoaded&&!quiet&&!chessQuiet){const news=chessNews(chess.games,next.games),here=route==='chess'||route==='board';if(news.text&&news.act&&alerts.chess&&!companion)logAlert('chess',L('Chess'),news.text,news.game?'board/'+news.game:'chess');
  if(news.text&&(alerts.chess||here||companion)){notify(news.text,news.act?'accent':'muted');if(news.act){if(chessSound&&!quietNow())chessBeep();try{navigator.vibrate?.([120,80,120])}catch{}}
  if(news.act&&chessAlerts&&document.hidden)try{const n=new Notification(L('Chess'),{body:news.text,tag:'meshmesh-chess'});n.onclick=()=>{window.focus();if(news.game)go('board/'+news.game);n.close()}}catch{}}}
 chess=next;chessLoaded=true;
 if(chess.tours!==undefined&&route==='chess'&&(chessTab==='tours'||!tours)){try{tours=await request('/api/tour')}catch{}}
 const rk=chess.elo+'/'+chess.games.filter(g=>g.sign==='stored').length;if(chess.elo!==undefined&&route==='chess'&&(chessRatingAt!==rk||!chessRating)){chessRatingAt=rk;try{chessRating=await request('/api/chess?rating=1')}catch{}}if(typeof document!=='undefined'){const w=companion?chess.waiting:gamesWaiting();document.title=w?`(${w}) Murmur`:'Murmur'}
 if(route==='board'&&chessGame(param)){try{const d=await request('/api/chess?id='+param);chessDetail={...d,at:Date.now()}}catch{chessDetail=null}
  if(chessGame(param).unseen)command('chess seen '+param).catch(()=>{})}
 if(draw){if(route==='chess')renderChessList();else if(route==='board')renderBoard();else if(route==='home')renderHome();else if(route==='games')renderGames();hud()}}

// Expected change of my rating against a player (K: 32 for the first 20 counted games, then 20), as on the device.
function eloChange(id){const r=chessRating;if(!r)return null;const o=(r.players||[]).find(p=>p.id===id),them=o?o.elo:1500,k=(r.games||0)<20?32:20,e=1/(1+Math.pow(10,(them-r.elo)/400));return {win:Math.round(k*(1-e)),loss:Math.round(-k*e),them}}
function renderChessRating(){
 const r=chessRating;if(!r){$('chessRatingView').innerHTML=`<div class="empty" style="padding:28px 16px">${L`Loading rating…`}</div>`;return}
 const h=r.history||[],n=r.wins+r.draws+r.losses;let chart='';
 if(h.length>=2){let lo=Math.min(...h),hi=Math.max(...h);if(hi-lo<10){lo-=5;hi+=5}const W=180,H=60,x=i=>4+i*(W-12)/(h.length-1),y=v=>6+(H-12)*(hi-v)/(hi-lo),pts=h.map((v,i)=>x(i).toFixed(1)+','+y(v).toFixed(1)).join(' ');
  chart=`<svg viewBox="0 0 ${W} ${H}" style="flex:1;min-width:0;height:64px" role="img" aria-label="${L`Rating over ${h.length} games: from ${Math.min(...h)} to ${Math.max(...h)}`}"><line x1="0" y1="${H-6}" x2="${W}" y2="${H-6}" stroke="var(--line)"/><polyline fill="none" stroke="var(--accent)" stroke-width="2.5" stroke-linejoin="round" points="${pts}"/><circle cx="${x(h.length-1)}" cy="${y(h[h.length-1])}" r="4" fill="var(--accent)"/></svg>`}
 else chart=`<small class="faint" style="flex:1;text-align:center">${L`history — after two rated games`}</small>`;
 const diff=h.length>=2?h[h.length-1]-h[0]:0;
 $('chessRatingView').innerHTML=`<div class="card pad" style="display:flex;gap:12px;align-items:center"><div><small class="muted">${L`Your rating`}</small><div style="font-size:30px;font-weight:700;font-variant-numeric:tabular-nums">${r.elo}</div>${h.length>=2?`<small class="${diff>=0?'ok':'bad'}">${L`${diff>=0?'+':''}${diff} over ${plural(h.length-1,'{n} game','{n} games')}`}</small>`:''}</div>${chart}</div>
<p class="small muted" style="margin:8px 4px">${L`${n?`${L`${plural(n,'{n} game','{n} games')} rated:`} <span class="ok">+${r.wins}</span> =${r.draws} <span class="bad">−${r.losses}</span>`:L('No rated games yet')} · log records: ${r.records} of ${r.max_records}`}</p>
${r.ledger?`<div class="card pad" style="display:flex;gap:10px;align-items:center;flex-wrap:wrap;margin-bottom:8px"><span class="small muted" style="flex:1;min-width:0">${L`Log synced with ${plural(r.ledger.synced,'{n} node','{n} nodes')}${r.ledger.received?L` · records received: ${r.ledger.received}`:''}${r.ledger.queue?L` · in message queue: ${r.ledger.queue}`:''}. Records of other players' games are checked by both players' signatures.`}</span><button class="btn" data-ledger="1">${L`Sync log now`}</button></div>`:''}
<h3>${L`Players`}</h3>${(r.players||[]).length?`<div class="list">${r.players.map((p,i)=>{const c=peer(p.id),name=c?c.name:p.name||p.id;return `<div class="row">${avatar(p.id,name,1)}<span class="main"><b>${i+1}. ${esc(name)}</b><small>${L`${plural(p.games,'{n} game','{n} games')} rated · your score +${p.wins} =${p.draws} −${p.losses}`}</small></span><span class="side"><b>${p.elo}</b></span></div>`}).join('')}</div>`:`<p class="small faint" style="margin:8px 4px">${L`Opponents from rated games will appear here.`}</p>`}
<p class="small faint" style="margin:10px 4px">${L`A rated game counts when both players have signed its result with their node key. ELO rating: starts at 1500, K-factor 32 for the first 20 games, then 20; 3 games per day count against the same opponent.`}</p>`}
// Tournaments: the list with each one's standings and games; the organiser's actions; the creation form.
const TOUR_STATE={inviting:[L('enrolling'),'warn'],invited:[L('invitation'),'acc'],declined:[L('you declined'),'muted'],running:[L('in progress'),'ok'],over:[L('finished'),'muted'],cancelled:[L('cancelled'),'muted']};
const pts=v=>String(v).replace('.',',');
function tourCard(t){
 const [sn,st]=TOUR_STATE[t.state]||['',''],me=(t.standings||[]).findIndex(r=>r.me),acts=[];
 if(t.state==='invited')acts.push(`<button class="btn primary" data-tour="accept ${t.id}">${L`Join`}</button>`,`<button class="btn danger" data-tour="decline ${t.id}">${L`Decline`}</button>`);
 if(t.state==='inviting'&&t.mine)acts.push(`<button class="btn primary" data-tour="start ${t.id}">${L`Start with those who agreed`}</button>`,`<button class="btn danger${tourArmed==='cancel '+t.id?' armed':''}" data-tour="cancel ${t.id}">${tourArmed==='cancel '+t.id?L('Cancel the tournament?'):L('Cancel')}</button>`);
 if(['over','cancelled','declined'].includes(t.state))acts.push(`<button class="btn danger${tourArmed==='remove '+t.id?' armed':''}" data-tour="remove ${t.id}">${tourArmed==='remove '+t.id?L('Delete?'):L('Delete')}</button>`);
 let info=t.state==='cancelled'?L('Tournament cancelled by the organizer'):t.state==='declined'?L('You declined to participate'):t.state==='invited'?L`From ${esc(t.organizer_name)} · ${plural(t.rounds,'{n} round','{n} rounds')} · ${t.hours} h per move · rated games`
  :t.state==='inviting'?L`${t.players.filter(p=>p.state==='joined').length} of ${t.players.length} agreed; the tournament starts by itself when everyone replies`
  :t.round?L`Round ${t.round} of ${t.rounds} · ${t.hours} h per move${me>=0?L` · you are #${me+1}, ${pts(t.standings[me].points)} pts`:''}`:L('Waiting to start');
 let body='';
 if(t.state==='inviting'&&t.players)body+=`<div class="list">${t.players.map((p,i)=>`<div class="row">${avatar(p.id,p.name,1)}<span class="main"><b>${esc(p.name)}</b></span><span class="side ${p.state==='joined'?'ok':p.state==='refused'?'bad':'faint'}">${i===0?L('organizer'):p.state==='joined'?L('playing'):p.state==='refused'?L('declined'):L('waiting for reply')}</span></div>`).join('')}</div>`;
 const games=t.my_games||[],cur=games.find(g=>g.round===t.round);
 if(t.state==='running'&&cur){const g=cur.game&&chessGame(cur.game);body+=cur.color==='bye'?`<p class="small acc" style="margin:8px 4px">${L`Round ${t.round}: bye, +1 point`}</p>`:`<button class="row" data-go="board/${cur.game}" style="box-shadow:inset 0 0 0 2px var(--accent)">${avatar(cur.game,cur.opponent,1)}<span class="main"><b><span class="disc ${cur.color[0]}"></span>${L`Round ${t.round}: ${esc(cur.opponent)}`}</b><small class="${g?chessTone(g):'muted'}">${g?esc(chessState(g)):L('creating game…')}</small></span><span class="side acc">${L`To game ${ic('next')}`}</span></button>`}
 if((t.standings||[]).length&&['running','over'].includes(t.state))body+=`<table class="tt"><thead><tr><th>#</th><th>${L`Player`}</th><th>${L`Points`}</th><th>${L`Buch.`}</th></tr></thead><tbody>${t.standings.map((r,i)=>`<tr class="${r.me?'me':''}"><td>${i+1}</td><td>${r.me?`<b>${L`You`}</b>`:esc(r.name)}</td><td><b>${pts(r.points)}</b></td><td>${pts(r.buchholz)}</td></tr>`).join('')}</tbody></table>`;
 if(t.mine&&t.pairs&&t.state==='running')body+=`<h3>${L`Round ${t.round}: pairings`}</h3><div class="list">${t.pairs.map(p=>`<div class="row"><span class="main"><b><span class="disc w"></span>${esc(p.white)}${p.black?` — <span class="disc b"></span>${esc(p.black)}`:''}</b><small class="${p.result==='disputed'?'bad':'muted'}">${p.result==='disputed'?L('players\' results differ — choose the outcome'):!p.black?L('bye (+1)'):p.result?{white:'1–0',black:'0–1',draw:'½–½'}[p.result]:L('in progress')}</small></span>${p.result==='disputed'?`<span class="side"><button class="btn" data-tour="result ${t.id} ${p.game} w">1–0</button> <button class="btn" data-tour="result ${t.id} ${p.game} d">½</button> <button class="btn" data-tour="result ${t.id} ${p.game} b">0–1</button></span>`:''}</div>`).join('')}</div>`;
 if(games.length&&t.state!=='invited')body+=`<details style="margin:6px 4px"><summary class="small muted">${L`Your games`}</summary>${games.map(g=>`<p class="small" style="margin:4px 0">${L`Round ${g.round}: ${g.color==='bye'?L('bye (+1)'):L`${g.color==='white'?L('white'):L('black')} vs ${esc(g.opponent)} — ${{white:g.color==='white'?L('win'):L('loss'),black:g.color==='black'?L('win'):L('loss'),draw:L('draw')}[g.result]||L('in progress')}`}`}</p>`).join('')}</details>`;
 return `<div class="card pad" style="margin-bottom:10px"><div style="display:flex;gap:8px;align-items:center;flex-wrap:wrap"><b style="font-size:16px">${esc(t.name)}</b><span class="pill ${st}" style="font-size:11px">${sn}</span>${t.unseen?'<span class="pill">!</span>':''}</div><p class="small muted" style="margin:4px 0 8px">${info}</p>${body}${acts.length?`<div class="btns" style="margin-top:8px">${acts.join('')}</div>`:''}</div>`}
function renderTours(){
 const list=tours||[],contacts=peers.filter(p=>p.type===1);
 let h=list.length?list.map(tourCard).join(''):`<div class="empty" style="padding:24px 16px">${L`No tournaments yet`}<small>${L`Create a tournament below: pairings are made automatically — the first round by lot, then by points.`}</small></div>`;
 const f=tourForm||(tourForm={name:L`Tournament ${new Date().toLocaleDateString(LANG,{day:'2-digit',month:'2-digit'})}`,picked:[],rounds:0,hours:24});
 const n=f.picked.length+1,suggest=Math.min(9,Math.max(1,Math.ceil(Math.log2(Math.max(2,n)))+1));
 h+=`<h3>${L`New tournament`}</h3><div class="card pad"><label class="small muted" for="tourName">${L`Name`}</label><input id="tourName" maxlength="32" value="${esc(f.name)}" style="width:100%;margin:4px 0 10px;padding:9px;border-radius:8px;border:1px solid var(--line);background:var(--bg)">
<p class="small muted" style="margin:0 0 4px">${L`Players (up to 9, you play too)`}</p><div class="list">${contacts.length?contacts.map(p=>`<label class="row" style="cursor:pointer"><input type="checkbox" data-tourpick="${p.id}" ${f.picked.includes(p.id)?'checked':''} style="width:20px;height:20px;accent-color:var(--accent)">${avatar(p.id,p.name,1)}<span class="main"><b>${esc(p.name)}</b><small>${p.heard?(age(p)<60?L('heard now'):L`heard ${ago(age(p))} ago`):L('not heard since start')}</small></span></label>`).join(''):`<p class="small faint">${L`No chat contacts yet.`}</p>`}</div>
<div style="display:flex;gap:10px;margin-top:10px;flex-wrap:wrap"><label class="small muted">${L`Rounds`} <select id="tourRounds">${[1,2,3,4,5,6,7,8,9].map(v=>`<option ${v===(f.rounds||suggest)?'selected':''}>${v}</option>`).join('')}</select></label><label class="small muted">${L`Time per move`} <select id="tourHours">${[6,12,24,48,72].map(v=>`<option value="${v}" ${v===f.hours?'selected':''}>${L`${v} h`}</option>`).join('')}</select></label></div>
<p class="small faint" style="margin:8px 0">${L`For ${plural(n,'{n} player','{n} players')} we suggest ${plural(suggest,'{n} round','{n} rounds')}. All games are rated. The first round starts when all invitees reply.`}</p>
<button class="btn primary" data-tour="create" ${f.picked.length?'':'disabled'}>${L`Send invitations`}</button></div>`;
 $('chessToursView').innerHTML=h}
function renderChessList(){
 const rated=chess.elo!==undefined,hasTours=chess.tours!==undefined;$('chessView').hidden=!rated;$('chessRatedPick').hidden=!rated;
 if(rated)$('chessView').innerHTML=[['games',L`Games${chess.waiting?` (${chess.waiting})`:''}`],...(hasTours?[['tours',L`Tournaments${chess.tours?` (${chess.tours})`:''}`]]:[]),['rating',L`Rating · ${chess.elo}`]].map(([k,n])=>`<button data-chessview="${k}" class="${k===chessTab?'on':''}">${n}</button>`).join('');
 const showRating=rated&&chessTab==='rating',showTours=hasTours&&chessTab==='tours';$('chessGames').hidden=showRating||showTours;$('chessRatingView').hidden=!showRating;$('chessToursView').hidden=!showTours;
 if(showTours){const a=document.activeElement;if(!(a&&$('chessToursView').contains(a)&&['INPUT','SELECT'].includes(a.tagName)&&a.type!=='checkbox'))renderTours();return} // typing is not interrupted
 if(showRating){renderChessRating();return}
 $('chessRatedPick').innerHTML=[[true,L('Rated')],[false,L('Friendly')]].map(([v,n])=>`<button data-chessrated="${v}" class="${v===chessRated?'on':''}">${n}</button>`).join('');
 const rank=g=>needsMe(g)?0:g.state==='over'?2:1,games=[...chess.games].sort((a,b)=>rank(a)-rank(b)||(b.updated||0)-(a.updated||0));
 $('chessList').innerHTML=games.length?games.map(g=>{const p=peer(g.peer),move=g.last_san&&g.state!=='invited'?' · '+localSan(g.last_san):'',bad=g.out_status===4&&g.state!=='over';
  const rt=g.sign==='stored'&&g.elo_counted?` · ${g.elo_after-g.elo_before>=0?'+':''}${g.elo_after-g.elo_before}`:'';
  return `<button class="row" data-go="board/${g.id}">${avatar(g.peer,g.name,p?p.type:-1)}<span class="main"><b><span class="disc ${g.color[0]}"></span>${esc(g.name)}</b><small class="${bad?'bad':chessTone(g)}">${esc(bad?deliveryText(g):chessState(g)+move+rt)}</small></span><span class="side"><span>${timeText(g.updated)}</span>${needsMe(g)?'<span class="pill">!</span>':''}</span></button>`}).join('')
  :`<div class="empty" style="padding:28px 16px">${L`${ic('chess')}No games yet`}<small>${L`Choose a color and challenge a chat contact below.`}</small></div>`;
 $('chessColors').innerHTML=[L('White'),L('Black'),L('Random')].map((n,i)=>`<button data-chesscolor="${i}" class="${i===chessColor?'on':''}">${i<2?`<span class="disc ${'wb'[i]}"></span>`:''}${n}</button>`).join('');
 const contacts=peers.filter(p=>p.type===1).sort((a,b)=>(b.heard?1:0)-(a.heard?1:0)||(a.heard?age(a)-age(b):0));
 $('chessPeers').innerHTML=contacts.length?contacts.map(p=>`<button class="row" data-invite="${p.id}">${avatar(p.id,p.name,1)}<span class="main"><b>${esc(p.name)}</b><small>${rated&&chessRated&&eloChange(p.id)?(c=>`ELO ${c.them} · <span class="ok">+${c.win}</span>/<span class="bad">${c.loss}</span> · `)(eloChange(p.id)):''}${p.heard?(age(p)<60?L('now'):L`${ago(age(p))} ago`)+' · ':''}${pathText(p)}</small></span><span class="side acc">${L`Challenge ${ic('next')}`}</span></button>`).join('')
  :`<p class="small muted" style="margin:8px 4px">${L`No chat contacts yet: advertise ${companion?L('yourself with the “Advertise” button above'):L('the node in “Nodes”')} and wait for the opponent's advert.`}</p>`;
 $('chessArchive').hidden=!chess.sd;
 $('chessSound').innerHTML=L`${ic('pulse',chessSound?'acc':'faint')}Opponent move sound: ${chessSound?L('on'):L('off')}`;
 $('chessAlerts').hidden=!chessAlertsUsable;if(chessAlertsUsable)$('chessAlerts').innerHTML=L`${ic('mail',chessAlerts?'acc':'faint')}Background notifications: ${Notification.permission==='denied'?L('blocked in the browser'):chessAlerts?L('on'):L('off')}`}

// PGN in a panel over the page: copy it or save a file (where the browser allows downloads).
function showPgn(text,name){
 let box=$('pgnBox');if(!box){box=document.createElement('div');box.id='pgnBox';box.style.cssText='position:fixed;inset:0;background:#000a;z-index:50;display:grid;place-items:center;padding:16px';document.body.appendChild(box)}
 box.innerHTML=`<div class="card pad" style="width:min(560px,100%);max-height:90vh;display:flex;flex-direction:column;gap:8px"><b>${esc(name)}</b><textarea readonly style="min-height:240px;flex:1;font:12px ui-monospace,Menlo,monospace;background:var(--bg);color:var(--ink);border:1px solid var(--line);border-radius:8px;padding:8px">${esc(String(text))}</textarea><div class="btns"><button class="btn primary" data-pgn="copy">${L`Copy`}</button><button class="btn" data-pgn="save">${L`Save file`}</button><button class="btn" data-pgn="close">${L`Close`}</button></div></div>`;
 box.hidden=false;box.onclick=async e=>{const a=e.target.dataset&&e.target.dataset.pgn;if(e.target===box||a==='close'){box.hidden=true;return}
  if(a==='copy'){try{await navigator.clipboard.writeText(String(text));notify(L('PGN copied'),'ok')}catch{box.querySelector('textarea').select();notify(L('Selected: copy manually'),'warn')}}
  if(a==='save'){const u=URL.createObjectURL(new Blob([String(text)],{type:'application/x-chess-pgn'})),l=document.createElement('a');l.href=u;l.download=name;document.body.appendChild(l);l.click();l.remove();setTimeout(()=>URL.revokeObjectURL(u),2000)}}}
async function loadArchive(){
 $('archList').innerHTML=`<p class="small faint">${L`Loading…`}</p>`;
 try{const r=await command('chess archive');const games=(r&&r.games)||[];
  $('archList').innerHTML=games.length?games.map(n=>`<button class="row" data-arch="${esc(n)}"><span class="main"><b>${L`${esc(n.slice(6,8)+'.'+n.slice(4,6)+'.'+n.slice(0,4))} · game ${esc(n.slice(9,13))}`}</b><small>${esc(n)}</small></span><span class="side acc">PGN ${ic('next')}</span></button>`).join(''):`<p class="small faint">${L`No finished games on the board yet.`}</p>`}
 catch(e){$('archList').innerHTML=`<p class="small bad">${esc(e.message)}</p>`}}
function enterBoard(){chessSel=null;chessPromo=null;chessArmed='';chessDetail=null;refreshChess(true)}
function renderBoard(){
 const g=chessGame(param);
 if(!g){$('board').innerHTML='';$('cTop').innerHTML='';$('cBottom').innerHTML='';$('cActs').innerHTML='';$('cMoves').innerHTML='';$('cOffer').hidden=true;$('cPromo').hidden=true;$('cState').innerHTML=`<b class="muted">${L`Game deleted`}</b>`;return}
 const d=chessDetail&&chessDetail.id===g.id?chessDetail:null,flip=g.color==='black',b=fenBoard(g.fen),legal=d&&g.my_turn?d.legal:[];
 if(chessSel!==null&&!legal.some(m=>sqIndex(m)===chessSel))chessSel=null;
 const last=g.last?[sqIndex(g.last),sqIndex(g.last.slice(2))]:[],white=g.fen.split(' ')[1]==='w',check=g.check?b.indexOf(white?'K':'k'):-1;
 const targets=chessSel===null?[]:legal.filter(m=>sqIndex(m)===chessSel).map(m=>sqIndex(m.slice(2)));
 let h='';
 for(let row=0;row<8;row++)for(let col=0;col<8;col++){
  const s=flip?row*8+(7-col):(7-row)*8+col,light=((s&7)+(s>>3))&1,c=b[s];
  const cls=['sq',light?'l':'d',last.includes(s)?'last':'',s===chessSel?'sel':'',s===check?'check':'',targets.includes(s)?(c?'to cap':'to'):''].filter(Boolean).join(' ');
  h+=`<button class="${cls}" data-sq="${s}" aria-label="${sqName(s)}${c?' '+c:''}">${c?pieceSvg(c):''}${col===0?`<i class="rk">${(s>>3)+1}</i>`:''}${row===7?`<i class="fl">${'abcdefgh'[s&7]}</i>`:''}</button>`}
 $('board').innerHTML=h;
 const mine=g.color==='white',diff=material(g.fen,mine)-material(g.fen,!mine),p=peer(g.peer);
 $('cTop').innerHTML=`<span class="disc ${mine?'b':'w'}"></span><b>${esc(g.name)}</b><small class="muted">${p&&p.heard?ago(age(p))+(age(p)<60?'':L(' ago')):''}</small>`;
 $('cBottom').innerHTML=`<span class="disc ${mine?'w':'b'}"></span><b>${L`You`}</b>${diff?`<span class="adv ${diff>0?'ok':'bad'}">${diff>0?'+':''}${diff}</span>`:''}`;
 const heard=p&&p.heard?(age(p)<60?L('opponent heard now'):L`opponent heard ${ago(age(p))} ago`):L('opponent not heard since start'),sub=g.out_status===4?`<small class="bad">${deliveryText(g)}</small><small>${heard}</small>`:!g.my_turn&&g.state!=='over'&&g.out_status?`<small>${deliveryText(g)}</small>`:g.draw_offer==='mine'&&g.state==='playing'?`<small>${L`You offered a draw`}</small>`:'';
 const rline=ratingText(g);
 $('cState').innerHTML=`<b class="${chessTone(g)}">${esc(chessState(g,true))}</b>${sub}${rline?`<small class="${g.sign==='bad'?'bad':g.sign==='stored'&&g.elo_counted?'acc':'muted'}">${esc(rline)}</small>`:''}`;
 $('cOffer').hidden=!(g.state==='playing'&&g.draw_offer==='theirs');$('cOffer').innerHTML=`<span>${L`${esc(g.name)} offers a draw`}</span><button class="btn primary" data-chess="draw">${L`Accept`}</button>`;
 const acts=[],armed=a=>chessArmed===a?' armed':'';
 if(g.out_status===4&&g.state!=='over')acts.push(['resend',L('Resend'),'primary']);
 if(g.state==='invited')acts.push(['accept',L('Accept challenge'),'primary'],['decline',L('Decline'),'danger']);
 if(g.state==='inviting')acts.push(['decline',L('Cancel challenge'),'danger']);
 if(g.state==='playing'){if(g.draw_offer!=='theirs')acts.push(['draw',g.draw_offer==='mine'?L('Draw offered'):L('Offer a draw'),'']);acts.push(['resign',chessArmed==='resign'?L('Really resign?'):L('Resign'),'danger'+armed('resign')])}
 if(g.state==='over'){if(g.out_status===4)acts.push(['resend',L('Resend'),'']);acts.push(['rematch',L('Rematch (colors swap)'),'primary'],['remove',chessArmed==='remove'?L('Really delete?'):L('Delete game'),'danger'+armed('remove')])}
 if(g.plies&&chess.elo!==undefined)acts.push(['pgn','PGN','']); // the game as text (firmware with "chess pgn")
 $('cActs').innerHTML=acts.map(([a,t,c])=>`<button class="btn ${c}" data-chess="${a}"${a==='draw'&&g.draw_offer==='mine'?' disabled':''}>${t}</button>`).join('');
 const san=d?d.san:[];let m='';for(let i=0;i<san.length;i+=2)m+=`<i>${i/2+1}.</i><span class="${i===san.length-1?'now':''}">${esc(localSan(san[i]))}</span><span class="${i+1===san.length-1?'now':''}">${esc(localSan(san[i+1]||''))}</span>`;
 $('cMoves').innerHTML=m||`<span class="muted small" style="grid-column:1/-1">${g.state==='invited'?L('Accept the challenge to start'):L('No moves yet')}</span>`;
 if(m){const box=$('cMoves');box.scrollTop=box.scrollHeight}
 const pr=$('cPromo');pr.hidden=!chessPromo;if(chessPromo)pr.innerHTML=`<b>${L`Promote pawn to`}</b><div>${'qrbn'.split('').map(k=>`<button data-promo="${k}" aria-label="${{q:L('Queen'),r:L('Rook'),b:L('Bishop'),n:L('Knight')}[k]}">${pieceSvg(mine?k.toUpperCase():k)}</button>`).join('')}</div><button class="btn" style="margin-top:8px;min-height:32px" data-promo="x">${L`Cancel`}</button>`}

async function chessCommand(line,ok,tone='ok'){chessQuiet=true;try{const r=await command(line);if(ok)notify(ok,tone);return r}catch(e){notify(String(e.message).replace(/^ERR\s*/,L('Failed: ')),'bad');return null}finally{await refreshChess(true);chessQuiet=false}}
async function chessClick(d){
 if(d.chesscolor!==undefined){chessColor=+d.chesscolor;store('chess-color',chessColor);renderChessList();return}
 if(d.chessview){chessTab=d.chessview;store('chess-tab',chessTab);if(chessTab==='rating')chessRatingAt='';refreshChess(true);renderChessList();return}
 if(d.arch){try{showPgn((await command('chess archive '+d.arch)).pgn,d.arch)}catch(e){notify(e.message,'bad')}return}
 if(d.ledger){const r=await chessCommand('chess sync');if(r)notify(r.replace(/^OK sync with (\d+) nodes$/,(m,n)=>+n?L`Syncing log with nodes: ${n}`:L('No rated players heard in the last day')),'ok');chessRatingAt='';return}
 if(d.tour!==undefined){
  if(d.tour==='create'){const f=tourForm,name=($('tourName').value||'').trim();if(!name){notify(L('Enter a name'),'warn');return}
   const r=await chessCommand(`tour create ${+$('tourRounds').value} ${+$('tourHours').value} ${f.picked.join(',')} ${name}`,L('Invitations sent'));if(r){tourForm=null;tours=null;refreshChess(true)}return}
  const verb=d.tour.split(' ')[0];if((verb==='cancel'||verb==='remove')&&tourArmed!==d.tour){tourArmed=d.tour;renderTours();return}tourArmed='';
  await chessCommand('tour '+d.tour,{accept:L('You\'re in: wait for a pairing'),decline:L('Invitation declined'),start:L('Tournament started'),cancel:L('Tournament cancelled'),remove:L('Tournament deleted'),result:L('Result recorded')}[verb]);tours=null;refreshChess(true);return}
 if(d.chessrated!==undefined){chessRated=d.chessrated==='true';store('chess-rated',chessRated);renderChessList();return}
 if(d.invite){const r=await chessCommand(`chess invite ${d.invite} ${'wbr'[chessColor]}${chess.elo!==undefined&&!chessRated?' friendly':''}`);if(r){notify(L`Challenge sent: you play ${r.endsWith('white')?L('white'):L('black')}`,'ok');go('board/'+r.split(' ')[2])}return}
 const g=chessGame(param);if(!g)return;
 if(d.promo){const from=chessPromo;chessPromo=null;if(d.promo==='x'||!from){renderBoard();return}await chessMove(sqName(from.from)+sqName(from.to)+d.promo);return}
 if(d.sq!==undefined){await chessTap(+d.sq,g);return}
 const a=d.chess;
 if((a==='resign'||a==='remove')&&chessArmed!==a){chessArmed=a;renderBoard();setTimeout(()=>{if(chessArmed===a){chessArmed='';renderBoard()}},4000);return}
 chessArmed='';
 if(a==='pgn'){try{showPgn((await command(`chess pgn ${g.id}`)).pgn,`meshmesh-${g.id}.pgn`)}catch(e){notify(L`PGN unavailable: ${e.message}`,'bad')}return}
 if(a==='rematch'){const r=await chessCommand(`chess invite ${g.peer} ${g.color==='white'?'b':'w'}${g.rated===false?' friendly':''}`);if(r){notify(L`Rematch: you play ${r.endsWith('white')?L('white'):L('black')}`,'ok');go('board/'+r.split(' ')[2])}return}
 const said={accept:[L('Challenge accepted'),'ok'],decline:[g.state==='invited'?L('Challenge declined'):L('Challenge cancelled'),'muted'],draw:[g.draw_offer==='theirs'?L('Draw accepted'):L('Draw offered'),'ok'],resign:[L('You resigned'),'muted'],resend:[L('Resent'),'ok'],remove:[L('Game deleted'),'muted']}[a];
 if(!said)return;const r=await chessCommand(`chess ${a} ${g.id}`,said[0],said[1]);if(r&&a==='remove')go('chess')}
async function chessTap(s,g){
 if(!g.my_turn){notify(g.state==='playing'?L('It\'s the opponent\'s move'):g.state==='invited'?L('Accept the challenge first'):g.state==='inviting'?L('Waiting for a reply to the challenge'):L('Game over'),'muted');return}
 const d=chessDetail;if(!d||d.id!==g.id){notify(L('Loading game…'),'muted');return}
 const b=fenBoard(g.fen),own=c=>!!c&&(c===c.toUpperCase())===(g.color==='white');
 if(chessSel!==null&&s!==chessSel){const moves=d.legal.filter(m=>sqIndex(m)===chessSel&&sqIndex(m.slice(2))===s);
  if(moves.length>1){chessPromo={from:chessSel,to:s};renderBoard();return}
  if(moves.length===1){await chessMove(moves[0]);return}}
 if(own(b[s])&&d.legal.some(m=>sqIndex(m)===s))chessSel=s===chessSel?null:s;
 else{if(chessSel!==null)notify(d.check?L('Not allowed: king in check'):L('Can\'t move here'),'warn');else if(own(b[s]))notify(L('This piece can\'t move'),'muted');chessSel=null}
 renderBoard()}
async function chessMove(uci){const g=chessGame(param);chessSel=null;chessPromo=null;if(!g)return;await chessCommand(`chess move ${g.id} ${uci}`)}

