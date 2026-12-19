// Local two-process regression. Usage: node scripts/net-build-smoke.cjs <exe> <game-dir> [port] [lag-ms] [loss-pct] [production|upgrade|placement|quantity|science|economy]
const {spawn} = require('node:child_process');
const fs = require('node:fs'), path = require('node:path');
const [, , binary,cwd,port='8114',lag='0',loss='0'] = process.argv;
if (!/^\d{1,3}$/.test(lag) || !/^\d{1,2}$/.test(loss)) throw Error('Expected optional receive lag (ms) and loss (%)');
if (!binary || !cwd || !/^\d+$/.test(port)) throw Error('Expected executable, game directory, optional port');
const exe=path.resolve(binary), script=path.resolve(__dirname,'../build',`build-test-${process.pid}.txt`);
const production=process.argv[7]==='production';
const upgrade=process.argv[7]==='upgrade';
const placement=process.argv[7]==='placement';
const quantity=process.argv[7]==='quantity';
const science=process.argv[7]==='science';
const economyTest=process.argv[7]==='economy';
const scenario=economyTest ? [
 'wait 60','economy','select $dozer','build ChinaBarracks 1130 533 40 0','wait 90','inspect ChinaBarracks','economy',
 'select $barracks','cancelbuild','wait 120','inspect ChinaBarracks','economy',
 'select $dozer','build ChinaBarracks 1130 533 40 0','wait 720','inspect ChinaBarracks','economy',
 'rally $barracks 1220 550 40','wait 75','inspectrally $barracks','rally $barracks 1250 600 40','wait 75','inspectrally $barracks',
 'select $barracks','sell','wait 240','inspect ChinaBarracks','economy'
] : science ? [
 'wait 60','check-science SCIENCE_RedGuardTraining','buy-science SCIENCE_RedGuardTraining',
 'wait 90','check-science SCIENCE_RedGuardTraining','buy-science SCIENCE_RedGuardTraining',
 'wait 90','check-science SCIENCE_RedGuardTraining'
] : quantity ? [
 'wait 30','select $dozer','build ChinaBarracks 1130 533 40 0','wait 720','inspect ChinaBarracks','economy',
 'select $barracks','produce ChinaInfantryRedguard 501','wait 790','inspect ChinaInfantryRedguard','economy',
 'produce ChinaInfantryTankHunter 502','wait 790','inspect ChinaInfantryTankHunter','economy'
] : placement ? [
 'wait 30','select $dozer','build ChinaPowerPlant 1005 584 40 0','wait 90','economy','inspect ChinaPowerPlant',
 'build ChinaPowerPlant 1220 550 40 0','wait 940','inspect ChinaPowerPlant','economy'
] : upgrade ? [
 'wait 30','economy','select $hq','upgrade Upgrade_ChinaRadar $hq','wait 60','economy',
 'cancelupgrade Upgrade_ChinaRadar','wait 60','economy','upgrade Upgrade_ChinaRadar $hq','wait 60','economy',
 'wait 700','economy'
] : production ? [
 'wait 30','economy','select $hq','produce ChinaVehicleDozer 101','wait 60','economy',
 'cancelunit 101','wait 60','economy','produce ChinaVehicleDozer 102','wait 60','economy',
 'select $dozer','build ChinaPowerPlant 1220 550 40 0','wait 100','inspect ChinaPowerPlant',
 'wait 430','inspect ChinaPowerPlant','wait 360','inspect ChinaPowerPlant','inspect ChinaVehicleDozer','economy'
] : ['wait 30','select $dozer','build ChinaPowerPlant 1220 550 40 0','wait 100','inspect ChinaPowerPlant','wait 430','inspect ChinaPowerPlant','wait 360','inspect ChinaPowerPlant'];
fs.writeFileSync(script,scenario.join('\n'),{flag:'wx'});
const children=new Set();
function run(args,onData){return new Promise((resolve,reject)=>{
 const child=spawn(exe,args,{cwd,windowsHide:true}); children.add(child); let log='';
 for (const stream of [child.stdout,child.stderr]) stream.on('data',buf=>{log+=buf;onData?.(log)});
 child.on('error',reject);child.on('close',code=>{children.delete(child);console.log(log.split(/\r?\n/).filter(l=>/UnitQueue|UnitSpawn|Placement|BuildTest|Simulated recv|Summary:|ACCEPT|REJECT|Completed:|NetServer summary|Frame 300:|Frame 600:/.test(l)).join('\n'));code===0?resolve(log):reject(Error(`exit ${code}: ${log.slice(-450)}`))});
})}
(async()=>{
 const timeout=setTimeout(()=>{for(const c of children)c.kill()},quantity||economyTest?110000:60000);
 try {
 let client;
 const server=await run(['-dedicated','-map','Tournament Desert','-players','human:china,ai_hard:usa','-seed','42','-ticks',economyTest?'1490':science?'330':quantity?'2430':production?'1200':placement?'1130':'990','-port',port,'-startTimeout','20'],log=>{
 if(!client && log.includes('Waiting for 1 human'))client=run(['-netclient',`127.0.0.1:${port}`,'-name','BuildTest','-slot','0','-netlag',lag,'-netloss',loss,'-script',script]).catch(e=>({error:e}));
 });
 if(!client) throw Error('No server ready message');const result=await client;if(result.error)throw result.error;
 if(economyTest){
  const money=[...result.matchAll(/BuildTest\] money=(\d+)/g)].map(m=>m[1]);
  const sites=[...result.matchAll(/ChinaBarracks id=(\d+) progress=(\d+)/g)];
  if(money.join(',')!=='10000,9500,10000,9500,9750'||sites.length!==2||sites[0][1]===sites[1][1]||Number(sites[0][2])>=100||sites[1][2]!=='100'||(result.match(/no owned ChinaBarracks/g)||[]).length!==2)throw Error('Construction/refund mismatch '+money);
  if(!result.includes('rally=1 xy=1220.00,550.00')||!result.includes('rally=1 xy=1250.00,600.00')||!server.includes('accepted=10 rejected=0')||!result.includes('hashMismatches=0 resyncs=0 decodeErr=0'))throw Error('Rally or command mismatch');
  console.log('PASS: cancellation fully refunded, rebuilt, two rally changes mirrored, sale returned half');return;
 }
 if(science){
  const states=[...result.matchAll(/science rank=(\d+) points=(\d+) owned=(\d+) mirror=ok/g)].map(m=>m.slice(1).join(':'));
  if(states.join(',')!=='1:1:0,1:0:1,1:0:1' || !server.includes('accepted=2 rejected=0') || !result.includes('hashMismatches=0 resyncs=0 decodeErr=0'))throw Error('Unexpected science progression: '+states);
  console.log('PASS: one point spent, science owned exactly once, repeat and invalid mirror checks passed');return;
 }
 if(quantity){
  const queues=[...server.matchAll(/UnitQueue\] producer=(\d+) production=(\d+) template=(\w+) quantity=(\d+)/g)];
  const spawns=[...server.matchAll(/UnitSpawn\] producer=(\d+) production=(\d+) object=(\d+)/g)];
  if(!server.includes('accepted=5 rejected=0')||!result.includes('hashMismatches=0 resyncs=0 decodeErr=0')||queues.length!==2||spawns.length!==3)throw Error('Unexpected orders or spawns');
  for(const [id,name,n] of [['501','ChinaInfantryRedguard',2],['502','ChinaInfantryTankHunter',1]]){
   const q=queues.filter(a=>a[2]===id && a[3]===name && Number(a[4])===n);
   const ids=new Set(spawns.filter(a=>a[2]===id && a[1]===q[0]?.[1]).map(a=>a[3]));
   if(q.length!==1 || ids.size!==n || [...ids].some(obj=>!result.includes(name+' id='+obj+' ')))throw Error('Queue/replica mismatch '+name);
   console.log('PASS: one '+name+' order, one queue entry, '+n+' distinct replicated units');
  }
  return;
 }
 if(placement){
  const money=[...result.matchAll(/BuildTest\] money=(\d+)/g)].map(m=>m[1]);
  const responses=[...result.matchAll(/\[Placement\] feedback seq=(\d+) code=(\d+)/g)];
  if(responses.length!==1 || responses[0][1]!=='2' || responses[0][2]!=='3' || !server.includes('accepted=2 rejected=1') || money.join(',')!=='10000,9000' || !result.includes('no owned ChinaPowerPlant') || !/ChinaPowerPlant id=\d+ progress=100/.test(result) || !result.includes('hashMismatches=0 resyncs=0 decodeErr=0'))throw Error('Expected one overlap rejection without charge and successful retry');
  console.log('PASS: occupied site rejected once, funds preserved, legal retry completed');return;
 }
 if(upgrade||production){
  if((result.match(/\[BuildTest\] mirror=ok/g)||[]).length!==5)throw Error('Control bar data mirror failed');
  const rows=[...result.matchAll(/\[BuildTest\] queue=(\d+)([^\r\n]*)/g)];
  if(rows.map(r=>r[1]).join(',')!=='0,1,0,1,0')throw Error(`Unexpected queue lifecycle: ${rows.map(r=>r[0])}`);
  const active=[rows[1],rows[3]].map(r=>r[2].match(/producer=(\d+) kind=(unit|upgrade) id=(\d+) percent=(\d+)/));
  if(active.some(m=>!m||m[2]!== (upgrade?'upgrade':'unit')||Number(m[4])<=0||Number(m[4])>=100)||active[0][1]!==active[1][1]||(production && active.map(m=>m[3]).join(',')!=='101,102'))throw Error(`Invalid active queue entries: ${active}`);
  console.log(`PASS: ${active[0][2]} queue, progress, cancellation, requeue and completion`);
 }
 if(upgrade){
  const funds=[...result.matchAll(/\[BuildTest\] money=(\d+)/g)].map(m=>Number(m[1]));
  const radar=[...result.matchAll(/\[BuildTest\] radar=(\d+)/g)].map(m=>m[1]);
  if(!server.includes('accepted=4 rejected=0') || !/hashMismatches=0 resyncs=0 decodeErr=0/.test(result) || funds.length!==5 || funds[0]!==10000 || funds[1]>=funds[0] || funds[2]!==funds[0] || funds[3]!==funds[1] || funds[4]!==funds[3] || radar.join(',')!=='0,0,0,0,1')throw Error(`Upgrade failed: funds=${funds} radar=${radar}`);
  console.log(`PASS: radar upgrade charged ${funds[0]-funds[1]}, refunded, requeued and enabled on completion`);
  return;
 }
 const samples=[...result.matchAll(/ChinaPowerPlant id=(\d+) progress=(\d+) frame=(\d+)/g)];
 if(production){
  const economy=[...result.matchAll(/\[BuildTest\] money=(\d+) power=(\d+)\/(\d+)/g)];
  const ids=new Set([...result.matchAll(/\[BuildTest\] ChinaVehicleDozer id=(\d+)/g)].map(m=>m[1]));
  if(economy.map(m=>m[1]).join(',')!=='10000,9000,10000,9000,8000'||ids.size!==2||Number(economy[4][2])<=Number(economy[0][2]))throw Error(`Production, refund or power check failed: ${JSON.stringify(economy)} IDs=${[...ids]}`);
  console.log('PASS: charged, refunded, re-queued, produced second dozer and increased power');
 }
 if(!server.includes(`accepted=${production?6:2} rejected=0`) || !/hashMismatches=0 resyncs=0 decodeErr=0/.test(result) || (!production && !/P1 china obj=3 bld=2 \$=9000/.test(server)) || samples.length!==3 || samples.some(s=>s[1]!==samples[0][1]) || Number(samples[0][2])>=Number(samples[1][2]) || samples[2][2]!=='100')throw Error('Construction not confirmed');
 console.log('PASS: completed structure replicated');
 } finally {clearTimeout(timeout);for(const c of children)c.kill();fs.rmSync(script,{force:true});}
})().catch(e=>{console.error(e.message);process.exitCode=1});
