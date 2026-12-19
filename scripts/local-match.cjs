'use strict';
const fs = require('node:fs');
const path = require('node:path');
const dgram = require('node:dgram');
const {spawn} = require('node:child_process');
const root = path.resolve(__dirname, '..');
// CTO 12/13/2026: always launch the current build (versioned generalszh_*.exe copies go stale).
const exe = path.join(root, 'build/win32-netcode/GeneralsMD/Release/generalszh.exe');
const factions = new Set('china usa gla china_tank china_infantry china_nuke usa_laser usa_airforce usa_superweapon gla_demo gla_toxin gla_stealth'.split(' '));
function check(ok, text) { if (!ok) throw Error(text); }
// TheSuperHackers @fix CTO2 2026-12-14 The GUI writes a canonical map path and omits fps.
function settings(cfg) {
  const result={fps:120,...cfg};
  const match=typeof result.map==='string' && /^maps[\\/]([^\\/]+)[\\/]\1\.map$/i.exec(result.map);
  if(match) result.map=match[1];
  return result;
}
function validate(input) {
  const cfg=settings(input);
  check(cfg && typeof cfg.gameDir==='string' && path.isAbsolute(cfg.gameDir), 'Set gameDir to the installed game directory.');
  check(!cfg.mod && !cfg.modAddons?.length, 'Use Zero Hour Launcher.cmd for modded matches.');
  check(typeof cfg.map==='string' && /^[a-z0-9][a-z0-9 _()\x27-]{0,79}$/i.test(cfg.map), 'Use the map name, not a path.');
  check(typeof cfg.name==='string' && /^[a-z0-9_]{1,14}$/i.test(cfg.name), 'Invalid player name.');
  for (const [key,min,max] of [['seed',1,2147483647],['fps',30,240],['width',800,7680],['height',600,4320]])
    check(Number.isInteger(cfg[key]) && cfg[key]>=min && cfg[key]<=max, `Invalid ${key}: expected ${min}..${max}`);
  check(Array.isArray(cfg.players) && cfg.players.length>=2 && cfg.players.length<=8,'Choose 2 to 8 players.');
  const teams = new Set(), humans=[];
  for (const [i,slot] of cfg.players.entries()) {
    const m=/^(human|ai_easy|ai_medium|ai_hard):([a-z_]+)@([1-8])$/.exec(slot);
    check(m && factions.has(m[2]),`Invalid slot ${i}: ${slot}`);
    teams.add(m[3]); if (m[1]==='human') humans.push(i);
  }
  check(teams.size>1,'Choose at least two opposing teams.');
  check(humans[0]===0 && humans.length<=2,'First slot must be human; at most two local clients.');
  return humans;
}
function availablePort() {
  return new Promise((resolve,reject)=>{
    const s=dgram.createSocket('udp4');
    s.once('error',reject);
    s.bind(0,'127.0.0.1',()=>{ const port=s.address().port; s.close(()=>resolve(port)); });
  });
}
// TheSuperHackers @fix CTO2 2026-12-13 Preserve client evidence when the server exits first.
function failureReport(reason,results) {
  const lines=[reason];
  for(const {label,code,signal,failure,tail} of results){
    lines.push(`${label}.log: ${failure||signal||code||'closed'} (includes cleanup)`);
    if(label.startsWith('client-') && /\[RenderInit\] usableDevices=0\b/.test(tail))
      lines.push(`${label}: No usable Direct3D device in this Windows session. Graphics initialization failed before rendering.`);
  }
  return lines.join('\n');
}
// TheSuperHackers @fix CTO2 2026-12-13 Record errors before the server exists, even for malformed JSON.
function newLogDir(){
  const parent=path.join(root,'build','match-logs');
  fs.mkdirSync(parent,{recursive:true});
  return fs.mkdtempSync(path.join(parent,`${new Date().toISOString().replace(/[:.]/g,'-')}-${process.pid}-`));
}
function preflightFailure(stage,err,dir){
  const report=`Launcher preflight (${stage}): ${err.message}`;
  try {
    dir=dir||newLogDir();
    fs.writeFileSync(path.join(dir,'failure.txt'),report+'\n','utf8');
  }catch(writeError){return Error(`${report}\nCould not save failure report: ${writeError.message}`,{cause:err});}
  return Error(`${report}\nLogs: ${dir}`,{cause:err});
}
async function run(cfg,smoke=false) {
  let humans,port,dir,stage='settings';
  try {
    cfg=settings(cfg);
    humans=validate(cfg);
    stage='files';
    for (const file of [exe,path.join(cfg.gameDir,'INIZH.big')]) check(fs.existsSync(file),`Missing: ${file}`);
    stage='loopback port';
    port=await availablePort();
    stage='log setup';
    dir=newLogDir();
    fs.writeFileSync(path.join(dir,'settings.json'),JSON.stringify({...cfg,port,smoke},null,2));
  }catch(err){throw preflightFailure(stage,err,dir);}
  console.log(`Build: ${path.basename(exe)}\nMap: ${cfg.map} | Slots: ${cfg.players.join(', ')}\nLogs: ${dir}`);
  const active=new Set();
  const stop=()=>{for(const child of active) if(child.exitCode===null && !child.killed)child.kill();};
  const interrupt=()=>{process.exitCode=130;stop();};
  process.on('SIGINT',interrupt); process.on('SIGTERM',interrupt); process.on('exit',stop);
  function start(label,args,onData) {
    const fd=fs.openSync(path.join(dir,label+'.log'),'wx');
    const child=spawn(exe,args,{cwd:cfg.gameDir,windowsHide:smoke||label==='server',stdio:['ignore','pipe','pipe'],env:{...process.env,ZH_LAUNCHER_LOOPBACK:'1'}});
    active.add(child);
    let tail='',failure,settled=false,sawCleanExit=false;
    const done=new Promise(resolve=>{
      const finish=(code,signal)=>{
        if(settled) return;
        settled=true;
        active.delete(child);
        try {fs.closeSync(fd);} catch {}
        resolve({label,code,signal,tail,failure,sawCleanExit});
      };
      child.on('error',err=>{failure=err.message;finish(null,null);});
      for(const pipe of [child.stdout,child.stderr]) pipe.on('data',chunk=>{
        try {fs.writeSync(fd,chunk);} catch(err) {failure=err.message;stop();return;}
        const text=chunk.toString();
        tail=(tail+text).slice(-16384);
        if(tail.includes('[ExitDiag] path=GameMain-return')) sawCleanExit=true;
        if(onData) onData(tail);
      });
      child.once('close',(code,signal)=>finish(code,signal));
    });
    return {label,child,done};
  }
  const describe=r=>`${r.label} exited (${r.failure||r.signal||r.code}). ${r.tail.trim().split(/\r?\n/).slice(-3).join('\n')}`;
  let timer,watchdog;
  const jobs=[];
  try {
    let ready,started=false,matchSeen=false,protocol;
    const waiting=new Promise(resolve=>{ready=resolve;});
    const server=start('server',['-dedicated','-map',cfg.map,'-players',cfg.players.join(','),'-seed',String(cfg.seed),'-ticks',smoke?'210':'0','-port',String(port),'-startTimeout','90'],log=>{
      // TheSuperHackers @fix CTO2 2026-12-13 Display the actual listener version.
      protocol=protocol||log.match(/protocol=(v\d+)\)/)?.[1];
      if(log.includes(`Launcher bind=127.0.0.1:${port}`) && log.includes(`Listening on UDP port ${port} `) && protocol && log.includes(`Waiting for ${humans.length} human`)) ready(true);
      if(log.includes('Broadcast MatchStart') && !started) {
        started=true;
        console.log('Match started. Leave this console open while playing.');
      }
      if(log.includes('All human slots filled')) matchSeen=true;
    });
    jobs.push(server);
    const outcome=await Promise.race([waiting,server.done,new Promise(resolve=>{timer=setTimeout(()=>resolve(false),30000);})]);
    clearTimeout(timer);
    if(outcome!==true) throw Error(outcome ? describe(outcome) : 'Server did not confirm a loopback listener within 30 seconds.');
    console.log(`Ready: 127.0.0.1:${port} | ${protocol}. Starting ${humans.length} local client(s).`);
    const script=path.join(dir,'smoke.txt');
    if(smoke) fs.writeFileSync(script,'wait 90\neconomy\n');
    const clients=humans.map((slot,i)=>{
      const args=[smoke?'-netclient':'-connect',`127.0.0.1:${port}`,'-name',cfg.name+(i?i+1:''),'-slot',String(slot)];
      args.push(...(smoke?['-script',script]:['-win','-xres',String(cfg.width),'-yres',String(cfg.height),'-fps',String(cfg.fps),'-renderDiag']));
      const job=start('client-'+slot,args); jobs.push(job);return job;
    });
    const deadline=new Promise(resolve=>{watchdog=setTimeout(()=>{if(smoke||!started)resolve({failure:'Match startup timed out',label:'launcher',tail:''});},smoke?45000:85000);});
    const pending=new Set(clients);
    while(pending.size) {
      const result=await Promise.race([deadline,server.done,...[...pending].map(j=>j.done)]);
      if(result.label==='server'||result.code!==0||result.failure)throw Error(describe(result));
      if(smoke)check(/handshakeAccepted=1 matchStarted=1 .*snaps=[1-9]/.test(result.tail) && /hashChecks=[1-9]\d* hashMismatches=0 resyncs=0 decodeErr=0/.test(result.tail),describe(result));
      else check(started && result.sawCleanExit,describe(result));
      pending.delete(clients.find(j=>j.label===result.label));
    }
    if(smoke){
      const result=await Promise.race([server.done,deadline]);
      check(result.code===0 && matchSeen && started && result.tail.includes('Completed: frame=210'),describe(result));
      console.log(`PASS: matched ${protocol} loopback server, client snapshots and clean shutdown`);
    }
  } catch(err) {
    stop();
    const report=failureReport(err.message,await Promise.all(jobs.map(j=>j.done)));
    try {fs.writeFileSync(path.join(dir,'failure.txt'),report+'\n','utf8');}
    catch(writeError){console.error('Could not save failure report:',writeError.message);}
    throw Error(`${report}\nLogs: ${dir}`,{cause:err});
  } finally {
    clearTimeout(timer);clearTimeout(watchdog);stop();await Promise.all(jobs.map(j=>j.done));
    process.off('SIGINT',interrupt);process.off('SIGTERM',interrupt);process.off('exit',stop);
  }
}
module.exports={validate,run,failureReport};
if(require.main===module) (async()=>{
  const mode=process.argv[2]||'play';check(['play','--smoke','--check'].includes(mode),'Use --check or --smoke');
  let cfg;
  try {
    cfg=JSON.parse(fs.readFileSync(path.join(root,'match.json'),'utf8').replace(/^\uFEFF/,''));
    if(mode==='--check') {validate(cfg);console.log('Settings valid');return;}
  }catch(err){throw preflightFailure('match.json',err);}
  await run(cfg,mode==='--smoke');
})().catch(e=>{console.error(e.message);process.exitCode=1;});
