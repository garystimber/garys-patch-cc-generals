// Native Tournament Desert, slot 0. Tests China, USA, and GLA supply collection + mirrored warehouse stocks (v10)
// plus isolated supply depletion & harvester retargeting (ZH_TEST_SUPPLY_DEPLETION=1).
'use strict';
const {spawn}=require('node:child_process');
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const exe=path.resolve(process.argv[2]||path.join(__dirname,'../build/win32-netcode/GeneralsMD/Release/generalszh.exe'));
const cwd=process.argv[3]||require('../match.json').gameDir;
const port=Number(process.argv[4]||8190);
assert.ok(Number.isInteger(port)&&port>=1024&&port<65532);

const FACTIONS={
 china:{power:'ChinaPowerPlant',powerPaid:9000,site:'ChinaSupplyCenter',unit:'ChinaVehicleSupplyTruck',paid:7500,expectedUnits:1,buildWait:1250,ticks:'3900',orders:4},
 usa:{power:'AmericaPowerPlant',powerPaid:9200,site:'AmericaSupplyCenter',unit:'AmericaVehicleChinook',paid:7200,expectedUnits:1,buildWait:1250,ticks:'3900',orders:4},
 gla:{power:null,powerPaid:null,site:'GLASupplyStash',unit:'GLAInfantryWorker',paid:8500,expectedUnits:2,buildWait:800,ticks:'2640',orders:2},
};

function spawnLogged(args,envExtra,onData){
 return new Promise((resolve,reject)=>{
  const p=spawn(exe,args,{cwd,windowsHide:true,env:{...process.env,...envExtra}});
  let log='';
  for(const s of [p.stdout,p.stderr])s.on('data',b=>{log+=b;onData?.(log,p);});
  p.on('error',reject);
  p.on('close',code=>{if(code!==0)reject(Error(`exit ${code}: ${log.slice(-500)}`));else resolve(log);});
 });
}

async function testFaction(side,udp){
 const f=FACTIONS[side];
 const script=path.resolve(__dirname,'../build',`supply-${process.pid}-${side}.txt`);
 const orders=['wait 30','economy','stocks',`inspect ${f.unit}`,'select $dozer'];
 if(f.power)orders.push(`build ${f.power} 1220 550 40 0`,'wait 960',`inspect ${f.power}`,'economy','select $dozer');
 orders.push(`build ${f.site} 820 480 40 0`,'wait 120',`inspect ${f.site}`,'economy',`wait ${f.buildWait}`,`inspect ${f.site}`,`inspect ${f.unit}`,'economy','stocks');
 for(let i=0;i<10;i++)orders.push('wait 150','economy','stocks');
 fs.writeFileSync(script,orders.join('\n'),{flag:'wx'});
 const children=new Set();
 function run(args,ready){return new Promise((resolve,reject)=>{
  const p=spawn(exe,args,{cwd,windowsHide:true});children.add(p);let log='';
  for(const s of [p.stdout,p.stderr])s.on('data',b=>{log+=b;if(ready&&log.includes('Waiting for 1 human')){const start=ready;ready=null;start();}});
  p.on('error',reject);p.on('close',code=>{children.delete(p);if(code!==0)reject(Error(`exit ${code}: ${log.slice(-500)}`));else resolve(log);});
 });}
 const timer=setTimeout(()=>{for(const p of children)p.kill()},165000);
 try{
  let client;
  const server=await run(['-dedicated','-map','Tournament Desert','-players',`human:${side},ai_easy:china`,'-seed','42','-ticks',f.ticks,'-port',String(udp),'-startTimeout','15'],()=>{
   client=run(['-netclient',`127.0.0.1:${udp}`,'-name','Supply','-slot','0','-script',script]).catch(error=>({error}));
  });
  assert.ok(client,server.slice(-450));const log=await client;if(log.error)throw log.error;
  console.log(side,(server+'\n'+log).split(/\r?\n/).filter(x=>/P1 |NetServer summary|BuildTest\] (money|stock|no owned|America|GLA|China)|Placement|Summary:/.test(x)).join('\n'));
  const money=[...log.matchAll(/BuildTest\] money=(\d+)/g)].map(m=>+m[1]);
  assert.equal(money.length,f.power?14:13);
  assert.deepEqual(money.slice(0,-11),f.power?[10000,f.powerPaid,f.paid]:[10000,f.paid]);
  if(f.power)assert.match(log,new RegExp(`${f.power} id=\\d+ progress=100`));
  const states=[...log.matchAll(new RegExp(f.site+' id=(\\d+) progress=(\\d+) frame=(\\d+)','g'))];
  assert.equal(states.length,2);assert.equal(states[0][1],states[1][1]);assert.ok(+states[0][2]<100);assert.equal(states[1][2],'100');
  const units=new Set([...log.matchAll(new RegExp(f.unit+' id=(\\d+)','g'))].map(m=>m[1]));
  assert.equal(units.size,f.expectedUnits);
  assert.ok(money.at(-1)>f.paid,`No income after construction for ${side}`);
  assert.ok(money.slice(-11).every((n,i,a)=>i===0||n>=a[i-1]));
  // Verify client-mirrored warehouse supplyBoxes (GROUP_SUPPLY) decreased during collection.
  const stockRows=[...log.matchAll(/BuildTest\] stock id=(\d+) boxes=(\d+) frame=(\d+)/g)].map(m=>({id:m[1],boxes:+m[2],frame:+m[3]}));
  assert.ok(stockRows.length>=2,`No mirrored supply warehouse stocks observed for ${side}`);
  const byId=new Map();
  for(const row of stockRows){if(!byId.has(row.id))byId.set(row.id,[]);byId.get(row.id).push(row.boxes);}
  let drained=0;
  for(const [id,vals] of byId){if(vals.length>=2 && vals.at(-1)<vals[0]){drained=vals[0]-vals.at(-1);console.log(`  ${side} warehouse id=${id} mirrored boxes: ${vals[0]} -> ${vals.at(-1)}`);}}
  assert.ok(drained>0,`Mirrored warehouse stock did not decrease for ${side}`);
  const serverCash=[...server.matchAll(/Dedicated\] Frame (\d+):[^\n]+P1 \w+ obj=\d+ bld=\d+ \$=(\d+)/g)].map(m=>[+m[1],+m[2]]);
  const samples=[...log.matchAll(/BuildTest\] money=(\d+) power=\d+\/\d+ frame=(\d+)/g)].slice(-11);
  let checked=0;
  for(const [,amount,tick] of samples){
   const before=serverCash.findLast(row=>row[0]<=+tick),after=serverCash.find(row=>row[0]>=+tick);
   if(!before||!after||before[0]<Number(states[0][3]))continue;
   assert.ok(before[1]<=+amount && +amount<=after[1],`client ${amount} at ${tick} outside server range ${before[1]}..${after[1]}`);
   if(+amount>f.paid)checked++;
  }
  assert.ok(checked>0,`No earned income bracketed by server samples for ${side}`);
  assert.match(server,new RegExp(`accepted=${f.orders} rejected=0`));
  assert.match(log,/hashMismatches=0 resyncs=0 decodeErr=0/);
  console.log(`PASS ${side} supply income=${money.at(-1)-f.paid} boxesDrained=${drained}`);
 }finally{clearTimeout(timer);for(const p of children)p.kill();fs.rmSync(script,{force:true});}
}

async function testDepletionRetarget(){
 const log=await spawnLogged(['-dedicated','-map','Tournament Desert','-players','ai_hard:china,ai_hard:usa','-seed','42','-ticks','4500','-fast'],{ZH_TEST_SUPPLY_DEPLETION:'1'});
 const probes=[...log.matchAll(/\[SupplyProbe\] unit=(\d+) type=(\w+) source=(\d+) left=(-?\d+)/g)].map(m=>({unit:m[1],type:m[2],source:m[3],left:+m[4]}));
 assert.ok(probes.length>0,'No [SupplyProbe] events recorded');
 const byUnit=new Map();
 for(const e of probes){if(!byUnit.has(e.unit))byUnit.set(e.unit,[]);byUnit.get(e.unit).push(e);}
 let retargeted=null;
 for(const [unit,events] of byUnit){
  const zeroIdx=events.findIndex(e=>e.left===0);
  if(zeroIdx<0)continue;
  const depletedSrc=events[zeroIdx].source;
  const next=events.slice(zeroIdx+1).find(e=>e.source!==depletedSrc);
  if(next){retargeted={unit,type:events[zeroIdx].type,from:depletedSrc,to:next.source};break;}
 }
 assert.ok(retargeted,`No harvester depleted a dock and retargeted a new source (probes=${probes.length})`);
 console.log(`PASS depletion & retargeting: unit=${retargeted.unit} (${retargeted.type}) dock ${retargeted.from} -> ${retargeted.to}`);
}

Promise.allSettled([testFaction('china',port),testFaction('usa',port+1),testFaction('gla',port+2),testDepletionRetarget()]).then(results=>{
 for(const r of results)if(r.status==='rejected'){console.error(r.reason);process.exitCode=1;}
});
