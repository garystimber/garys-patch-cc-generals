// TheSuperHackers @feature CTO2 2026-12-13 S6-03 bounded team load and event delivery audit.
// Native dumps use a fixed directory. Preserve old captures and refuse parallel runs.
'use strict';
const {spawn}=require('node:child_process');
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const args=process.argv.slice(2).filter(arg=>arg!=='--no-dump');
const exe=path.resolve(args[0]||path.join(__dirname,'../build/win32-netcode/GeneralsMD/Release/generalszh.exe'));
const cwd=args[1]||require('../match.json').gameDir,port=Number(args[2]||18249);
assert.ok(Number.isInteger(port)&&port>=1024&&port<65536);
const dir=process.argv[2]==='--audit'?null:fs.mkdtempSync(path.resolve(__dirname,'../build/team-events-'));
const dumpRoot=path.resolve(__dirname,'../build/net-dump'),dump=path.join(dumpRoot,'events'),lock=dump+'.lock';
// TheSuperHackers @feature CTO2 2026-12-13 Compare identical fixture without instrumentation.
const baseline=process.argv.includes('--no-dump');
const children=new Set(),ticks=10800,range=`60-${ticks-300}`;
const teams='human:china@1,ai_hard:usa@1,ai_hard:china@1,ai_hard:gla@1,human:usa@2,ai_hard:china@2,ai_hard:gla@2,ai_hard:usa@2';
function start(label,args,ready){return new Promise((resolve,reject)=>{
 const child=spawn(exe,baseline?args:[...args,'-eventDump',range],{cwd,windowsHide:true,env:{...process.env,ZH_LAUNCHER_LOOPBACK:'1',ZH_NET_DUMP_DIR:dumpRoot}});
 children.add(child);let log='';
 for(const stream of [child.stdout,child.stderr])stream.on('data',chunk=>{
  log+=chunk;
  if(ready&&log.includes(`Launcher bind=127.0.0.1:${port}`)&&log.includes('Waiting for 2 human')){const go=ready;ready=null;go();}
 });
 child.on('error',reject);child.on('close',code=>{children.delete(child);fs.writeFileSync(path.join(dir,label+'.log'),log);
  if(code!==0)reject(Error(`${label} exit ${code}: ${log.slice(-400)}`));else resolve(log);
 });
});}
function audit(folder){
 const read=name=>fs.readFileSync(path.join(folder,name),'latin1').trim().split(/\r?\n/).filter(Boolean);
 const all=read('server_all.txt');
 const server=fs.readFileSync(path.join(folder,'../server.log'),'latin1');
 const views=[...server.matchAll(/\[EventView\] slot=(\d+) f=(\d+) kind=(\w+) obj=(\d+) clear=(\d+) live=(\d) allow=(\d)/g)];
 const keys=rows=>rows.filter(r=>r.includes(' aud=POS ')).map(r=>{
  const [,f,k,obj]=r.match(/^f=(\d+) kind=(\w+) aud=POS p=\d+ obj=(\d+)/);return `${f}:${k}:${obj}`;
 });
 const fx=rows=>rows.filter(line=>line.includes('kind=FX aud=POS '));
 console.log('Captured',all.length,'events;',fx(all).length,'positional FX');
 for(const slot of [0,4]){
  const file=fs.readdirSync(folder).find(name=>name.startsWith(`server_sent_slot${slot}_p`));
  assert.ok(file,'missing slot '+slot);
  const player=+file.match(/_p(\d+)/)[1];assert.equal(player,slot+2);
  const sent=read(file),recv=read(file.replace('server_sent','client_recv'));
  const differing=sent.findIndex((line,i)=>line!==recv[i]);
  console.log({slot,player,sent:sent.length,recv:recv.length,fx:fx(sent).length,differing});
  assert.ok(sent.length>0);assert.equal(sent.length,recv.length);assert.equal(differing,-1);
  for(const line of sent){
   const [,aud,p]=line.match(/ aud=(GLOBAL|POS|OWNER|ALLIES) p=(\d+)/);
   if(aud==='OWNER')assert.equal(+p,player,line);
   if(aud==='ALLIES')assert.ok(+p>=slot+2&&+p<slot+6,line);
  }
  // Match the exact order and multiplicity of both the captured and transmitted streams.
  const evidence=views.filter(m=>+m[1]===slot),mask=0xf<<(2+slot);
  const key=m=>`${m[2]}:${m[3]}:${m[4]}`;
  assert.equal(evidence.length,keys(all).length,'incomplete visibility evidence');
  assert.deepEqual(evidence.map(key),keys(all));
  assert.deepEqual(evidence.filter(m=>+m[7]).map(key),keys(sent));
  const hidden=evidence.filter(m=>!(+m[5]&mask)&&!+m[6]);
  const leaked=hidden.filter(m=>+m[7]);
  console.log('slot',slot,'hidden',hidden.length,'hidden FX',hidden.filter(m=>m[3]==='FX').length,'leaked',leaked.length);
  assert.ok(hidden.length>0);assert.equal(leaked.length,0,leaked[0]?.[0]);
  const publicKeys=rows=>rows.filter(r=>r.includes(' aud=GLOBAL ')).map(r=>r.replace(/pos=\d\([^)]*\)/,'')).sort();
  assert.ok(publicKeys(all).length>0);assert.deepEqual(publicKeys(sent),publicKeys(all));
  assert.ok(all.some(r=>r.includes(' aud=OWNER ')&&!r.includes(` p=${player} `)),'No private events to test');
  assert.ok(fx(sent).length>0&&fx(sent).length<fx(all).length,'No evidence of FX filtering');
 }
}
if(process.argv[2]==='--audit'){audit(process.argv[3]);process.exit(0);}
(async()=>{
 console.log('Logs:',dir);
 const file=path.join(dir,'wait.txt');fs.writeFileSync(file,`wait ${ticks-120}\neconomy\n`);
 fs.mkdirSync(dumpRoot,{recursive:true});fs.mkdirSync(lock);let clients,serverJob,owned=false;
 const timer=setTimeout(()=>{for(const p of children)p.kill()},425000);
 try{
  if(!baseline&&fs.existsSync(dump)){
   assert.ok(fs.lstatSync(dump).isDirectory());
   for(const name of fs.readdirSync(dump)){
    const stat=fs.lstatSync(path.join(dump,name));
    assert.ok(stat.isFile()&&Date.now()-stat.mtimeMs>60000&&/^(server_all|(?:server_sent|client_recv)_slot\d+_p\d+)\.txt$/.test(name),'Active or unknown dump file: '+name);
   }
   fs.renameSync(dump,dump+'-before-'+path.basename(dir));
  }
  if(!baseline){fs.mkdirSync(dump);owned=true;}
  serverJob=start('server',['-dedicated','-map','Twilight Flame','-players',teams,'-seed','42','-ticks',String(ticks),'-port',String(port),'-startTimeout','30'],()=>{
   clients=Promise.allSettled([0,4].map(i=>start(`slot${i}`,['-netclient',`127.0.0.1:${port}`,'-slot',String(i),'-name',`Team${i}`,'-script',file])));
  });
  const server=await serverJob;assert.ok(clients,server.slice(-500));
  assert.match(server,/Completed: frame=10800/);
  for(const r of await clients){if(r.status==='rejected')throw r.reason;
   console.log(r.value.split(/\r?\n/).find(l=>l.includes('Summary:')));
   assert.match(r.value,/lastFrame=10[56]\d\d .*hashChecks=\d{3} hashMismatches=0 resyncs=0 decodeErr=0 .* err=0\)/);
  }
  console.log('Logged tick overruns:',(server.match(/Overrun at frame/g)||[]).length);
  console.log(server.split(/\r?\n/).find(line=>line.includes('Completed: frame=')));
  if(baseline){assert.ok(!server.includes('[EventView]'));console.log('PASS: uninstrumented 4v4');}
  else {
   const saved=path.join(dir,'events');fs.cpSync(dump,saved,{recursive:true});owned=false;
   audit(saved);console.log('PASS: 4v4 delivery, audience and per-event team visibility checks');
  }
 }finally{
  clearTimeout(timer);for(const p of children)p.kill();await clients;
  try{if(owned)fs.cpSync(dump,path.join(dir,'events'),{recursive:true});}finally{fs.rmdirSync(lock);}
 }
})().catch(e=>{console.error(e.stack);process.exitCode=1});
