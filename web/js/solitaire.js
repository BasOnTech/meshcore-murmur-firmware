// Solitaire: Klondike with the rules and scoring of src/games/solitaire/Solitaire.cpp; played in this browser.
const SUITS=['♠','♥','♦','♣'],RANKS=['A','2','3','4','5','6','7','8','9','10','J','Q','K'];
const cSuit=c=>((c&63)/13)|0,cRank=c=>(c&63)%13,cRed=c=>cSuit(c)===1||cSuit(c)===2,cUp=c=>(c&128)!==0,isF=p=>p>=2&&p<6,isT=p=>p>=6;
const fits=(lower,upper)=>cRed(lower)!==cRed(upper)&&cRank(lower)===cRank(upper)+1,capacity=p=>p<=1?24:isF(p)?13:19;
let game=null,pick=null,hintMove=null,newArmed=0,drawNext=store('draw')===3?3:1,gameClock=null,collecting=null;
function deal(draw){const d=[...Array(52).keys()];for(let i=51;i>0;i--){const j=Math.floor(Math.random()*(i+1));[d[i],d[j]]=[d[j],d[i]]}const pile=Array.from({length:13},()=>[]);let k=0;for(let c=0;c<7;c++)for(let r=0;r<=c;r++)pile[6+c].push(d[k++]|(r===c?128:0));while(k<52)pile[0].push(d[k++]);return{pile,draw,score:0,moves:0,seconds:0,counted:false,recorded:false,undo:[]}}
function addScore(g,d){g.score=Math.max(0,g.score+d)}
function remember(g){g.undo.push(JSON.stringify([g.pile,g.score,g.moves]));if(g.undo.length>64)g.undo.shift()}
function flipTops(g){for(let p=6;p<13;p++){const t=g.pile[p];if(t.length&&!cUp(t.at(-1))){t[t.length-1]|=128;addScore(g,5)}}}
function turnStock(g){const s=g.pile[0],w=g.pile[1];if(!s.length&&!w.length)return false;remember(g);if(s.length){for(let i=0;i<g.draw&&s.length;i++)w.push(s.pop()|128)}else{while(w.length)s.push(w.pop()&~128);addScore(g,g.draw===1?-100:-20)}g.moves++;g.counted=true;return true}
function movable(g,from){const p=g.pile[from];if(from===0||!p.length)return 0;if(!isT(from))return 1;let k=0;while(k<p.length&&cUp(p[p.length-1-k]))k++;return k}
function canMove(g,from,count,to){if(from===to||!count||count>movable(g,from)||to<=1)return false;const src=g.pile[from],dst=g.pile[to],first=src[src.length-count];if(isF(to)){if(count!==1)return false;return dst.length?cSuit(first)===cSuit(dst.at(-1))&&cRank(first)===cRank(dst.at(-1))+1:cRank(first)===0}if(dst.length+count>capacity(to))return false;return dst.length?cUp(dst.at(-1))&&fits(dst.at(-1),first):cRank(first)===12}
function move(g,from,count,to){if(!canMove(g,from,count,to))return false;remember(g);const src=g.pile[from];g.pile[to].push(...src.splice(src.length-count,count));if(from===1)addScore(g,isF(to)?10:5);else if(isT(from)&&isF(to))addScore(g,10);else if(isF(from)&&isT(to))addScore(g,-15);flipTops(g);g.moves++;g.counted=true;return true}
function target(g,from,count){if(count===1&&!isF(from))for(let f=2;f<6;f++)if(canMove(g,from,1,f))return f;const whole=isT(from)&&count===g.pile[from].length;let empty=-1;for(let i=1;i<=7;i++){const to=6+((isT(from)?from-6:6)+i)%7;if(!canMove(g,from,count,to))continue;if(g.pile[to].length)return to;if(empty<0&&!whole)empty=to}return empty}
function hint(g){
 for(let from=1;from<13;from++)if(!isF(from)&&movable(g,from))for(let f=2;f<6;f++)if(canMove(g,from,1,f))return[from,1,f];
 for(let from=6;from<13;from++){const k=movable(g,from);if(!k||k===g.pile[from].length)continue;for(let to=6;to<13;to++)if(canMove(g,from,k,to))return[from,k,to]}
 if(g.pile[1].length)for(let to=6;to<13;to++)if(canMove(g,1,1,to))return[1,1,to];
 let king=false;for(let p=0;p<13;p++)if(!isF(p))g.pile[p].forEach((c,i)=>{if(cRank(c)===12&&!(isT(p)&&i===0))king=true});
 if(king)for(let from=6;from<13;from++){const k=movable(g,from);if(!k||k!==g.pile[from].length||cRank(g.pile[from][0])===12)continue;for(let to=6;to<13;to++)if(g.pile[to].length&&canMove(g,from,k,to))return[from,k,to]}
 for(let p=0;p<=1;p++)for(let i=0;i<g.pile[p].length;i++){if(p===1&&i===g.pile[p].length-1)continue;const c=g.pile[p][i];let ok=false;for(let q=2;q<6;q++){const f=g.pile[q];if(f.length?cSuit(f.at(-1))===cSuit(c)&&cRank(f.at(-1))+1===cRank(c):cRank(c)===0)ok=true}for(let to=6;to<13;to++){const t=g.pile[to];if(t.length?fits(t.at(-1),c):cRank(c)===12)ok=true}if(ok)return[0,1,1]}
 return null}
function collect(g){let best=-1,br=13,bt=0;for(let from=1;from<13;from++){if(isF(from)||!g.pile[from].length)continue;for(let f=2;f<6;f++)if(canMove(g,from,1,f)&&cRank(g.pile[from].at(-1))<br){best=from;br=cRank(g.pile[from].at(-1));bt=f}}return best>=0&&move(g,best,1,bt)}
const onFoundations=g=>g.pile.slice(2,6).reduce((n,p)=>n+p.length,0),won=g=>onFoundations(g)===52;
function finishable(g){return !g.pile[0].length&&!g.pile[1].length&&!won(g)&&g.pile.slice(6).every(p=>p.every(cUp))}
function undoMove(g){if(!g.undo.length)return false;[g.pile,g.score,g.moves]=JSON.parse(g.undo.pop());g.counted=true;return true}
function stats(){return store('solstats')||{played:0,won:0,best:0}}
function saveGame(){if(game)store('game',{pile:game.pile,draw:game.draw,score:game.score,moves:game.moves,seconds:game.seconds,counted:game.counted,recorded:game.recorded})}
function loadGame(){const g=store('game');if(!g||!Array.isArray(g.pile)||g.pile.length!==13)return null;const seen=new Set(g.pile.flat().map(c=>c&63));return seen.size===52&&g.pile.flat().length===52?{...g,undo:[]}:null}
function gameDetail(){const g=game||loadGame();return !g?L('New game'):won(g)?L('You won!'):L`${onFoundations(g)} of 52 on foundations`}
function enterGame(){if(!game)game=loadGame()||deal(drawNext);if(!gameClock)gameClock=setInterval(()=>{if(route!=='game'){clearInterval(gameClock);gameClock=null;return}if(game.counted&&!won(game)){game.seconds++;if(game.seconds%5===0)saveGame();gameStats()}},1000)}
function gameStats(){const g=game,s=stats(),t=g.seconds;$('gameStat').innerHTML=`<span>${L`Score ${g.score} · moves ${g.moves} · ${t/60|0}:${two(t%60)}${g.draw===3?L(' · draw 3'):''}`}</span><span>${L`Wins ${s.won} of ${s.played} · best ${s.best}`}</span>`;$('gameDraw').textContent=L`Draw ${drawNext}`}
function cardHtml(c,pile,index,style,sel,hinted){const up=cUp(c)||pile===1||isF(pile);return `<div class="cd${up?(cRed(c)?' r':''):' back'}${sel?' pick':''}${hinted?' hint':''}" data-pile="${pile}" data-index="${index}" style="${style}">${up?`${RANKS[cRank(c)]}<small style="font-size:.8em">${SUITS[cSuit(c)]}</small><span class="s">${SUITS[cSuit(c)]}</span>`:''}</div>`}
function renderGame(){if(!game)return;const g=game,cw=Math.min(window.innerWidth*.124,74),faceGap=Math.round(cw*.34),downGap=Math.round(cw*.14);
 const picked=(p,i)=>pick&&pick.pile===p&&i>=g.pile[p].length-pick.count,hinted=(p,i)=>hintMove&&((hintMove[0]===p&&i>=g.pile[p].length-hintMove[1])||(hintMove[2]===p&&i===g.pile[p].length-1));
 let top=`<div class="slot${hintMove&&hintMove[0]===0?' hint':''}" data-pile="0">${g.pile[0].length?`<div class="cd back" data-pile="0" data-index="0" style="top:0"></div>`:`<span style="position:absolute;inset:0;display:grid;place-items:center;color:var(--faint)">↻</span>`}</div>`;
 const w=g.pile[1],shown=w.slice(-(g.draw===3?3:1));top+=`<div class="slot" data-pile="1" style="${g.draw===3?'width:calc(var(--w)*1.1)':''}">${shown.map((c,i)=>cardHtml(c,1,w.length-shown.length+i,`left:${i*14}%;top:0`,i===shown.length-1&&picked(1,w.length-1),i===shown.length-1&&hinted(1,w.length-1))).join('')}</div><div></div>`;
 for(let f=2;f<6;f++){const p=g.pile[f];top+=`<div class="slot${hintMove&&hintMove[2]===f&&!p.length?' hint':''}" data-pile="${f}">${p.length?cardHtml(p.at(-1),f,p.length-1,'top:0',picked(f,p.length-1),false):`<span style="position:absolute;inset:0;display:grid;place-items:center;color:var(--faint);font-size:calc(var(--w)*.4)">${SUITS[f-2]}</span>`}</div>`}
 let cols='';for(let t=6;t<13;t++){const p=g.pile[t];let y=0,html='';p.forEach((c,i)=>{html+=cardHtml(c,t,i,`top:${y}px`,picked(t,i),hinted(t,i));if(i<p.length-1)y+=cUp(c)?faceGap:downGap});cols+=`<div class="col" data-pile="${t}" style="height:calc(var(--w)*1.4 + ${y}px)">${p.length?html:`<div class="slot${hintMove&&hintMove[2]===t?' hint':''}" data-pile="${t}"></div>`}</div>`}
 $('game').innerHTML=`<div class="top">${top}</div><div class="cols">${cols}</div>`;gameStats()}
function afterMove(){pick=null;hintMove=null;const g=game;
 if(finishable(g)&&!collecting){notify(L('All cards face up: collecting'));collecting=setInterval(()=>{if(!collect(g)||won(g)){clearInterval(collecting);collecting=null;afterMove()}renderGame()},110)}
 if(won(g)&&!g.recorded){g.recorded=true;const s=stats();s.played++;s.won++;s.best=Math.max(s.best,g.score);store('solstats',s);notify(L('You won!'),'ok')}
 saveGame();renderGame()}
function gameClick(el,auto){if(!el||collecting)return;const p=+el.dataset.pile,idx=el.dataset.index===undefined?-1:+el.dataset.index,g=game;
 if(p===0){pick=null;if(!turnStock(g))notify(L('Deck is empty'),'warn');afterMove();return}
 if(pick&&!auto){const same=pick.pile===p&&(idx<0||idx===g.pile[p].length-pick.count);
  if(same)auto=true;else if(canMove(g,pick.pile,pick.count,p)){move(g,pick.pile,pick.count,p);afterMove();return}}
 if(!(pick&&auto&&pick.pile===p)){const pile=g.pile[p];if(!pile.length){if(pick)notify(L('Can\'t move here'),'warn');pick=null;renderGame();return}
  let count=1;if(isT(p)){if(idx<0||!cUp(pile[idx])){pick=null;notify(L('Nothing to take here'),'warn');renderGame();return}count=pile.length-idx}pick={pile:p,count}}
 if(auto){const to=target(g,pick.pile,pick.count);if(to>=0){move(g,pick.pile,pick.count,to);afterMove()}else{notify(L('These cards have nowhere to go'),'warn');pick=null;renderGame()}return}
 renderGame()}
function newGame(){const g=game;if(g&&g.counted&&!won(g)){if(Date.now()-newArmed>4000){newArmed=Date.now();notify(L('Again: new game, this one will count as lost'),'warn');return}const s=stats();s.played++;store('solstats',s)}newArmed=0;game=deal(drawNext);pick=hintMove=null;saveGame();renderGame()}

