#pragma once
// TheSuperHackers @fix CTO2 2026-12-14 WO-4: fingerprint actual -mod inputs before networking starts.
// Compatibility, not authentication. Archive paths and timestamps are machine-specific.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
namespace Net {
struct ModFingerprint {
    uint32_t value=2166136261u, count=0;
    void mix(uint8_t byte) { value=(value^byte)*16777619u; }
    bool append(const char* path) {
        std::vector<unsigned char> buf(256*1024);
        FILE* file=std::fopen(path,"rb");
        if (!file) return false;
        uint64_t length=0;
        size_t n;
        while ((n=std::fread(buf.data(),1,buf.size(),file))!=0) {
            for (size_t i=0;i<n;++i) mix(buf[i]);
            length+=n;
        }
        const bool ok=std::feof(file) && !std::ferror(file) && length>=16;
        std::fclose(file);
        if (!ok) return false;
        // Frame each archive separately; preserve override order and duplicate loads.
        for (unsigned i=0;i<8;++i) mix(static_cast<uint8_t>(length>>(8*i)));
        ++count;
        return true;
    }
};
inline ModFingerprint modFingerprint;
}
