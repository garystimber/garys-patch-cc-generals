// TheSuperHackers @fix CTO2 2026-12-13 v10 remote power: ally and opponent, separate from local cash.
'use strict';
const {spawn}=require('node:child_process');
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const exe=path.resolve(process.argv[2]||path.join(__dirname,'../build/win32-netcode/GeneralsMD/Release/generalszh.exe'));
const cwd=process.argv[3]||require('../match.json').gameDir,port=Number(process.argv[4]||18252);
assert.ok(Number.isInteger(port)&&port>=1024&&port<65536);
const dir=fs.mkdtempSync(path.resolve(__dirname,'../build/grids-'));
const children=new Set();
function start(label,args,ready){return new Promise((resolve,reject)=>{
 const child=spawn(exe,args,{cwd,windowsHide:true,env:{...process.env,ZH_LAUNCHER_LOOPBACK:'1'}});
 children.add(child);let log='';
 for(const stream of [child.stdout,child.stderr])stream.on('data',chunk=>{
  log+=chunk;
  if(ready&&log.includes(`Launcher bind=127.0.0.1:${port}`)&&log.includes('Waiting for 1 human')){const go=ready;ready=null;go();}
 });
 child.on('error',reject);child.on('close',code=>{children.delete(child);fs.writeFileSync(path.join(dir,label+'.log'),log);
  if(code!==0)reject(Error(`${label} exit ${code}: ${log.slice(-400)}`));else resolve(log);
 });
});}
(async()=>{
 console.log('Logs:',dir);
 const file=path.join(dir,'script.txt');fs.writeFileSync(file,'wait 30\ngrids\neconomy\n'+'wait 150\ngrids\neconomy\n'.repeat(16));
 let client;const timer=setTimeout(()=>{for(const p of children)p.kill()},120000);
 try{
  const server=await start('server',['-dedicated','-map','Twilight Flame','-players','human:gla@1,ai_hard:china@1,ai_hard:usa@2','-seed','42','-ticks','2580','-port',String(port),'-startTimeout','15'],()=>{
   client=start('client',['-netclient',`127.0.0.1:${port}`,'-slot','0','-name','Grids','-script',file]).catch(error=>({error}));
  });
  assert.match(server,/protocol=v16\)/);assert.match(server,/Completed: frame=2580/);
  const log=await client;if(log.error)throw log.error;
  assert.match(log,/hashChecks=[1-9]\d* hashMismatches=0 resyncs=0 decodeErr=0/);
  assert.equal((log.match(/\[BuildTest\] money=10000 power=0\/0/g)||[]).length,17);
  for(const [index,expected] of [[2,0],[3,10],[4,5]]){
   const rows=[...log.matchAll(new RegExp(`Grid\\] player=${index} power=(\\d+)/(\\d+)`,'g'))];
   const produced=rows.map(m=>+m[1]);console.log(index,[...new Set(rows.map(m=>m[1]+'/'+m[2]))]);
   assert.equal(rows.length,17);assert.equal(produced[0],0);assert.ok(produced.includes(expected));
   if(index===2)assert.ok(rows.every(m=>m[1]==='0'&&m[2]==='0'));
  }
  console.log('PASS: local GLA, allied China and enemy USA power changes');
 }finally{clearTimeout(timer);for(const p of children)p.kill();}
})().catch(e=>{console.error(e.stack);process.exitCode=1});
