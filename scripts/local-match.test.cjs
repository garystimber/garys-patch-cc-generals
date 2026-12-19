'use strict';
const {test}=require('node:test');
const assert=require('node:assert/strict');
// TheSuperHackers @fix CTO2 2026-12-14 Isolate vanilla tests from the GUI's latest lobby.
const cfg={gameDir:require('../match.json').gameDir,map:'Tournament Desert',name:'Test',players:['human:usa@1','ai_hard:usa_laser@2'],seed:42,width:1280,height:720,fps:120};
const {validate,run,failureReport}=require('./local-match.cjs');
// TheSuperHackers @fix CTO2 2026-12-13 Regression for server-first shutdown.
test('report names only the client that failed graphics initialization',()=>{
  const report=failureReport('server exited (4294967295)',[
    {label:'server',code:4294967295,tail:'Waiting for 1 human'},
    {label:'client-0',code:1,tail:'[RenderInit] usableDevices=0\r\n'},
    {label:'client-1',code:0,tail:'[RenderInit] usableDevices=1'}]);
  assert.match(report,/^server exited/);
  assert.match(report,/client-0: No usable Direct3D/);
  assert.doesNotMatch(report,/client-1: No usable/);
});
test('GUI map path and omitted fps launch without rewriting settings',async()=>{
  const {fps,...gui}={...cfg,map:'maps\\tournament desert\\tournament desert.map'};
  const original={...gui};
  await run(Object.freeze(gui),true);
  assert.deepEqual(gui,original);
});
test('reject noncanonical paths and never silently start vanilla for a mod',()=>{
  for(const map of ['maps/a/b.map','maps/../...map','C:\\maps\\a\\a.map','maps/a/a.map/extra'])
    assert.throws(()=>validate({...cfg,map}),/map name/);
  for(const bad of [{mod:'Contra'},{modAddons:['Addon']}])
    assert.throws(()=>validate({...cfg,...bad}),/Zero Hour Launcher/);
});
const coop={...cfg,map:'Twilight Flame',players:['human:china@1','human:usa@1','ai_medium:gla@2']};
test('default and co-op configuration',()=>{
  assert.deepEqual(validate(cfg),[0]);
  assert.deepEqual(validate(coop),[0,1]);
});
test('reject invalid slots, paths as maps, conflicting teams and invalid numbers',()=>{
  for(const bad of [{players:[]},{players:['human:china@1','ai_easy:gla@1']},
    {players:['human:china@1','cpu:usa@2']},{players:['ai_medium:usa@1','human:gla@2']},
    {players:['human:china@1','ai_easy:unknown@2']},{map:'../invalid'},{name:'-slot'},
    {width:0},{fps:0},{seed:3.5}])assert.throws(()=>validate({...cfg,...bad}));
});
// TheSuperHackers @fix CTO2 2026-12-13 Exercise early CLI errors without changing real settings.
const fs=require('node:fs'),path=require('node:path');
function preflight(message,pattern){
  assert.match(message,pattern);
  const dir=message.trim().split('\nLogs: ').at(-1);
  assert.deepEqual(fs.readdirSync(dir),['failure.txt']);
  assert.match(fs.readFileSync(path.join(dir,'failure.txt'),'utf8'),pattern);
  return true;
}
test('missing game data fails before spawning',async()=>{
  await assert.rejects(run({...cfg,gameDir:__dirname},true),err=>preflight(err.message,/preflight \(files\): Missing:/));
});
test('invalid match settings produce a report without starting the server',async()=>{
  await assert.rejects(run({...cfg,fps:-1},true),err=>preflight(err.message,/preflight \(settings\): Invalid fps/));
});
test('missing or malformed match.json does not require the wrapper to capture stderr',()=>{
  const fixture=fs.mkdtempSync(path.resolve(__dirname,'../build/launcher-test-'));
  const cli=path.join(fixture,'scripts','local-match.cjs');
  try {
    fs.mkdirSync(path.dirname(cli));fs.copyFileSync(require.resolve('./local-match.cjs'),cli);
    for(const text of [null,'{invalid']){
      if(text!==null)fs.writeFileSync(path.join(fixture,'match.json'),text);
      const r=require('node:child_process').spawnSync(process.execPath,[cli,'--check'],{encoding:'utf8',timeout:5000});
      assert.equal(r.status,1);preflight(r.stderr,/preflight \(match.json\)/);
    }
  }finally{fs.rmSync(fixture,{recursive:true,force:true});}
});
test('missing map returns an error and does not start a client',async()=>{
  await assert.rejects(run({...cfg,map:'Nonexistent Launcher Test Map 781'},true),err=>{
    assert.match(err.message,/server exited/);
    const dir=err.message.split('\nLogs: ').at(-1);
    const text=require('node:fs').readFileSync(require('node:path').join(dir,'failure.txt'),'utf8');
    assert.match(text,/server exited/);
    assert.doesNotMatch(text,/client-0|No usable Direct3D/);
    return true;
  });
});
test('two human slots plus medium AI on a team map',async()=>{await run(coop,true);});
