// The web page's side of tests/shared/text_check.py: runs the device page (tools/build/web_page.cjs) and writes, as a
// JSON array, the text lengthText and hourText (web/js/core.js) make of every case of tests/shared/text_vectors.json.
'use strict';
const fs=require('fs'),path=require('path'),vm=require('vm');
const html=require('../../tools/build/web_page.cjs').page(),source=html.split('<script>')[1].split('</script>')[0];
function element(){return{value:'',dataset:{},classList:{toggle(){}},getContext(){return{}}}}
const ids=new Map(),context={document:{addEventListener(){},documentElement:{outerHTML:html},getElementById(id){if(!ids.has(id))ids.set(id,element());return ids.get(id)},querySelectorAll(){return[]},createElement:element},TextDecoder,TextEncoder,Uint8Array,Uint8ClampedArray,DataView,Map,Set,JSON,Math,Number,Date,setTimeout,clearTimeout,URL:{},Blob,fetch(){throw Error('No network expected')}};
vm.createContext(context);vm.runInContext(source,context);
const cases=JSON.parse(fs.readFileSync(path.join(__dirname,'text_vectors.json'),'utf8'));
const run=(settings,call)=>{vm.runInContext(`config=${JSON.stringify(settings)}`,context);return vm.runInContext(call,context)};
const out=[
 ...cases.length.map(([m,u])=>run({units:u},`lengthText(${m})`)),
 ...cases.hour.map(([h,m,s,f])=>run({time_format:f},`hourText(${h},${m}${s===null?'':','+s})`))];
process.stdout.write(JSON.stringify(out));
