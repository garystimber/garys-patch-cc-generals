'use strict';
const {spawnSync}=require('node:child_process');
const path=require('node:path');
const binary=path.resolve(process.argv[2]||path.join(__dirname,'../build/win32-netcode/GeneralsMD/Release/generalszh.exe'));
const cwd=process.argv[3]||require('../match.json').gameDir;
// TheSuperHackers @feature CTO2 2026-12-13 Extra grid fixture has an ally in slot 2.
const grids=process.env.ZH_TEST_GRID_FIXTURE==='1';
const r=spawnSync(binary,['-dedicated','-map',grids?'Twilight Flame':'Tournament Desert','-players',grids?'ai_easy:china@1,ai_easy:usa@2,ai_easy:usa@1':'ai_easy:china,ai_easy:usa','-seed','42','-ticks','1','-fast'],{cwd,windowsHide:true,timeout:30000,encoding:'utf8',env:{...process.env,ZH_TEST_PROXY_LIFECYCLE:'1'}});
const log=(r.stdout||'')+(r.stderr||'');
const cycles=(log.match(/\[ProxyTest\] cycle=/g)||[]).length;
console.log(log.trim().split(/\r?\n/).slice(-6).join('\n'));
if(r.error)throw r.error;
if((grids&&!log.includes('[ProxyTest] grid recovery PASS'))||r.status!==0||cycles!==64||!log.includes('[ProxyTest] selection actions PASS')||!log.includes('[ProxyTest] passengers PASS')||!log.includes('[ProxyTest] supply mirror PASS')||!log.includes('[ProxyTest] selection & teams PASS')||!log.includes('[ProxyTest] audit fixes PASS')||!log.includes('[ProxyTest] PASS')) {console.error(`FAIL: ${cycles} cycles entered; exit=${r.status}`);process.exitCode=1;}
else console.log('PASS: 64 aircraft lifecycle cycles, passengers, supply mirror, selection & teams, audit fixes, native destruction, replacement and late-event lookups');
