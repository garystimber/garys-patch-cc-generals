// TheSuperHackers @feature CTO2 2026-12-14 WO-4: isolated live compatibility checks using synthetic, inert BIGs.
'use strict';
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {spawn}=require('node:child_process');
const cwd=require('../match.json').gameDir;
const exe=path.resolve(__dirname,'../build/win32-netcode/GeneralsMD/Release/generalszh.exe');
const dir=fs.mkdtempSync(path.resolve(__dirname,'../build/mod-hash-'));
console.log('Logs:',dir);
function fixture(label,bytes){
  const folder=path.join(dir,label);fs.mkdirSync(folder);
  for(const [i,byte] of bytes.entries()){
    const name=Buffer.from('data\\test-mod-hash.txt\0'),offset=24+name.length;
    const buf=Buffer.alloc(offset+1);buf.write('BIGF');buf.writeUInt32LE(buf.length,4);
    buf.writeUInt32BE(1,8);buf.writeUInt32BE(offset,12);buf.writeUInt32BE(offset,16);
    buf.writeUInt32BE(1,20);name.copy(buf,24);buf[offset]=byte;
    fs.writeFileSync(path.join(folder,`${i}.big`),buf);
  }
  return folder;
}
function start(label,args,ready){
  return new Promise((resolve,reject)=>{
    const child=spawn(exe,args,{cwd,windowsHide:true,timeout:30000,env:{...process.env,ZH_LAUNCHER_LOOPBACK:'1'}});
    let log='';child.on('error',reject);
    for(const stream of [child.stdout,child.stderr])stream.on('data',b=>{
      log+=b;if(ready && log.includes('Waiting for 1 human')){const fn=ready;ready=null;fn();}
    });
    child.on('close',code=>{fs.writeFileSync(path.join(dir,label+'.log'),log);resolve({code,log});});
  });
}
async function match(label,host,peer,accept,port){
  let client;
  const server=await start(label+'-host',['-dedicated','-mod',host,'-map','Tournament Desert','-players','human:usa@1,ai_hard:usa_laser@2','-seed','42','-ticks','120','-port',String(port),'-startTimeout','10'],()=>{
    client=start(label+'-peer',['-netclient',`127.0.0.1:${port}`,'-slot','0','-name','Peer','-mod',peer]).catch(error=>({error}));
  });
  assert.equal(server.code,0,server.log.slice(-500));assert.ok(client);
  const result=await client;if(result.error)throw result.error;
  for(const log of [server.log,result.log])assert.match(log,/\[ModHash\] archives=[12] fingerprint=/);
  if(accept){
    assert.equal(result.code,0);assert.match(result.log,/matchStarted=1 .*hashChecks=[1-9]\d* hashMismatches=0/);
  }else{
    assert.equal(result.code,1);assert.match(result.log,/FATAL: Data hash mismatch/);assert.doesNotMatch(result.log,/matchStarted=1/);
  }
  console.log('PASS:',label);
}
(async()=>{
  const host=fixture('server',[65,66]),peer=fixture('client elsewhere',[65,66]);
  await match('equal',host,peer,true,18426);
  await match('one-byte',host,fixture('changed',[65,67]),false,18427);
  await match('priority',host,fixture('reversed',[66,65]),false,18428);
  await match('single-file',path.join(host,'0.big'),path.join(peer,'1.big'),false,18429);
  const direct=fixture('direct',[66,65]);
  for(const i of [0,1])fs.renameSync(path.join(direct,`${i}.big`),path.join(direct,`${i}.gib`));
  await match('staged-vs-direct',host,direct,true,18430);
  const empty=await start('empty',['-dedicated','-mod',fixture('empty',[]),'-map','Tournament Desert','-players','ai_easy:usa,ai_easy:china','-ticks','1','-fast']);
  assert.equal(empty.code,2);assert.match(empty.log,/No mod archives/);console.log('PASS: empty directory rejected');
})().catch(e=>{console.error(e.stack);process.exitCode=1});
