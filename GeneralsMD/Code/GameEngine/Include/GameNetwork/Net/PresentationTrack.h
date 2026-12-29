#pragma once
#include <cmath>
#include <deque>
#include <cstdint>

namespace Net {
struct RenderPose { float x, y, z, yaw; float pitch = 0, roll = 0; };

// TheSuperHackers @fix CTO2 2026-12-13 Align proxy playback with the native frozen/halted clock.
// Packet clock correction must not advance playback during a local pause.
inline double nextPresentationFrame(double previous, double latest, double elapsedTicks, bool newPacket, bool stopped) {
    if (previous<0 || latest<previous) return latest>4 ? latest-4 : 0;
    if (stopped) return previous;
    if (latest-previous>10) return latest-4;
    double next=previous+elapsedTicks;
    if (newPacket && latest>4) next+=0.1*(latest-4-next);
    if (next>latest) return latest;
    return next<previous ? previous : next;
}
inline float yawDelta(float a, float b) { return std::remainder(b-a, 6.28318530718f); }

// Match distance-based clips to the displayed path. Ignore stationary samples
// and large position corrections rather than distorting playback speed.
inline float strideSpeed(RenderPose rate, float nativeSpeed) {
    const float speed=std::sqrt(rate.x*rate.x+rate.y*rate.y+rate.z*rate.z);
    if (!std::isfinite(speed) || speed<0.01f) return nativeSpeed;
    if (nativeSpeed>0 && (speed>nativeSpeed*2 || speed<nativeSpeed*.5f)) return nativeSpeed;
    return speed;
}

// Render-only joint channels: signed radians, validity in bit 31 of each slot.
inline uint64_t packJoint(int slot, float yaw, float pitch) {
    if (slot<0 || slot>1 || !std::isfinite(yaw) || !std::isfinite(pitch)) return 0;
    auto angle=[](float v) { return uint32_t(int(std::round(yawDelta(0,v)*5000.f))) & 32767u; };
    return uint64_t(0x80000000u | angle(yaw) | (angle(pitch)<<15)) << (32*slot);
}
inline bool unpackJoint(uint64_t bits, int slot, float& yaw, float& pitch) {
    if (slot<0 || slot>1) return false;
    const uint32_t word=uint32_t(bits>>(32*slot));
    if (!(word & 0x80000000u)) return false;
    auto angle=[](uint32_t v) { return (int(((v&32767u)^16384u))-16384)/5000.f; };
    yaw=angle(word); pitch=angle(word>>15); return true;
}

// Orientation as heading, pitch and roll (Rz * Ry * Rx) and as a quaternion, for things that also fly steeply.
struct Turn {
    double w=1, x=0, y=0, z=0;
    static Turn of(double yaw, double pitch, double roll) {
        const double cy=std::cos(yaw/2), sy=std::sin(yaw/2), cp=std::cos(pitch/2), sp=std::sin(pitch/2), cr=std::cos(roll/2), sr=std::sin(roll/2);
        return {cr*cp*cy+sr*sp*sy, sr*cp*cy-cr*sp*sy, cr*sp*cy+sr*cp*sy, cr*cp*sy-sr*sp*cy};
    }
    Turn then(const Turn& b) const { // b first, then this
        return {w*b.w-x*b.x-y*b.y-z*b.z, w*b.x+x*b.w+y*b.z-z*b.y, w*b.y-x*b.z+y*b.w+z*b.x, w*b.z+x*b.y-y*b.x+z*b.w};
    }
    void nose(double& nx, double& ny, double& nz) const { nx=1-2*(y*y+z*z); ny=2*(x*y+w*z); nz=2*(x*z-w*y); }
    static Turn between(const Turn& a, Turn b, double t) {
        double dot=a.w*b.w+a.x*b.x+a.y*b.y+a.z*b.z;
        if (dot<0) { dot=-dot; b={-b.w,-b.x,-b.y,-b.z}; }
        double ka=1-t, kb=t;
        if (dot<0.9995) { const double angle=std::acos(dot), s=std::sin(angle); ka=std::sin((1-t)*angle)/s; kb=std::sin(t*angle)/s; }
        Turn r{ka*a.w+kb*b.w, ka*a.x+kb*b.x, ka*a.y+kb*b.y, ka*a.z+kb*b.z};
        const double n=std::sqrt(r.w*r.w+r.x*r.x+r.y*r.y+r.z*r.z);
        return {r.w/n, r.x/n, r.y/n, r.z/n};
    }
    // The shortest turn that brings the nose to this heading and pitch.
    Turn pointed(double yaw, double pitch) const {
        double ax, ay, az; nose(ax,ay,az);
        const double bx=std::cos(pitch)*std::cos(yaw), by=std::cos(pitch)*std::sin(yaw), bz=-std::sin(pitch);
        const double d=1+ax*bx+ay*by+az*bz;
        if (d<0.001) return *this;
        const double n=std::sqrt(2*d);
        return Turn{d/n, (ay*bz-az*by)/n, (az*bx-ax*bz)/n, (ax*by-ay*bx)/n}.then(*this);
    }
    void write(RenderPose& p) const {
        const double s=2*(w*y-x*z);
        p.yaw=float(std::atan2(2*(w*z+x*y),1-2*(y*y+z*z)));
        p.pitch=float(std::asin(s>1 ? 1 : s<-1 ? -1 : s));
        p.roll=float(std::atan2(2*(w*x+y*z),1-2*(x*x+y*y)));
    }
};

// Missiles have no turret: their two joint slots carry the exact roll and pitch of the snapshot and heading and pitch of the tick before.
// Older clients ignore both, older servers send neither.
inline uint64_t packFlight(float roll, float pitch, bool hasBefore, float yawBefore, float pitchBefore) {
    return packJoint(0,roll,pitch) | (hasBefore ? packJoint(1,yawBefore,pitchBefore) : 0);
}

// A held model condition is not a continuous flash. Expire on render time
// even if no new snapshot arrives. Each channel re-arms independently.
struct FlashPulses {
    unsigned held=0;
    float remaining[3]{};
    uint8_t barrel[3]{};
    void observe(unsigned mask) {
        for (int i=0; i<3; ++i)
            if ((mask & ~held) & (1u<<i)) { remaining[i]=1.f/30.f; ++barrel[i]; }
        held=mask;
    }
    // One shot known from its own event: exact barrel, independent of which ticks were sampled.
    void shot(int slot, unsigned barrelIdx) {
        if (slot<0 || slot>=3) return;
        remaining[slot]=1.f/30.f; barrel[slot]=uint8_t(barrelIdx+1u);
    }
    void advance(float dt) {
        for (float& left : remaining) if (left>0 && dt>0) left-=dt;
    }
    bool visible(int slot) const { return slot>=0 && slot<3 && remaining[slot]>0; }
    int activeBarrel(int slot, int count) const {
        if (slot<0 || slot>=3 || count<=1) return 0;
        return static_cast<int>((barrel[slot] > 0 ? barrel[slot] - 1u : 0u) % static_cast<unsigned>(count));
    }
};

// Ten samples cover the 4-tick playback delay plus jitter even at -snapRate 30.
struct PresentationTrack {
    static constexpr int MAX_SAMPLES = 10;
    struct Sample { uint32_t frame; RenderPose pose; uint64_t lo, hi, motion, artPose; uint8_t progress; } samples[MAX_SAMPLES]{};
    int count = 0;
    void push(uint32_t frame, RenderPose p, bool reset, uint64_t lo=0, uint64_t hi=0, uint64_t motion=0, uint64_t artPose=0, uint8_t progress=100, bool canJump=true) {
        if (count) {
            const Sample& last = samples[count-1];
            const float dx=p.x-last.pose.x, dy=p.y-last.pose.y, dz=p.z-last.pose.z;
            if (reset || frame<=last.frame || frame-last.frame>8 || (canJump && dx*dx+dy*dy+dz*dz>160.f*160.f)) count=0;
        }
        if (count==MAX_SAMPLES) { for(int i=1;i<MAX_SAMPLES;++i) samples[i-1]=samples[i]; --count; }
        samples[count++]={frame,p,lo,hi,motion,artPose,progress};
    }
    // Discrete state switches on its server tick, not at packet arrival.
    const Sample* stateAt(double frame) const {
        if (!count) return nullptr;
        for (int i=count-1; i>0; --i)
            if (samples[i].frame<=frame) return &samples[i];
        return &samples[0];
    }
    // The sample after the one shown at this time, null when it has not arrived yet.
    const Sample* stateAfter(double frame) const {
        for (int i=0; i<count; ++i)
            if (samples[i].frame>frame) return &samples[i];
        return nullptr;
    }
    // Keep short edges between rendered frames, but never replay old history
    // after a long stall or the first sighting of a proxy.
    template<class Visitor> void visitChanges(uint32_t last, bool seen, double frame, Visitor visit) const {
        const Sample* latest=stateAt(frame);
        if (!latest || (seen && latest->frame==last)) return;
        if (seen && latest->frame>last && latest->frame-last<=6) {
            for (int i=0; i<count && samples[i].frame<latest->frame; ++i)
                if (samples[i].frame>last) visit(samples[i]);
        }
        visit(*latest);
    }
    bool construction(double frame, float& percent) const {
        const Sample* a=stateAt(frame);
        if (!a) return false;
        percent=a->progress>=100 ? -1.f : float(a->progress);
        if (percent>=0 && frame>a->frame && a!=&samples[count-1]) {
            const Sample& b=a[1];
            // A backwards jump is a reset, not a building sinking in advance.
            if (b.progress>=a->progress)
                percent+=float((frame-a->frame)/(b.frame-a->frame))*(b.progress-a->progress);
        }
        return true;
    }
    bool joint(double frame, int slot, float& yaw, float& pitch) const {
        const Sample* a=stateAt(frame);
        if (!a || !unpackJoint(a->artPose,slot,yaw,pitch)) return false;
        if (frame>a->frame && a!=&samples[count-1]) {
            const Sample& b=a[1];
            float y,p;
            if (unpackJoint(b.artPose,slot,y,p)) {
                const float t=float((frame-a->frame)/(b.frame-a->frame));
                yaw+=t*yawDelta(yaw,y); pitch+=t*yawDelta(pitch,p);
            }
        }
        return true;
    }
    bool sample(double frame, RenderPose& out, RenderPose& rate) const {
        rate={};
        if (!count) return false;
        out=samples[0].pose;
        if (frame<samples[0].frame) return true;
        for(int i=1;i<count;++i) {
            const Sample &a=samples[i-1], &b=samples[i];
            out=b.pose;
            if (frame>=b.frame) continue;
            const float dt=float(b.frame-a.frame), t=float(frame-a.frame);
            rate={(b.pose.x-a.pose.x)/dt,(b.pose.y-a.pose.y)/dt,(b.pose.z-a.pose.z)/dt,yawDelta(a.pose.yaw,b.pose.yaw)/dt,
                yawDelta(a.pose.pitch,b.pose.pitch)/dt,yawDelta(a.pose.roll,b.pose.roll)/dt};
            out={a.pose.x+t*rate.x,a.pose.y+t*rate.y,a.pose.z+t*rate.z,a.pose.yaw+t*rate.yaw,a.pose.pitch+t*rate.pitch,a.pose.roll+t*rate.roll};
            // Going over the vertical the heading flips by half a turn: take the nearer sample instead of spinning round.
            if (std::fabs(a.pose.pitch)>0.8f && std::fabs(rate.yaw*dt)>0.8f) {
                const RenderPose& near_=2*t<dt ? a.pose : b.pose;
                out.yaw=near_.yaw; out.pitch=near_.pitch; out.roll=near_.roll;
            }
            break;
        }
        return true;
    }
    // The exact way a missile points (packFlight). False without it: the pose of sample() stays.
    bool flight(double frame, RenderPose& out) const {
        const Sample* a=stateAt(frame);
        float roll, pitch, yaw;
        if (!a || !unpackJoint(a->artPose,0,roll,pitch)) return false;
        Turn turn=Turn::of(a->pose.yaw,pitch,roll);
        if (frame>a->frame && a!=&samples[count-1]) {
            const Sample& b=a[1];
            if (!unpackJoint(b.artPose,0,roll,pitch)) return false;
            const Turn end=Turn::of(b.pose.yaw,pitch,roll);
            const double span=b.frame-a->frame, t=frame-a->frame;
            if (span>1 && unpackJoint(b.artPose,1,yaw,pitch)) {
                const Turn before=Turn::between(turn,end,(span-1)/span).pointed(yaw,pitch);
                turn=t<span-1 ? Turn::between(turn,before,t/(span-1)) : Turn::between(before,end,t-(span-1));
            }
            else turn=Turn::between(turn,end,t/span);
        }
        turn.write(out);
        return true;
    }
    // Something that left the world after the newest sample: go straight on.
    void coast(double frame, RenderPose& pose) const {
        if (count<2 || frame<=samples[count-1].frame) return;
        const Sample &a=samples[count-2], &b=samples[count-1];
        const float t=float((frame-b.frame)/(b.frame-a.frame));
        pose.x+=t*(b.pose.x-a.pose.x); pose.y+=t*(b.pose.y-a.pose.y); pose.z+=t*(b.pose.z-a.pose.z);
    }
};

// Presentation only: retain no object pointers and never infer death from removal.
// A server-delivered event can reference a proxy removed before playback.
class RecentEventOrigins {
    struct Entry { uint32_t id, removed; PresentationTrack track; };
    std::deque<Entry> entries;
public:
    void expire(double frame) {
        while (!entries.empty() && frame>entries.front().removed+30.0) entries.pop_front();
    }
    void remember(uint32_t id, uint32_t frame, const PresentationTrack& track) {
        if (!track.count) return;
        if (entries.size()>=512) entries.pop_front();
        entries.push_back({id,frame,track});
    }
    bool find(uint32_t id, uint32_t tick, RenderPose& pos) const {
        for (auto it=entries.rbegin(); it!=entries.rend(); ++it) {
            if (it->id!=id || tick>it->removed || tick<it->track.samples[0].frame) continue;
            RenderPose rate;
            return it->track.sample(tick,pos,rate);
        }
        return false;
    }
};
}
