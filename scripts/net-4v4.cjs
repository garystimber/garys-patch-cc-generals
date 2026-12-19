// TheSuperHackers @feature CTO2 2026-12-13 S6-03 eight simultaneous headless owners.
// Tests team match startup, independent queues, refunds and snapshot consistency, not combat visibility.
'use strict';
const {spawn}=require('node:child_process');
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const exe=path.resolve(process.argv[2]||path.join(__dirname,'../build/win32-netcode/GeneralsMD/Release/generalszh.exe'));
const cwd=process.argv[3]||require('../match.json').gameDir;
const port=Number(process.argv[4]||18248);
assert.ok(Number.isInteger(port)&&port>=1024&&port<=65535);
const slots=Array.from({length:8},(_,i)=>i);
const players=slots.map(i=>`human:china@${i<4?1:2}`).join(',');
const dir=fs.mkdtempSync(path.resolve(__dirname,'../build/4v4-'));
const children=new Set();
function launch(label,args,ready){return new Promise((resolve,reject)=>{
 const p=spawn(exe,args,{cwd,windowsHide:true,env:{...process.env,ZH_LAUNCHER_LOOPBACK:'1'}});
 children.add(p);let log='';
 for(const stream of [p.stdout,p.stderr])stream.on('data',chunk=>{
  log+=chunk;
  if(ready&&log.includes(`Launcher bind=127.0.0.1:${port}`)&&log.includes('Waiting for 8 human')){const start=ready;ready=null;start();}
 });
 p.on('error',reject);p.on('close',code=>{children.delete(p);fs.writeFileSync(path.join(dir,label+'.log'),log);
  if(code!==0)reject(Error(`${label} exit ${code}: ${log.slice(-400)}`));else resolve(log);
 });
});}
(async()=>{
 console.log('4v4 logs:',dir);
 const timer=setTimeout(()=>{for(const p of children)p.kill();},95000);
 try{
  const scripts=slots.map(i=>{
   const file=path.join(dir,`slot${i}.txt`),id=101+i*100;
   const commands=[];
   for(let n=0;n<5;n++)commands.push('wait 30','select $hq',`produce ChinaVehicleDozer ${id+n}`,'wait 60','economy',`cancelunit ${id+n}`,'wait 60','economy');
   fs.writeFileSync(file,commands.join('\n')+'\n');return file;
  });
  let clients;
  const server=await launch('server',['-dedicated','-map','Twilight Flame','-players',players,'-seed','42','-ticks','900','-port',String(port),'-startTimeout','30'],()=>{
   clients=Promise.allSettled(scripts.map((file,i)=>launch(`slot${i}`,['-netclient',`127.0.0.1:${port}`,'-slot',String(i),'-name',`Player${i}`,'-script',file])));
  });
  assert.ok(clients,server.slice(-500));
  let hashes=0,snaps=0;const owners=new Set();
  for(const [i,r] of (await clients).entries()){
   if(r.status==='rejected')throw r.reason;
   const log=r.value;
   const summary=log.match(/handshakeAccepted=1 matchStarted=1 .*rejects=0 snaps=(\d+).*hashChecks=(\d+) hashMismatches=0 resyncs=0 decodeErr=0 droppedNoBase=0/);
   assert.ok(summary&&+summary[1]>300&&+summary[2]>=20,`slot ${i}: ${log.slice(-500)}`);
   hashes+=+summary[2];snaps+=+summary[1];
   const entries=[...log.matchAll(/producer=(\d+) kind=unit id=(\d+)/g)];
   assert.deepEqual(entries.map(m=>+m[2]),Array.from({length:5},(_,n)=>101+i*100+n));
   assert.equal(new Set(entries.map(m=>m[1])).size,1);owners.add(entries[0][1]);
   assert.deepEqual([...log.matchAll(/BuildTest\] money=(\d+)/g)].map(m=>+m[1]),Array.from({length:10},(_,n)=>n%2?10000:9000));
  }
  assert.equal(owners.size,8);assert.match(server,/Completed: frame=900/);assert.match(server,/received=120 accepted=120 rejected=0/);
  console.log(`PASS 4v4: 8 owners, 40 orders refunded, ${snaps} snapshots, ${hashes} hash checks, zero mismatches`);
 }finally{clearTimeout(timer);for(const p of children)p.kill();}
})().catch(e=>{console.error(e.message);process.exitCode=1});
