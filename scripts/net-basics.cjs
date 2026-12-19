// Run existing isolated match scenarios on separate ports. No rendered client required.
'use strict';
const {spawn}=require('node:child_process');
const path=require('node:path');
const exe=path.resolve(process.argv[2]||path.join(__dirname,'../build/win32-netcode/GeneralsMD/Release/generalszh.exe'));
const cwd=process.argv[3]||require('../match.json').gameDir;
const base=Number(process.argv[4]||8180);
if(!Number.isInteger(base)||base<1024||base>65529)throw Error('Expected base port 1024..65529');
const cases=['quantity','economy','production','placement','upgrade','science','pair'];
function run(name,i){
 const pair=name==='pair';
 const file=path.join(__dirname,pair?'net-queue-pair.cjs':'net-build-smoke.cjs');
 const args=[file,exe,cwd,String(base+i)];
 if(!pair)args.push('200','15',name);
 return new Promise((resolve,reject)=>{
  const p=spawn(process.execPath,args,{windowsHide:true});let log='';
  for(const stream of [p.stdout,p.stderr])stream.on('data',chunk=>{log+=chunk});
  p.on('error',reject);
  p.on('close',code=>{
   const results=log.split(/\r?\n/).filter(line=>/^PASS:|hashMismatches=/.test(line));
   if(code!==0||!results.some(line=>line.startsWith('PASS:'))){console.error(name,'FAILED',log.slice(-1400));process.exitCode=1;}
   else console.log(name,results.join('\n'));
   resolve();
  });
 });
}
async function worker(i){for(;i<cases.length;i+=3)await run(cases[i],i);}
Promise.all([0,1,2].map(worker)).catch(e=>{console.error(e);process.exitCode=1});
