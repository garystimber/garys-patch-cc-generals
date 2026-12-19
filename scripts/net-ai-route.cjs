// TheSuperHackers @feature CTO2 2026-12-14 Compare dedicated ground shortcut against original occupancy loop.
// Idle human, not a replay of a desktop match. Never require a particular AI bug to persist.
'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path');
const {spawnSync}=require('node:child_process');
const exe=path.resolve(__dirname,'../build/win32-netcode/GeneralsMD/Release/generalszh.exe');
const dir=fs.mkdtempSync(path.resolve(__dirname,'../build/ai-route-'));
console.log('Logs:',dir);
function run(seed,mode){
  const r=spawnSync(exe,['-dedicated','-map','Tournament Desert','-players','human:usa@1,ai_hard:usa_laser@2','-seed',String(seed),'-ticks','9004','-fast','-port','18328','-startTimeout','0'],{
    cwd:require('../match.json').gameDir,windowsHide:true,timeout:45000,maxBuffer:16777216,encoding:'utf8',
    env:{...process.env,ZH_LAUNCHER_LOOPBACK:'1',ZH_AI_ROUTE:String(mode)}});
  if(r.error)throw r.error;
  fs.writeFileSync(path.join(dir,`${seed}-${mode}.log`),r.stdout+r.stderr);
  assert.equal(r.status,0,r.stdout.slice(-500));
  assert.match(r.stdout,/connectedHumans=0\/1/);
  const crc=r.stdout.match(/Completed: frame=9004 crc=(\w+)/)?.[1];assert.ok(crc);
  const rows=r.stdout.split(/\r?\n/).filter(l=>l.startsWith('[AIRoute]'));
  if(mode===0)assert.equal(rows.length,0);
  else {assert.equal(rows.shift(),`[AIRoute] reference=${mode-1}`);assert.ok(rows.length>0);}
  return {crc,rows};
}
for(const seed of [42,12345,73]){
  const base=run(seed,0),fast=run(seed,1),native=run(seed,2);
  assert.equal(base.crc,fast.crc);assert.equal(fast.crc,native.crc);
  assert.equal(fast.rows.length,native.rows.length);
  const last=new Map();let longest=0;
  fast.rows.forEach((line,i)=>{
    assert.equal(line,native.rows[i],`seed ${seed} sample ${i}`);
    const [,f,id,x,y,moving]=line.match(/f=(\d+) id=(\d+) .* xy=([-\d.]+),([-\d.]+) .* moving=(\d)/);
    const prev=last.get(id);
    const start=prev && prev.f+30===+f && prev.x===x && prev.y===y ? prev.start : +f;
    if(+moving && +x<400 && +y<700){last.set(id,{x,y,start,f:+f});longest=Math.max(longest,(f-start)/30);}
    else last.delete(id);
  });
  console.log(`PASS seed=${seed} crc=${fast.crc} identical infantry samples=${fast.rows.length} longest stationary moving flag in southwest=${longest}s`);
}
