// Dice, the port of DIC3R (firmware "dice", docs/dice.md): the device keeps the rolls, the characters and their
// sheets, so the screen, this page and the app show the same; the page sends "dice ..." commands one by one
// and draws the answer. Dice take the shapes of the M9 screen; the newest roll tumbles.
let dice=null,diceAt=0,diceTimer=null,diceQueue=Promise.resolve(),diceSeenRoll=0,diceEdit=-1,diceArmed='',diceHero='',diceTpl='empty',diceNotesSeen=null; // diceHero: 'new' or 'name' while its field is open
let sheet=null,sheetBuild=false,sheetEditing=-1,sheetDraft={},sheetFocus=-1,sheetPanel='',sheetArmed='',sheetExport='';
const DICE_TYPES=['d4','d6','d8','d10','d12','d20','d66','d%'],DICE_MODES=[['rpg','RPG'],['grid','Warhammer'],['sheet',L('Sheet')]];
const DICE_COLORS=['#ff6b6b','#4ecdc4','#45b7d1','#ffa07a','#98d8c8','#f06292','#aed581','#ffd54f','#4dd0e1','#ba68c8','#4fc3f7','#fff176','#81c784','#dce775','#64b5f6'];
// A sheet sent or received: its news once.
function diceNews(){const d=dice;if(!d||!d.notes||d.notes===diceNotesSeen)return;if(diceNotesSeen!==null)notify(d.note,d.send&&d.send.state==='failed'?'warn':'info');diceNotesSeen=d.notes}
async function loadDice(){try{dice=await request('/api/dice');diceAt=Date.now();diceNews();if(route==='dice'&&dice.mode==='sheet')await sheetSync()}catch{if(!dice)dice=false}}
function enterDice(){diceEdit=-1;diceArmed='';diceHero='';sheetEditing=-1;sheetFocus=-1;sheetArmed='';loadDice().then(()=>{if(route==='dice')renderDice()});if(diceTimer)return;
 diceTimer=setInterval(async()=>{if(route!=='dice'){clearInterval(diceTimer);diceTimer=null;return}const f=document.activeElement;if(sheetEditing>=0||sheetFocus>=0||f&&$('diceView').contains(f)&&/INPUT|SELECT|TEXTAREA/.test(f.tagName))return;await loadDice();if(route==='dice')renderDice()},2000)}
function diceTile(){const d=dice;if(!d||!hasModule('dice'))return[];const r=d.results[d.results.length-1];return[['dice','dice',r?'warn':'muted',L('Dice'),r?`${r.label||r.formula}${r.special?'':' = '+r.total}`:'RPG · Warhammer']]}
// One command at a time (a function makes the line from the state the previous one left); the answer "OK … {json}" replaces the state.
function diceDo(line,done){diceQueue=diceQueue.then(async()=>{try{if(typeof line==='function')line=line(dice);const r=await command('dice '+line),j=typeof r==='string'?r.indexOf('{'):-1;if(j>=0){dice=JSON.parse(r.slice(j));diceAt=Date.now();diceNews()}if(dice&&dice.mode==='sheet')await sheetSync();if(done)done(r);if(route==='dice')renderDice()}catch(e){notify(e.message.replace(/^ERR /,''),'bad')}});return diceQueue}
const diceParts=r=>r.parts.map(p=>{const a=Math.abs(p);return{v:a>>2,k:a&3,neg:p<0}});
const diceVal=(v,k)=>k===3?(v>=100?'00':String(v).padStart(2,'0')):String(v);
function dieSvg(type,v,k,neg){
 const top={d4:4,d6:6,d8:8,d10:10,d12:12,d20:20}[type]||0,fill=neg?'#8d99a6':k>=2?'#1fc2ae':top&&v===top?'#4cc26b':top>=4&&v===1?'#e5564d':'#e4e9ee',face=top>=4&&v===1&&!neg?'#e4e9ee':'#080c11';
 const poly=(n,r,cy=0)=>[...Array(n)].map((_,i)=>{const a=-Math.PI/2+i*2*Math.PI/n;return (r*Math.cos(a)).toFixed(1)+','+(cy+r*Math.sin(a)).toFixed(1)}).join(' ');
 let shape,ty=5;
 if(type==='d4'){shape=`<polygon points="0,-15 -16,12 16,12"/>`;ty=9}
 else if(type==='d6'){shape=`<rect x="-13" y="-13" width="26" height="26" rx="5"/>`;if(v>=1&&v<=6){const o=6.5,pip=(x,y)=>`<circle cx="${x*o}" cy="${y*o}" r="2.6" fill="${face}"/>`;let p='';if(v&1)p+=pip(0,0);if(v>=2)p+=pip(-1,-1)+pip(1,1);if(v>=4)p+=pip(1,-1)+pip(-1,1);if(v===6)p+=pip(-1,0)+pip(1,0);return `<svg viewBox="-16 -16 32 32"><g fill="${fill}">${shape}</g>${p}</svg>`}}
 else if(type==='d8')shape=`<polygon points="0,-15 -14,0 0,15 14,0"/>`;
 else if(type==='d10')shape=`<polygon points="0,-15 -14,2 0,13 14,2"/>`;
 else if(type==='d12')shape=`<polygon points="${poly(5,15,1)}"/>`;
 else if(type==='d20')shape=`<polygon points="${poly(6,15)}"/><polygon points="0,-10 -10,7 10,7" fill="none" stroke="#000" stroke-opacity=".25"/>`;
 else{shape=`<rect x="-15.5" y="-10" width="31" height="20" rx="4"/>`}
 const t=diceVal(v,k);return `<svg viewBox="-16 -16 32 32"><g fill="${fill}">${shape}</g><text y="${ty}" text-anchor="middle" font-size="${t.length>2?10:13}" font-weight="700" fill="${face}">${t}</text></svg>`}
// The type of each die from the formula: "2d6+d20" gives d6, d6, d20.
function diceShapes(formula){const out=[];for(const m of formula.matchAll(/([+-]?)(\d*)d(%|\d+)|([+-]?)(\d+)/g)){if(m[3]!==undefined){const n=+(m[2]||1),t=m[3]==='%'?'d%':'d'+m[3];for(let i=0;i<n;i++)out.push(t)}else out.push('n')}return out}
function diceRollCard(r,spin){
 if(!r)return `<div class="card droll"><div class="empty" style="padding:28px 8px">${L`${ic('dice')}No rolls yet`}<small>${L`Tap “Roll” or enter a formula: 2d6+1, d20, 4d6-2, d%, d66`}</small></div></div>`;
 const parts=diceParts(r),types=r.dice||diceShapes(r.formula);let faces='',many=parts.length>14||r.more,j=0;
 if(many)faces=`<div class="dfaces many">${parts.map((p,i)=>(i?(p.neg?' − ':' + '):p.neg?'−':'')+diceVal(p.v,p.k)).join('')}${r.more?' …':''}</div>`;
 else faces=`<div class="dfaces ${spin?'spin':''}">${parts.map(p=>{let t=types[j++];while(t==='n'&&p.k!==1)t=types[j++];return p.k===1?`<span class="dnum">${p.neg?'−':'+'}${p.v}</span>`:dieSvg(t||'',p.v,p.k,p.neg)}).join('')}</div>`;
 const sum=parts.map((p,i)=>(i?(p.neg?' − ':' + '):p.neg?'−':'')+diceVal(p.v,p.k)).join('');
 const ret=r.fail?`<span class="bad">${r.fail===1?L('Critical failure'):L`Failure, d4: ${r.fail}`}</span> `:r.successes?`<span class="ok">${r.successes>1?L`Success ×${r.successes}`:L('Success')}</span> `:'';
 return `<div class="card droll"><div class="head">${r.label?`<b>${esc(r.label)}</b> · `:''}${esc(diceReadable(r.formula))}</div>${faces}<div class="dsum"><small>${ret}${r.special?L('d66 and d%: each die separately'):parts.length>1&&!many?sum:''}</small>${r.special?'':`<b><i>=</i>${r.total}</b>`}</div></div>`}
function diceRpg(d){
 const last=d.results[d.results.length-1],spin=last&&last.n!==diceSeenRoll;if(last)diceSeenRoll=last.n;const p=d.pool,b=(a,t,cls='')=>`<button class="btn ${cls}" data-dice="${a}">${t}</button>`;
 const hist=d.results.slice(0,-1).reverse().map(r=>`<div><span>${esc(r.label||r.formula)}</span><b>${r.special?diceParts(r).map(x=>diceVal(x.v,x.k)).join(' '):r.total}</b></div>`).join('');
 let saved=d.rolls.map((r,i)=>`<span style="display:inline-flex;align-items:center;gap:2px"><button class="btn" style="--c:${DICE_COLORS[r.color]||DICE_COLORS[0]}" data-dice="saved roll ${i}">${esc(r.name)} <small>${esc(diceReadable(r.roll||r.formula))}</small></button><button class="btn ed" data-dedit="${i}" title="${L('Edit')}">✎</button></span>`).join('');
 let editor='';
 if(diceEdit>=0){const r=diceEdit<d.rolls.length?d.rolls[diceEdit]:{name:'',formula:p.text,color:0},isNew=diceEdit>=d.rolls.length,armed=diceArmed==='roll'+diceEdit;
  editor=`<div class="card pad dedit"><b>${isNew?L('New roll'):L('Roll')}</b><input id="drName" maxlength="39" placeholder="${L('Name, e.g. “Fireball”')}" value="${esc(r.name)}"><input id="drFormula" maxlength="27" placeholder="${L('Formula: 8d6, d20+5')}" value="${esc(r.formula)}" autocapitalize="off" autocomplete="off">
   ${isNew?'':`<div class="dcolors">${DICE_COLORS.map((c,i)=>`<button style="--c:${c}" class="${i===r.color?'on':''}" data-dice="saved color ${diceEdit} ${i}" title="${L('Color')}"></button>`).join('')}</div>`}
   <div class="btns">${b('dsave',L('Save'),'primary')}${b('dcancel',L('Cancel'))}${isNew?'':b('ddel',armed?L('Really delete?'):L('Delete'),armed?'danger armed':'danger')}</div></div>`}
 return `<div class="dicegrid"><div>${diceRollCard(last,spin)}${hist?`<h3>${L`Earlier`}</h3><div class="card dhist" style="padding:4px 8px">${hist}</div>`:''}</div>
  <div><div class="card"><div class="dpool">${esc(p.text)}</div></div>
   <div class="dstep">${b('count -1','−')}<span>${L`Dice`}<b>${p.count}</b></span>${b('count 1','+')}${b('count r','R','soft')}</div>
   <div class="dtypes">${DICE_TYPES.map(t=>`<button class="btn ${t===p.type?'on':''}" data-dice="type ${t}">${t}</button>`).join('')}</div>
   <div class="dstep">${b('mod -1','−')}<span>${L`Modifier`}<b>${p.mod>0?'+':''}${p.mod}</b></span>${b('mod 1','+')}${b('mod r','R','soft')}</div>
   <button class="btn primary" style="width:100%;min-height:52px;font-size:17px;margin-top:6px" data-dice="roll">${L`${ic('dice')}Roll ${esc(p.text)}`}</button>
   <div style="display:flex;gap:6px;margin-top:8px"><input id="dFormula" placeholder="${L('Formula: 3d8+2')}" maxlength="27" autocapitalize="off" autocomplete="off" style="flex:1;min-width:0">${b('formula',L('Roll'))}</div></div></div>
  <h3>${L`Saved rolls`}</h3><div class="dsaved">${saved||`<span class="muted small" style="padding:4px">${L`None yet: save a formula with a name to roll it with one tap`}</span>`}</div>
  ${diceEdit<0?`<button class="btn" style="width:100%;margin-top:10px" data-dedit="${d.rolls.length}">${L`+ Add roll`}</button>`:''}${editor}`}
function diceGrid(d){
 const g=d.grid,b=(a,t,cls='')=>`<button class="btn ${cls}" data-dice="${a}">${t}</button>`,top={d66:66,'d%':100}[g.type]||+g.type.slice(1);
 const cells=g.values.map((v,i)=>{const chosen=i<g.chosen,rolled=chosen&&g.rolled,pass=!g.threshold_on||v>=g.threshold;
  return `<button class="${rolled?(pass?'p':'f'):chosen?'c':''}${i===g.chosen-1?' last':''}" data-dice="grid choose ${i+1===g.chosen?i:i+1}">${chosen&&rolled?diceVal(v,g.type==='d%'?3:0):chosen?'·':''}</button>`}).join('');
 const sum=g.rolled?g.values.slice(0,g.chosen).reduce((a,v)=>a+v,0):0;
 const stat=!g.chosen?`<span class="muted">${L`Tap a die: the roll takes it and all before it`}</span>`:g.rolled&&g.threshold_on?`${L`Successes:`} <b class="ok">${g.successes}</b> ${L`of ${g.chosen} (${g.threshold}+)`}`:g.rolled?`${L`${g.chosen} × ${g.type} · total`} <b>${sum}</b>`:`${L`Selected:`} <b>${g.chosen}</b> × ${g.type}`;
 return `<div class="whgrid">${cells}</div><div class="whstat">${stat}</div>
  <div class="btns">${b('grid row',L('+5 dice'),g.size>=50?'" disabled data-x="':'')}${b('grid roll',L`${ic('dice')}Roll`,'primary')}${b('grid reset',L('Reset'))}</div>
  <div class="card pad" style="margin-top:12px"><div style="display:flex;align-items:center;gap:12px"><button class="sw ${g.threshold_on?'on':''}" data-dice="grid threshold ${g.threshold_on?'off':g.threshold}" aria-label="${L('Success threshold')}"></button><b style="flex:1">${L`Success threshold`}</b><span class="${g.threshold_on?'warn':'faint'}" style="font-size:20px;font-weight:700">${g.threshold}+</span></div>
   <input type="range" min="2" max="${top}" value="${g.threshold}" id="dThreshold" style="width:100%;accent-color:var(--accent);margin-top:12px" ${g.threshold_on?'':'disabled'}>
   <h3 style="margin-left:0">${L`Die`}</h3><div class="dtypes">${DICE_TYPES.map(t=>`<button class="btn ${t===g.type?'on':''}" data-dice="grid type ${t}">${t}</button>`).join('')}</div></div>`}
// The character sheet (mode "sheet"): blocks in rows of twelve columns, as on the M9. A tap rolls a stat's check
// or an ability, pips mark, steppers change values; the builder edits blocks one by one ("dice sheet set I FIELD
// VALUE"), so the device checks codes and formulas. The sheet comes from "dice sheet" when its revision changes.
const SHEET_KINDS=[['stat',L('Stat')],['track',L('Track')],['pips',L('Marks')],['ability',L('Ability')],['note',L('Note')],['header',L('Header')]];
const SHEET_WIDTHS=['1/6','1/4','1/3','1/2',L('all')],SHEET_RULES=[L('Plain number'),L('D&D: modifier'),L('Bonus to d20'),L('R.E.T.: die by level')];
const retDie=n=>n<3?'d6'+(n-3):['d6','d8','d10','d12','d20','d100'][n-3];
const diceReadable=f=>String(f||'').replace(/(^|[^a-z0-9])r([0-8])/g,(m,a,n)=>a+retDie(+n));
async function sheetSync(){const d=dice;if(!d||!d.sheet||d.mode!=='sheet'&&route==='dice'&&!sheetBuild)return;
 if(sheet&&sheet.rev===d.sheet.rev&&sheet.character===d.character)return;
 try{sheet=diceJson(await command('dice sheet'))}catch{}}
// A command's JSON: the whole answer, or after "OK word".
const diceJson=r=>typeof r==='string'?JSON.parse(r.slice(r.indexOf('{'))):r;
function statSvg(shape,value,derived){
 const poly=(n,r)=>[...Array(n)].map((_,i)=>{const a=-Math.PI/2+i*2*Math.PI/n;return (r*Math.cos(a)).toFixed(1)+','+(r*Math.sin(a)).toFixed(1)}).join(' ');
 const f=['<circle r="27"/>','<rect x="-26" y="-26" width="52" height="52" rx="9"/>','<path d="M-25,-27H25V7L0,29L-25,7Z"/>','<polygon points="0,-30 30,0 0,30 -30,0"/>',`<polygon points="${poly(6,29)}"/>`][shape]||'<circle r="27"/>';
 const v=String(value);return `<svg viewBox="-32 -32 64 64"><g fill="var(--c)" fill-opacity=".22" stroke="var(--c)" stroke-width="3"${derived?' stroke-dasharray="5 3"':''}>${f}</g><text y="${v.length>3?5:8}" text-anchor="middle" font-size="${v.length>3?16:v.length>2?20:24}" font-weight="700" fill="${value==='?'?'var(--bad)':derived?'var(--info)':'var(--ink)'}">${esc(v)}</text></svg>`}
function sheetBlock(b,i){
 const c=DICE_COLORS[b.c]||DICE_COLORS[0],span=[2,3,4,6,12][b.w]??12,mspan=[2,3,2,6,6][b.w]??6,st=`style="--c:${c};--span:${span};--mspan:${mspan}"`,step=(d,t)=>`<button data-sheet="${i} ${d>0?'+':''}${d}">${t??(d>0?'+':'−')+(Math.abs(d)>1?Math.abs(d):'')}</button>`;
 const tools=sheetBuild?`<div class="bedit"><button data-sheetop="up ${i}" title="${L('Up')}">↑</button><button data-sheetop="down ${i}" title="${L('Down')}">↓</button><button data-sheetop="edit ${i}" title="${L('Edit')}">✎</button><button class="${sheetArmed==='del'+i?'armed':''}" data-sheetop="del ${i}" title="${L('Delete')}">${sheetArmed==='del'+i?L('Sure?'):'✕'}</button></div>`:'';
 if(sheetEditing===i)return sheetForm(b,i);
 switch(b.k){
 case 0:{const v=b.bad?'?':(b.r===2&&b.v>=0?'+':'')+b.v,act=!sheetBuild&&b.roll;
  return `<div class="card blk bstat${act?' act':''}" ${st} ${act?`data-sheet="act ${i}" title="${esc(diceReadable(b.roll))}"`:''}>${statSvg(b.s||0,v,!!b.f)}<b>${esc(b.name)}</b>${b.b&&!b.bad?`<span class="bbadge${b.r===3?' ret':''}">${esc(b.b)}</span>`:''}${!b.f&&!sheetBuild?`<div class="bstep">${step(-1)}${step(1)}</div>`:''}${tools}</div>`}
 case 1:{const pct=b.x?Math.max(0,Math.min(100,b.v*100/b.x)):0,low=b.x&&b.v*4<=b.x;
  return `<div class="card blk btrack" ${st}><div class="top"><b>${esc(b.name)}</b>${sheetFocus===i?`<span class="vin"><input id="sheetVal" type="number" value="${b.v}" inputmode="numeric"><button class="btn primary" data-sheetop="val ${i}">OK</button></span>`:`<button class="val${low||b.v<=0?' bad':''}" data-sheetop="focus ${i}" title="${L('Type a value')}">${b.v}${b.x?`<small> / ${b.x}</small>`:''}</button>`}</div>
   ${b.x?`<div class="bar"><i style="width:${pct}%${low?';background:var(--bad)':''}"></i></div>`:''}${b.f?`<small class="faint">${L`max = ${esc(b.f)}`}</small>`:''}${sheetBuild?'':`<div class="steps">${step(-5)}${step(-1)}${step(1)}${step(5)}</div>`}${tools}</div>`}
 case 2:return `<div class="card blk bpips" ${st}><b>${esc(b.name)}</b><div class="pips">${[...Array(b.x||0)].map((_,k)=>`<button class="${k<b.v?'on':''}" data-sheet="${i} set ${k<b.v&&k===b.v-1?k:k+1}" aria-label="${k+1}"></button>`).join('')}</div>${tools}</div>`;
 case 3:{const roll=b.roll?diceReadable(b.roll):b.bad?'?':'',cost=b.use&&b.sp?`−${b.sp} ${esc(b.use)}`:'',act=!sheetBuild&&(b.roll||cost);
  return `<div class="card blk babil${act?' act':''}" ${st} ${act?`data-sheet="act ${i}"`:''}><div class="main"><b>${esc(b.name)}</b>${b.note?`<small data-sheetnote>${esc(b.note)}</small>`:''}</div><span class="side${b.bad?' bad':''}">${esc(roll)}${roll&&cost?'<br>':''}${cost?`<em>${cost}</em>`:''}</span>${tools}</div>`}
 case 4:return `<div class="card blk bnote" ${st}><small>${esc(b.name)}</small><p>${b.note?esc(b.note):`<span class="faint">${L`Empty: fill it in the builder`}</span>`}</p>${tools}</div>`;
 default:return `<div class="blk bhead" ${st}><b>${esc(b.name)}</b>${tools}</div>`}}
// The builder's form: the fields of the block's kind; Save sends the changed ones.
function sheetForm(b,i){
 const x=sheetDraft,kind=x.k,f=(name,label,input)=>`<label>${label}${input}</label>`,inp=(field,attrs='')=>`<input data-sf="${field}" value="${esc(x[field]??'')}" ${attrs}>`,seg=(field,items)=>`<div class="seg">${items.map((t,k)=>`<button class="${x[field]===k?'on':''}" data-sfset="${field} ${k}">${t}</button>`).join('')}</div>`;
 let h=`<div class="card sform" style="--c:${DICE_COLORS[x.c]||DICE_COLORS[0]}"><b>${SHEET_KINDS[kind][1]}</b>
  <div class="two">${f('name',L('Name'),inp('name','maxlength="39"'))}${kind<4?f('code',L('Code for formulas'),inp('code','maxlength="7" autocapitalize="off" autocomplete="off" placeholder="dex"')):''}</div>
  ${f('',L('Kind'),seg('k',SHEET_KINDS.map(k=>k[1])))}${f('',L('Width'),seg('w',SHEET_WIDTHS))}
  ${f('',L('Color'),`<div class="dcolors">${DICE_COLORS.map((c,k)=>`<button style="--c:${c}" class="${k===x.c?'on':''}" data-sfset="c ${k}"></button>`).join('')}</div>`)}`;
 if(kind===0)h+=f('',L('Shape'),`<div class="seg shapes">${[0,1,2,3,4].map(k=>`<button class="${(x.s||0)===k?'on':''}" data-sfset="s ${k}">${statSvg(k,'',false)}</button>`).join('')}</div>`)+f('',L('Rule'),seg('r',SHEET_RULES))
  +`<div class="two">${f('value',L('Value'),inp('value','type="number" inputmode="numeric"'))}${f('formula',L('Or compute'),inp('formula','maxlength="31" autocapitalize="off" autocomplete="off" placeholder="10+@dex"'))}</div>`;
 if(kind===1)h+=`<div class="two">${f('value',L('Now'),inp('value','type="number"'))}${f('max',L('Maximum (0: none)'),inp('max','type="number"'))}</div>${f('formula',L('Or the maximum by a formula'),inp('formula','maxlength="31" autocapitalize="off" autocomplete="off" placeholder="@body*2"'))}`;
 if(kind===2)h+=`<div class="two">${f('value',L('Marked'),inp('value','type="number"'))}${f('max',L('Total (1–12)'),inp('max','type="number"'))}</div>`;
 if(kind===3)h+=`${f('formula',L('Roll'),inp('formula','maxlength="31" autocapitalize="off" autocomplete="off" placeholder="d20+@dex+@pb"'))}<div class="two">${f('use',L('Takes from the block (code)'),inp('use','maxlength="7" autocapitalize="off" placeholder="mana"'))}${f('spend',L('How many'),inp('spend','type="number"'))}</div>`;
 if(kind===3||kind===4)h+=f('note',L('Description'),`<textarea data-sf="note" maxlength="200" rows="3">${esc(x.note||'')}</textarea>`);
 if(kind<4)h+=`<p class="small muted" style="margin:0">${L`Formulas: @code is the block's value (for D&D its modifier, for R.E.T. the die of its level), @code! the value itself; + − * / and brackets, division rounds down. Rolls: d20+@dex+@pb, 2d6+@str, r3+@fine!`}</p>`;
 const armed=sheetArmed==='del'+i;
 return h+`<div class="btns"><button class="btn primary" data-sheetop="save ${i}">${L`Save`}</button><button class="btn" data-sheetop="cancel">${L`Cancel`}</button><button class="btn danger${armed?' armed':''}" data-sheetop="del ${i}">${armed?L('Really delete?'):L('Delete')}</button></div></div>`}
function sheetDraftOf(b){return{k:b.k,w:b.w,c:b.c,s:b.s||0,r:b.r||0,name:b.name,code:b.code||'',value:b.k===0&&b.f?(b.raw??b.v):b.v??0,max:b.k===1?(b.m??b.x??0):b.x??0,formula:b.f||'',use:b.use||'',spend:b.sp||0,note:b.note||''}}
function sheetLast(d){
 const r=d.results[d.results.length-1];if(!r)return '';const parts=diceParts(r),types=r.dice||diceShapes(r.formula);let j=0;
 const faces=parts.slice(0,8).map(p=>{if(p.k===1)return `<span class="dnum">${p.neg?'−':'+'}${p.v}</span>`;let t=types[j++];while(t==='n')t=types[j++];return dieSvg(t||'',p.v,p.k,p.neg)}).join('');
 const ret=r.fail?`<span class="bad">${r.fail===1?L('Critical failure'):L`Failure, d4: ${r.fail}`}</span>`:r.successes?`<span class="ok">${r.successes>1?L`Success ×${r.successes}`:L('Success')}</span>`:'';
 return `<div class="card dlast"><div class="faces${r.n!==diceSeenRoll?' spin':''}">${faces}</div><div class="main">${r.label?`<b>${esc(r.label)}</b> · `:''}${esc(diceReadable(r.formula))}${ret?'<br>'+ret:''}</div>${r.special?'':`<span class="tot">${r.total}</span>`}</div>`}
function diceSheet(d){
 if(!d.sheet)return `<div class="empty">${ic('dice')}${L`The character sheet comes with a firmware update`}</div>`;
 const s=sheet;if(!s||s.character!==d.character)return `<div class="empty">${L`Loading…`}</div>`;
 const last=sheetLast(d);const r=d.results[d.results.length-1];if(r)diceSeenRoll=r.n;
 let panel='';
 if(sheetPanel==='send'){const cs=peers.filter(p=>p.type===1);panel=`<div class="card pad spanel"><b>${L`Send the sheet to a contact`}</b><p class="small muted" style="margin:4px 0 8px">${L`The sheet goes as MeshCore direct messages in parts, each acknowledged. A Murmur receiver is offered to accept it.`}</p>${cs.length?cs.map(p=>`<button class="row" data-sheetop="send ${p.id}">${avatar(p.id,p.name,1)}<span class="main"><b>${esc(p.name)}</b><small>${pathText(p)}</small></span><span class="side acc">${L`Send ${ic('next')}`}</span></button>`).join(''):`<p class="muted">${L`No chat contacts`}</p>`}</div>`}
 if(sheetPanel==='share')panel=`<div class="card pad spanel"><b>${L`The sheet as text`}</b><p class="small muted" style="margin:4px 0 8px">${L`One line: send it in any chat and paste it on another device.`}</p><textarea id="sheetText" rows="4" readonly>${esc(sheetExport)}</textarea><div class="btns"><button class="btn" data-sheetop="copy">${L`Copy`}</button></div>
  <b style="display:block;margin-top:12px">${L`Add a character from text`}</b><textarea id="sheetImport" rows="3" placeholder="MMS1~N|…" autocapitalize="off" autocomplete="off"></textarea><div class="btns"><button class="btn primary" data-sheetop="import">${L`Add`}</button></div></div>`;
 if(sheetPanel==='template'){const a=sheetArmed.startsWith('tpl ')?sheetArmed.slice(4):'';panel=`<div class="card pad spanel"><b>${L`Replace the sheet with a template`}</b><p class="small muted" style="margin:4px 0 8px">${L`All blocks of this character will be replaced.`}</p><div class="btns">${[['dnd','D&D 5e'],['ret',L('R.E.T.')],['empty',L('Empty')]].map(([t,n])=>`<button class="btn${a===t?' danger armed':''}" data-sheetop="tpl ${t}">${a===t?L`Sure: ${n}?`:n}</button>`).join('')}</div></div>`}
 const tools=`<div class="stools"><button class="btn${sheetBuild?' primary':''}" data-sheetop="build">${sheetBuild?L('Done'):L('✎ Builder')}</button><button class="btn${sheetPanel==='send'?' on':''}" data-sheetop="panel send">${L`Send`}</button><button class="btn${sheetPanel==='share'?' on':''}" data-sheetop="panel share">${L`Text`}</button>${sheetBuild?`<button class="btn${sheetPanel==='template'?' on':''}" data-sheetop="panel template">${L`Template`}</button>`:''}</div>`;
 const blocks=s.blocks.map((b,i)=>sheetBlock(b,i)).join('');
 const add=sheetBuild?`<div class="sadd"><span class="muted small">${L`Add a block:`}</span>${SHEET_KINDS.map(([k,n])=>`<button class="btn" data-sheetop="add ${k}">${n}</button>`).join('')}<span class="faint small">${L`${s.blocks.length} of 64 · notes have ${s.notes_free} bytes left`}</span></div>`:'';
 return tools+panel+last+(s.blocks.length?`<div class="dsheet">${blocks}</div>`:`<div class="empty">${ic('dice')}${L`The sheet is empty`}<small>${L`Open the builder: blocks or a D&D, R.E.T. template`}</small></div>`)+add}
// Pieces of at most 180 bytes ("dice sheet put K/N TEXT"): a BLE write carries 255.
async function sheetUpload(text){
 const pieces=sheetPieces(text);
 diceQueue=diceQueue.then(async()=>{try{let r='';for(let k=0;k<pieces.length;k++)r=await command(`dice sheet put ${k+1}/${pieces.length} ${pieces[k]}`);
  const j=r.indexOf('{');if(j>=0)dice=JSON.parse(r.slice(j));await command('dice mode sheet').then(r=>{const j=r.indexOf('{');if(j>=0)dice=JSON.parse(r.slice(j))});sheetPanel='';await sheetSync();notify(L('Character added'),'ok')}
  catch(e){notify(e.message.replace(/^ERR /,''),'bad')}if(route==='dice')renderDice()});return diceQueue}
// Save: the fields that changed, kind first and the maximum before the value (pips keep within it).
function sheetSave(i){
 const b=sheet.blocks[i],o=sheetDraftOf(b),x=sheetDraft,order=[['k','kind'],['name','name'],['code','code'],['w','width'],['c','color'],['s','shape'],['r','rule'],['max','max'],['value','value'],['formula','formula'],['use','use'],['spend','spend'],['note','note']];
 if(!String(x.name).trim()&&x.k!==4){notify(L('A name is needed'),'warn');return}
 const lines=order.filter(([k])=>String(x[k]??'')!==String(o[k]??'')).map(([k,f])=>`dice sheet set ${i} ${f} ${f==='note'?String(x[k]).replace(/\r/g,'').replace(/\n/g,'\\n'):String(x[k]).trim()}`);
 diceQueue=diceQueue.then(async()=>{let good=true;for(const l of lines){try{const r=await command(l),j=r.indexOf('{');if(j>=0)dice=JSON.parse(r.slice(j))}catch(e){notify(e.message.replace(/^ERR /,''),'bad');good=false;break}}
  if(good){sheetEditing=-1;sheetArmed=''}await sheetSync();if(route==='dice')renderDice()});return diceQueue}
async function sheetOp(a){
 const sp=a.indexOf(' '),op=sp<0?a:a.slice(0,sp),arg=sp<0?'':a.slice(sp+1),s=sheet;
 switch(op){
 case 'build':sheetBuild=!sheetBuild;sheetEditing=-1;sheetArmed='';sheetPanel='';renderDice();return;
 case 'panel':sheetPanel=sheetPanel===arg?'':arg;sheetArmed='';renderDice();
  if(sheetPanel==='share'){sheetExport='';try{sheetExport=diceJson(await command('dice sheet export')).text}catch(e){notify(e.message,'bad')}renderDice()}return;
 case 'copy':copyText(sheetExport,L('Copied'));return;
 case 'import':{const t=$('sheetImport').value.trim();if(!t.startsWith('MMS1~')){notify(L('Not a Murmur sheet (MMS1)'),'warn');return}return sheetUpload(t)}
 case 'send':sheetPanel='';return diceDo('sheet send '+arg);
 case 'tpl':if(sheetArmed!=='tpl '+arg){sheetArmed='tpl '+arg;renderDice();return}sheetArmed='';sheetPanel='';return diceDo('sheet template '+arg);
 case 'add':return diceDo('sheet add '+arg,r=>{const n=+((r||'').match(/added (\d+)/)||[])[1];if(sheet&&sheet.blocks[n]){sheetEditing=n;sheetDraft=sheetDraftOf(sheet.blocks[n])}});
 case 'up':case 'down':{const i=+arg,j=op==='up'?i-1:i+1;if(!s||j<0||j>=s.blocks.length)return;return diceDo(`sheet move ${i} ${j}`)}
 case 'edit':sheetEditing=+arg;sheetDraft=sheetDraftOf(s.blocks[+arg]);sheetArmed='';renderDice();$('diceView').querySelector('[data-sf="name"]')?.focus();return;
 case 'cancel':sheetEditing=-1;sheetArmed='';renderDice();return;
 case 'del':{const i=+arg;if(sheetArmed!=='del'+i){sheetArmed='del'+i;renderDice();return}sheetArmed='';sheetEditing=-1;return diceDo('sheet del '+i)}
 case 'save':return sheetSave(+arg);
 case 'focus':sheetFocus=+arg;renderDice();$('sheetVal')?.select();return;
 case 'val':{const v=$('sheetVal').value.trim();sheetFocus=-1;if(!/^[+-]?\d+$/.test(v)){renderDice();return}return diceDo(`sheet ${arg} set ${parseInt(v,10)}`)}
 }}
function renderDice(){
 const v=$('diceView'),d=dice;if(!v)return;
 if(!d){v.innerHTML=`<div class="empty">${ic('dice')}${d===false?L('Device firmware has no dicer: update Murmur'):L('Loading…')}</div>`;return}
 const heroArmed=diceArmed==='hero';
 const hero=diceHero?`<div class="dhero"><input id="dHeroName" maxlength="23" placeholder="${L('Character name')}" value="${diceHero==='name'?esc(d.characters[d.character]):''}" style="flex:1;min-width:0"><button class="btn primary" data-dice="herosave">${diceHero==='new'?L('Create'):L('Save')}</button><button class="btn" data-dice="herocancel">${L`Cancel`}</button></div>${diceHero==='new'&&d.sheet?`<div class="seg dtpl">${[['empty',L('Empty sheet')],['dnd','D&D 5e'],['ret',L('R.E.T. (Mind, Emotions, Body)')]].map(([t,n])=>`<button class="${diceTpl===t?'on':''}" data-dice="tpl ${t}">${n}</button>`).join('')}</div>`:''}`:`<div class="dhero"><select id="dHero" aria-label="${L('Character')}">${d.characters.map((n,i)=>`<option value="${i}" ${i===d.character?'selected':''}>${esc(n)}${i?'':L(' (shared set)')}</option>`).join('')}${d.characters.length<6?`<option value="new">${L`+ New character…`}</option>`:''}</select>
  ${d.character?`<button class="btn" data-dice="heroname">${L`Name`}</button><button class="btn ${heroArmed?'danger armed':'danger'}" data-dice="herodel">${heroArmed?L('Really delete?'):L('Delete')}</button>`:''}</div>`;
 const tabs=`<div class="tabs">${DICE_MODES.map(([m,n])=>`<button class="${d.mode===m||m==='sheet'&&d.mode==='counters'?'on':''}" data-dice="mode ${m}">${n}</button>`).join('')}</div>`;
 const offer=d.offer?`<div class="card pad dofr">${ic('dice')}<span style="flex:1;min-width:0">${L`Sheet «${esc(d.offer.name)}» from ${esc(d.offer.from)}`}</span><button class="btn primary" data-dice="accept">${L`Accept`}</button><button class="btn" data-dice="sheet offer decline">${L`Decline`}</button></div>`:'';
 const sending=d.send&&d.send.state==='sending'?`<p class="small muted dsend">${L`Sending the sheet: ${esc(d.send.to)}, part ${d.send.part+1} of ${d.send.parts}`}</p>`:'';
 v.innerHTML=tabs+offer+sending+hero+(d.mode==='grid'?diceGrid(d):d.mode==='sheet'||d.mode==='counters'?diceSheet(d):diceRpg(d))}
async function diceAct(a){
 const d=dice;if(!d)return;
 if(a.startsWith('count ')||a.startsWith('mod ')||a.startsWith('type ')){const v=a.split(' ')[1];
  return diceDo(d=>{let n=d.pool.count,t=d.pool.type,m=d.pool.mod;if(a.startsWith('count '))n=v==='r'?1:Math.max(1,Math.min(99,n+ +v));else if(a.startsWith('mod '))m=v==='r'?0:Math.max(-99,Math.min(99,m+ +v));else t=v;return `pool ${n} ${t} ${m}`})}
 if(a==='formula'){const f=$('dFormula').value.trim();if(!f)return;return diceDo('roll '+f,()=>{})}
 if(a==='dsave'){const n=$('drName').value.trim(),f=$('drFormula').value.trim();if(!n||new TextEncoder().encode(n).length>39){notify(L('Name: 1 to 39 bytes'),'warn');return}if(!f){notify(L('Formula required'),'warn');return}
  const i=diceEdit;return diceDo(i<d.rolls.length?`saved edit ${i} ${f.replace(/\s+/g,'')} ${n}`:`saved add ${f.replace(/\s+/g,'')} ${n}`,()=>{diceEdit=-1})}
 if(a==='dcancel'){diceEdit=-1;diceArmed='';renderDice();return}
 if(a==='ddel'){if(diceArmed!=='roll'+diceEdit){diceArmed='roll'+diceEdit;renderDice();return}const i=diceEdit;diceArmed='';return diceDo('saved del '+i,()=>{diceEdit=-1})}
 if(a.startsWith('tpl ')){diceTpl=a.slice(4);renderDice();$('dHeroName')?.focus();return}
 if(a==='accept')return diceDo('sheet offer accept',()=>diceDo('mode sheet'));
 if(a==='heroname'){diceHero='name';renderDice();$('dHeroName').focus();return}
 if(a==='herocancel'){diceHero='';renderDice();return}
 if(a==='herosave'){const n=$('dHeroName').value.trim();if(!n||new TextEncoder().encode(n).length>23){notify(L('Name: 1 to 23 bytes'),'warn');return}const add=diceHero==='new';
  return diceDo(add?(d.sheet?`char new ${diceTpl} ${n}`:'char add '+n):'char name '+n,()=>{diceHero='';if(add&&d.sheet&&diceTpl!=='empty')diceDo('mode sheet')})}
 if(a==='herodel'){if(diceArmed!=='hero'){diceArmed='hero';renderDice();return}diceArmed='';return diceDo('char del')}
 diceArmed='';return diceDo(a)}
document.addEventListener('click',e=>{const t=e.target.closest('[data-dice],[data-dedit],[data-sheet],[data-sheetop],[data-sheetnote],[data-sfset]');if(!t||!$('diceView')?.contains(t))return;
 if(t.dataset.sheetnote!==undefined){t.classList.toggle('open');return}
 if(t.dataset.sfset!==undefined){const[f,v]=t.dataset.sfset.split(' ');sheetDraft[f]=+v;renderDice();return}
 if(t.dataset.sheetop!==undefined){sheetOp(t.dataset.sheetop);return}
 if(t.dataset.sheet!==undefined){diceDo('sheet '+t.dataset.sheet);return}
 if(t.dataset.dedit!==undefined){diceEdit=+t.dataset.dedit;diceArmed='';renderDice();$('drName')?.focus();return}
 diceAct(t.dataset.dice)});
document.addEventListener('input',e=>{const t=e.target;if(t.dataset&&t.dataset.sf!==undefined&&$('diceView')?.contains(t))sheetDraft[t.dataset.sf]=t.value});
document.addEventListener('change',e=>{const t=e.target;if(!$('diceView')?.contains(t))return;
 if(t.id==='dHero'){if(t.value==='new'){diceHero='new';renderDice();$('dHeroName').focus();return}diceDo('char use '+t.value);return}
 if(t.id==='dThreshold'){diceDo('grid threshold '+t.value);return}});
document.addEventListener('keydown',e=>{if(e.key!=='Enter')return;const t=e.target;if(t.id==='dFormula')diceAct('formula');else if(t.id==='drFormula'||t.id==='drName')diceAct('dsave');else if(t.id==='dHeroName')diceAct('herosave');else if(t.id==='sheetVal')sheetOp('val '+sheetFocus)});

