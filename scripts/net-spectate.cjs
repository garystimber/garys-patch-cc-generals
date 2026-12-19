// TheSuperHackers @feature CTO2 2026-12-13 S6-02 spectator and reconnect coexistence.
'use strict';
const {spawn}=require('node:child_process');
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const exe=path.resolve(process.argv[2]||path.join(__dirname,'../build/win32-netcode/GeneralsMD/Release/generalszh.exe'));
const cwd=process.argv[3]||require('../match.json').gameDir,port=Number(process.argv[4]||18255);
assert.ok(Number.isInteger(port)&&port>=1024&&port<65536);
const dir=fs.mkdtempSync(path.resolve(__dirname,'../build/spectate-'));
const children=new Set(),jobs=new Map();
function start(label,args,onLog){return new Promise((resolve,reject)=>{
 const child=spawn(exe,args,{cwd,windowsHide:true,env:{...process.env,ZH_LAUNCHER_LOOPBACK:'1'}});
 children.add(child);let log='';
 for(const stream of [child.stdout,child.stderr])stream.on('data',chunk=>{log+=chunk;onLog?.(log);});
 child.on('error',reject);child.on('close',code=>{children.delete(child);fs.writeFileSync(path.join(dir,label+'.log'),log);resolve({code,log});});
});}
function join(name,role,script){
 if(jobs.has(name))return;
 const file=path.join(dir,name+'.txt');fs.writeFileSync(file,script+'\n');
 jobs.set(name,start(name,['-netclient',`127.0.0.1:${port}`,'-name',name,...role,'-script',file]).catch(error=>({error})));
}
(async()=>{
 console.log('Logs:',dir);
 const timer=setTimeout(()=>{for(const p of children)p.kill()},70000);
 try{
  const server=await start('server',['-dedicated','-map','Tournament Desert','-players','human:china@1,ai_hard:usa@2','-seed','42','-ticks','1050','-port',String(port),'-startTimeout','15'],log=>{
   if(log.includes('Waiting for 1 human'))join('Owner',['-slot','0'],'wait 30\nselect $hq\nproduce ChinaVehicleDozer 101\nwait 180\neconomy\ncancelunit 101\nwait 90\neconomy');
   if(log.includes('Broadcast MatchStart')){
    join('Watch',['-spectate','0'],'wait 75\neconomy\nselect $hq\nwait 360\neconomy\nwait 180');
    join('WatchAI',['-spectate','1'],'wait 180\neconomy');
    join('BadSlot',['-spectate','7'],'wait 30');
    if(!jobs.has('Engine'))jobs.set('Engine',start('Engine',['-connect',`127.0.0.1:${port}`,'-name','Engine','-spectate','0','-headless','-autoQuitFrames','540']).catch(error=>({error})));
   }
   if(/Client disconnected: .*name="Owner"/.test(log))join('Return',['-slot','0'],'wait 90\neconomy\nwait 210');
  });
  assert.equal(server.code,0,server.log.slice(-500));assert.equal(jobs.size,6);
  for(const [label,p] of jobs){
   const {code,log,error}=await p;if(error)throw error;
   console.log(label,log.split(/\r?\n/).find(l=>/Summary:|HandshakeRejected/.test(l)));
   if(label==='Engine')assert.match(log,/First FULL snapshot applied/);
   if(label==='BadSlot'){assert.match(log,/HandshakeRejected/);continue;}
   assert.equal(code,0);assert.match(log,/handshakeAccepted=1 matchStarted=1 .*hashChecks=[1-9]\d* hashMismatches=0 resyncs=0 decodeErr=0/);
   if(label.startsWith('Watch')){
    assert.match(log,/sentCmds=0/);assert.match(log,/totalSlots=2/);
    assert.match(log,label==='Watch'?/HandshakeAccepted: .*slot=0 /:/HandshakeAccepted: .*slot=1 /);
   }
   if(label==='Watch')assert.match(log,/Spectator: order suppressed/);
   if(label==='Owner'||label==='Watch')assert.deepEqual([...log.matchAll(/BuildTest\] money=(\d+)/g)].map(m=>+m[1]),[9000,10000]);
   if(label==='Return')assert.match(log,/BuildTest\] money=10000/);
  }
  assert.match(server.log,/Reconnect: slot=0/);assert.match(server.log,/Spectator: slot=1/);
  assert.match(server.log,/received=3 accepted=3 rejected=0/);
  console.log('PASS: live human and AI views, read-only orders, invalid slot rejected, owner rejoined with spectator present');
 }finally{clearTimeout(timer);for(const p of children)p.kill();}
})().catch(e=>{console.error(e.stack);process.exitCode=1});
