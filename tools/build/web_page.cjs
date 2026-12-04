// The device page as one file, as tools/build/web_page.py makes it: web/index.html with each
// "<!--@include PATH-->" line replaced by web/PATH. parts() lists the included files in order.
'use strict';
const fs=require('fs'),path=require('path');
const ROOT=path.resolve(__dirname,'../..');
const INCLUDE=/^<!--@include ([\w./-]+)-->\n/gm;
const shell=(root=ROOT)=>fs.readFileSync(path.join(root,'web/index.html'),'utf8');
const parts=(root=ROOT)=>[...shell(root).matchAll(INCLUDE)].map(m=>m[1]);
function page(root=ROOT){
 return shell(root).replace(INCLUDE,(m,file)=>{
  const text=fs.readFileSync(path.join(root,'web',file),'utf8');
  if(!text.endsWith('\n')||new RegExp(INCLUDE.source,'m').test(text))throw Error(`web/${file}: a part ends with a line break and includes nothing`);
  return text})}
module.exports={ROOT,INCLUDE,shell,parts,page};
