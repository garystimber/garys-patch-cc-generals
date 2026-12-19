// Two local clients with different production IDs; check queue order and owner isolation.
const {spawn}=require('node:child_process');
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const [bin,cwd,port='8124']=process.argv.slice(2);
if(!bin||!cwd||!/^\d+$/.test(port))throw Error('Expected executable, game directory, optional port');
const exe=path.resolve(bin),children=new Set(),files=[];
function run(args,onReady){return new Promise((resolve,reject)=>{
 const child=spawn(exe,args,{cwd,windowsHide:true});children.add(child);let log='';
 for(const stream of [child.stdout,child.stderr])stream.on('data',chunk=>{log+=chunk;if(onReady&&log.includes('Waiting for 2 human')){const start=onReady;onReady=null;start()}});
 child.on('error',reject);child.on('close',code=>{children.delete(child);if(code!==0)reject(Error(`exit ${code}: ${log.slice(-500)}`));else resolve(log)});
})}
(async()=>{
 const timeout=setTimeout(()=>{for(const child of children)child.kill()},40000);
 try{
  for(const base of [101,201]){
   const script=path.resolve(__dirname,'../build',`pair-${process.pid}-${base}.txt`);
   fs.writeFileSync(script,['wait 30','select $hq',`produce ChinaVehicleDozer ${base}`,`produce ChinaVehicleDozer ${base+1}`,'wait 60','economy',`cancelunit ${base+1}`,'wait 60','economy',`cancelunit ${base}`,'wait 60','economy'].join('\n'),{flag:'wx'});files.push(script);
  }
  let clients;
  const server=await run(['-dedicated','-map','Tournament Desert','-players','human:china,human:china','-seed','42','-ticks','300','-port',port,'-startTimeout','15'],()=>{
   clients=Promise.allSettled(files.map((file,i)=>run(['-netclient',`127.0.0.1:${port}`,'-slot',String(i),'-name',`Queue${i}`,'-script',file])));
  });
  assert.ok(clients,server.slice(-500));const owners=[];
  for(const [i,result] of (await clients).entries()){
   if(result.status==='rejected')throw result.reason;
   const log=result.value,base=101+100*i;
   console.log(log.split(/\r?\n/).filter(l=>/BuildTest|Summary:|HandshakeAccepted/.test(l)).join('\n'));
   const rows=[...log.matchAll(/\[BuildTest\] queue=(\d+)([^\r\n]*)/g)];
   assert.equal((log.match(/\[BuildTest\] mirror=ok/g)||[]).length,3);
   assert.deepEqual(rows.map(m=>Number(m[1])),[2,1,0]);
   const entries=rows.map(m=>[...m[2].matchAll(/producer=(\d+) kind=unit id=(\d+) percent=(\d+)/g)]);
   assert.deepEqual(entries.map(row=>row.map(m=>Number(m[2]))),[[base,base+1],[base],[]]);
   assert.ok(Number(entries[1][0][3])>Number(entries[0][0][3]));
   const ids=new Set(entries.flat().map(m=>m[1]));assert.equal(ids.size,1);owners.push([...ids][0]);
   assert.deepEqual([...log.matchAll(/\[BuildTest\] money=(\d+)/g)].map(m=>Number(m[1])),[8000,9000,10000]);
   assert.match(log,/hashMismatches=0 resyncs=0 decodeErr=0/);
  }
  assert.notEqual(owners[0],owners[1]);assert.match(server,/accepted=10 rejected=0/);
  console.log('PASS: two independent owners, ordered queues, second-item cancellation, progress and both refunds');
 }finally{clearTimeout(timeout);for(const child of children)child.kill();for(const file of files)fs.unlinkSync(file)}
})().catch(e=>{console.error(e.message);process.exitCode=1});
