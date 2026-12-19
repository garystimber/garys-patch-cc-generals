// TheSuperHackers @feature CTO2 2026-12-13 Repeatable idle-seat 4v4 pathfinding benchmark.
'use strict';
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {spawnSync}=require('node:child_process');
const cwd=require('../match.json').gameDir;
const dir=fs.mkdtempSync(path.resolve(__dirname,'../build/path-test-'));
const players='human:china@1,ai_hard:usa@1,ai_hard:china@1,ai_hard:gla@1,human:usa@2,ai_hard:china@2,ai_hard:gla@2,ai_hard:usa@2';
const bins=process.argv.slice(2).map(b=>path.resolve(b));
assert.ok(bins.length,'Supply one or two executable paths');
const seeds=(process.env.ZH_BENCH_SEEDS||'42,12345,42,12345').split(',');
console.log('Logs:',dir);
const crcBySeed=new Map([['42','0xC5DE4546']]);
const samplesBySeed=new Map(),times=new Map();
for(const [run,seed] of seeds.entries()){
 assert.match(seed,/^\d+$/);
 for(const exe of run%2?[...bins].reverse():bins){
  const result=spawnSync(exe,['-dedicated','-map','Twilight Flame','-players',players,'-seed',seed,'-ticks','10800','-fast','-port','18322','-startTimeout','0'],{cwd,env:{...process.env,ZH_TICK_PROBE:'1',ZH_LAUNCHER_LOOPBACK:'1'},windowsHide:true,encoding:'utf8',timeout:150000,maxBuffer:16000000});
  if(result.error)throw result.error;
  const log=result.stdout,bin=path.basename(exe);
  fs.writeFileSync(path.join(dir,`${run}-${seed}-${bin}.log`),log);
  assert.equal(result.status,0,log.slice(-300));
  assert.match(log,/connectedHumans=0\/2/);
  const [,crc,wall]=log.match(/Completed: frame=10800 crc=(\w+) wall=([\d.]+)/)||[];
  assert.ok(crc);if(!crcBySeed.has(seed))crcBySeed.set(seed,crc);assert.equal(crc,crcBySeed.get(seed));
  const rows=log.split(/\r?\n/).filter(l=>l.startsWith('[TickProbe]')).map(l=>Object.fromEntries([...l.matchAll(/(\w+)=([\d.]+)/g)].map(m=>[m[1],+m[2]])));
  const peak=rows.find(r=>r.f===10555);assert.ok(peak);
  const sample=rows.filter(r=>r.f%300===0||r.f===7953||(r.f>=10534&&r.f<=10555)).map(r=>[r.f,r.requests,r.cells,r.zones]);
  assert.equal(sample.length,59);
  if(!samplesBySeed.has(seed))samplesBySeed.set(seed,sample);
  assert.deepEqual(sample,samplesBySeed.get(seed));
  const key=`${seed} ${bin}`;
  if(!times.has(key))times.set(key,[]);
  times.get(key).push(+wall);
  const excessMs=rows.reduce((sum,r)=>sum+Math.max(0,r.sim-1000/30),0);
  console.log({bin,seed,crc,wall,slow:rows.filter(r=>r.sim>1000/30).length,excessMs:excessMs.toFixed(1),peakMs:Math.max(...rows.map(r=>r.sim)),at10555:peak.paths});
 }
}
for(const [key,seconds] of times)console.log(key,'average seconds:',(seconds.reduce((a,b)=>a+b,0)/seconds.length).toFixed(3));
