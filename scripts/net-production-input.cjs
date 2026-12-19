// TheSuperHackers @feature CTO2 2026-12-13 Control-bar message emission through real engine client.
'use strict';
const {spawn}=require('node:child_process');
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const exe=path.resolve(process.argv[2]||path.join(__dirname,'../build/win32-netcode/GeneralsMD/Release/generalszh.exe'));
const cwd=process.argv[3]||require('../match.json').gameDir,base=Number(process.argv[4]||18260);
assert.ok(Number.isInteger(base)&&base>=1024&&base<65535);
const dir=fs.mkdtempSync(path.resolve(__dirname,'../build/production-input-'));
console.log('Logs:',dir);
async function test(count){
 const port=base+count-1,children=new Set();let client;
 function start(label,args,ready){return new Promise((resolve,reject)=>{
  const env={...process.env,ZH_LAUNCHER_LOOPBACK:'1',ZH_TEST_PRODUCTION_INPUT:label==='client'?String(count):''};
  const p=spawn(exe,args,{cwd,env,windowsHide:true});children.add(p);let log='';
  for(const stream of [p.stdout,p.stderr])stream.on('data',chunk=>{log+=chunk;
   if(ready&&log.includes(`Launcher bind=127.0.0.1:${port}`)&&log.includes('Waiting for 1 human')){const go=ready;ready=null;go();}
  });
  p.on('error',reject);p.on('close',code=>{children.delete(p);fs.writeFileSync(path.join(dir,`${label}-${count}.log`),log);
   if(code!==0)reject(Error(`${label} exit ${code}: ${log.slice(-400)}`));else resolve(log);
  });
 });}
 const timeout=setTimeout(()=>{for(const p of children)p.kill()},65000);
 try{
  const server=await start('server',['-dedicated','-map','Tournament Desert','-players','human:china@1,ai_easy:usa@2','-seed','42','-ticks','900','-port',String(port),'-startTimeout','15'],()=>{
   client=start('client',['-connect',`127.0.0.1:${port}`,'-name','InputTest','-slot','0','-headless','-autoQuitFrames','780','-renderDiag']).catch(error=>({error}));
  });
  assert.ok(client);const log=await client;if(log.error)throw log.error;
  const inputs=[...log.matchAll(/UnitInputTest\] producer=(\d+) production=(\d+)/g)];
  const orders=[...log.matchAll(/UnitOrder\] seq=(\d+) template=\d+ production=(\d+)/g)];
  assert.equal(inputs.length,count,'injected activations');const producer=inputs[0][1];
  const queued=[...server.matchAll(new RegExp(`UnitQueue\\] producer=${producer} production=(\\d+) template=ChinaVehicleDozer quantity=(\\d+)`,'g'))];
  const spawned=[...server.matchAll(new RegExp(`UnitSpawn\\] producer=${producer} production=(\\d+) object=(\\d+)`,'g'))];
  const ids=inputs.map(m=>m[2]);
  assert.equal(new Set(ids).size,count);assert.deepEqual(orders.map(m=>m[2]),ids);
  assert.equal(new Set(orders.map(m=>m[1])).size,count);
  assert.deepEqual(queued.map(m=>m[1]),ids);assert.ok(queued.every(m=>m[2]==='1'));
  assert.deepEqual(spawned.map(m=>m[1]),ids);assert.equal(new Set(spawned.map(m=>m[2])).size,count);
  const final=server.split(/\r?\n/).find(line=>line.includes('[Dedicated] Frame 900:'));
  assert.ok(final?.includes(`P1 china obj=${2+count} bld=1 $=${10000-count*1000}`));
  assert.ok(server.includes(`received=${count+1} accepted=${count+1} rejected=0`));
  assert.ok(log.includes(`sentCmds=${count+1} rejects=0`));
  assert.match(log,/hashChecks=[1-9]\d* hashMismatches=0 resyncs=0 decodeErr=0/);
  console.log(`PASS: ${count} activations, orders, queue entries and spawns; IDs ${ids.join(',')}`);
 }finally{clearTimeout(timeout);for(const p of children)p.kill();}
}
Promise.allSettled([test(1),test(2)]).then(results=>{for(const r of results)if(r.status==='rejected'){console.error(r.reason);process.exitCode=1;}});
