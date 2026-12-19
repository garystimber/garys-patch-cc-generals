#pragma once
// Fixed storage, no object pointers: usable after proxy teardown.
namespace Net {
struct ClientTrace {
    bool enabled=false;
    unsigned frame=0, object=0, detail=0;
    const char* phase="startup";
};
inline ClientTrace& traceState() { static ClientTrace state; return state; }
inline void traceStep(const char* phase, unsigned id=0, unsigned detail=0) {
    auto& s=traceState();
    if (s.enabled) { s.phase=phase; s.object=id; s.detail=detail; }
}
}
