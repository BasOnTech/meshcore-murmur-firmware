// ESLint on the device page's script (web/js/*.js): the parts run as one script in the order web/index.html names
// them, so they are checked joined, and each finding is reported at its own file and line. The rules are ESLint's
// recommended ones (undefined names, unreachable code, duplicate keys, ...) minus what the page does on purpose:
// empty catch blocks, unused parameters and caught errors, top-level names that hide the browser's (status, history,
// parent), a control-character class in a regular expression and "<\/script>" inside script text.
//
//   node tools/build/web_lint.cjs        (needs npm ci --prefix tools)
'use strict';
const fs=require('fs'),path=require('path');
const {ROOT,parts}=require('./web_page.cjs');
const {Linter}=require('eslint');
const js=require('@eslint/js'),globals=require('globals');

const files=parts().filter(p=>p.endsWith('.js'));
let text='';const starts=[];
for(const f of files){starts.push([text.split('\n').length,f]);text+=fs.readFileSync(path.join(ROOT,'web',f),'utf8')}
const config=[js.configs.recommended,{
 languageOptions:{ecmaVersion:2022,sourceType:'script',globals:{...globals.browser,MeshMeshWebDict:'readonly'}},
 rules:{
  'no-empty':['error',{allowEmptyCatch:true}],
  'no-unused-vars':['error',{args:'none',caughtErrors:'none'}],
  'no-redeclare':['error',{builtinGlobals:false}],
  'no-global-assign':['error',{exceptions:['status','history']}],
  'no-control-regex':'off',
  'no-useless-escape':'off'}}];
const found=new Linter({configType:'flat'}).verify(text,config,{filename:'page.js'});
for(const m of found){
 const [start,file]=starts.filter(([s])=>s<=(m.line||1)).pop();
 console.log(`web/${file}:${(m.line||1)-start+1}:${m.column||0}: ${m.message} (${m.ruleId||'parse'})`)}
if(found.length)process.exit(1);
console.log(`PASS web lint: ${files.length} script files`);
