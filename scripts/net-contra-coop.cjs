// TheSuperHackers @feature CTO2 2026-12-14 WO-3/4: real-time local Contra X transport soak, not a played match.
'use strict';
const fs=require('node:fs'), path=require('node:path'), assert=require('node:assert/strict');
const {spawn}=require('node:child_process');
const cwd=require('../match.json').gameDir;
const exe=path.resolve(__dirname,'../build/win32-netcode/GeneralsMD/Release/generalszh.exe');
const mod=path.resolve(process.argv[2]||path.join(cwd,'GLM/Contra/10.0.2 Beta 2 Patch 1'));
const port=18436, ticks=36060;
let dir;
const children=new Set(),clients=new Map();
let leftAt=0,returnedAt=0;
function start(label,args,observe){
  const fd=fs.openSync(path.join(dir,label+'.log'),'wx');
  return new Promise((resolve,reject)=>{
    const child=spawn(exe,[args[0],...args.slice(1),'-mod',mod],{cwd,windowsHide:true,env:{...process.env,ZH_LAUNCHER_LOOPBACK:'1'}});
    children.add(child);let partial='';
    for(const stream of [child.stdout,child.stderr])stream.on('data',data=>{
      fs.writeSync(fd,data);
      if(observe && stream===child.stdout){const lines=(partial+data).split('\n');partial=lines.pop();for(const line of lines)observe(line);}
    });
    child.on('error',reject);child.on('close',code=>{children.delete(child);fs.closeSync(fd);resolve({code,log:fs.readFileSync(path.join(dir,label+'.log'),'utf8')});});
  });
}
function join(label,slot,wait){
  if(clients.has(label))return;
  const file=path.join(dir,label+'.txt');fs.writeFileSync(file,`wait 90\neconomy\nwait ${wait}\neconomy\n`);
  clients.set(label,start(label,['-netclient',`127.0.0.1:${port}`,'-slot',String(slot),'-name',label,'-script',file]).catch(error=>({error})));
}
module.exports={verify};
if(require.main===module)(async()=>{
  dir=fs.mkdtempSync(path.resolve(__dirname,'../build/contra-coop-'));
  console.log('Logs:',dir);
  const timer=setTimeout(()=>{for(const c of children)c.kill()},(ticks/30+150)*1000);
  try{
    const server=await start('server',['-dedicated','-map','ArmoredFury','-players','human:usa_airforce@1,human:china@1,ai_hard:gla@2','-seed','42','-ticks',String(ticks),'-port',String(port),'-startTimeout','60'],line=>{
      if(line.includes('Waiting for 2 human')){join('Host',0,ticks+300);join('Friend',1,1710);}
      if(/Client disconnected: .*name="Friend"/.test(line)){leftAt=Date.now();join('Return',1,ticks+300);}
      if(line.includes('Reconnect: slot=1'))returnedAt=Date.now();
      if(/Frame \d+000:/.test(line))console.log(line.trim());
    });
    assert.equal(server.code,0,server.log.slice(-500));assert.ok(server.log.includes(`Completed: frame=${ticks}`));
    assert.equal(clients.size,3);assert.ok(leftAt && returnedAt>=leftAt && returnedAt-leftAt<=120000);
    for(const p of clients.values()){
      const result=await p;if(result.error)throw result.error;
      assert.equal(result.code,0,result.log.slice(-500));
    }
    verify(dir);
    console.log(`PASS: ${ticks} real-time frames, local slot 1 reconnect in ${returnedAt-leftAt} ms; no visual, victory or remote assertions`);
  }finally{clearTimeout(timer);for(const p of children)p.kill();}
})().catch(e=>{console.error(e.stack);process.exitCode=1});
function verify(folder){
    const read=name=>fs.readFileSync(path.join(folder,name+'.log'),'utf8');
    const server=read('server');
    assert.ok(server.includes(`Completed: frame=${ticks}`));
    const hash=server.match(/\[ModHash\] archives=\d+ fingerprint=\w+/)?.[0];assert.ok(hash);
    const rejoin=Number(server.match(/Reconnect: slot=1 .*frame=(\d+)/)?.[1]);
    let lastFriendFrame;
    for(const name of ['Host','Friend','Return']){
      const log=read(name);assert.ok(log.includes(hash));
      assert.match(log,/Summary: .*exitCode=0/);assert.doesNotMatch(log,/Safety timeout/);
      const summary=log.match(/Summary: .*handshakeAccepted=1 matchStarted=1 .*lastFrame=(\d+).*hashChecks=(\d+) hashMismatches=0 resyncs=0 decodeErr=0/);
      assert.ok(summary,log.slice(-600));
      if(name==='Friend'){
        // Script waits count client frames; the last 15 Hz snapshot can trail by one interval.
        assert.match(log,/Script finished: sent=0 rejects=0/);
        lastFriendFrame=+summary[1];assert.ok(lastFriendFrame>=1798);
      }else assert.ok(+summary[1]>=ticks-60);
      if(name==='Return'){
        assert.ok(rejoin>lastFriendFrame && rejoin-lastFriendFrame<=3600);
        const full=Number(log.match(/First FULL snapshot applied: frame=(\d+)/)?.[1]);
        assert.ok(full>=rejoin && full-lastFriendFrame<=3600);
      }
      assert.ok(+summary[2]>=(name==='Friend'?40:1000));console.log(name,summary[0]);
    }
}
