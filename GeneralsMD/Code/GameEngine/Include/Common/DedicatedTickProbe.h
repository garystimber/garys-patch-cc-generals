#pragma once
// TheSuperHackers @feature CTO2 2026-12-13 Optional dedicated-only wall-clock diagnostics.
#if defined(RTS_HAS_NETCODE) && defined(_WIN32)
namespace DedicatedProbe {
struct Timings {
    double scale=0, poll=0, scripts=0, commands=0, modules=0, paths=0, players=0, build=0, partition=0, cleanup=0, snapshot=0;
    double longest=0;
    long long last=0;
    unsigned object=0, requests=0, cells=0, zones=0;
    static long long clockNow() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }
    void stamp(double& value) {
        const auto now=clockNow(); value=(now-last)*scale; last=now;
    }
};
inline Timings* active=nullptr;
// TheSuperHackers @feature CTO2 2026-12-14 Opt-in dedicated movement parity diagnostics.
inline bool referenceMovement=false;
}
#define ZH_MEASURE_STAGE(stage) do { if (DedicatedProbe::active) DedicatedProbe::active->stamp(DedicatedProbe::active->stage); } while(0)
#else
#define ZH_MEASURE_STAGE(stage) ((void)0)
#endif
