#pragma once
#include "Common/Science.h"
#include "GameLogic/RankInfo.h"
#include "GameNetwork/Net/SnapshotCodec.h"

namespace Net {
// Returns true only for a valid change. Validate before changing any owner fields.
inline bool mirrorProgression(const NetPlayerState& ps, Int& rank, Int& skillPoints, Int& points, ScienceVec& known)
{
    if (!TheRankInfoStore || !TheScienceStore || !ps.rankLevel ||
        ps.rankLevel>TheRankInfoStore->getRankLevelCount() ||
        ps.skillPoints>0x7fffffffu || ps.sciencePurchasePoints>0x7fffffffu) return false;
    bool same=known.size()==ps.sciences.size();
    for (size_t i=0; same && i<known.size(); ++i) same=static_cast<uint32_t>(known[i])==ps.sciences[i];
    if (same && rank==ps.rankLevel && skillPoints==static_cast<Int>(ps.skillPoints) &&
        points==static_cast<Int>(ps.sciencePurchasePoints)) return false;
    if (!same) {
        ScienceVec next;
        next.reserve(ps.sciences.size());
        for (auto id : ps.sciences) {
            if (id>0x7fffffffu || !TheScienceStore->isValidScience(static_cast<ScienceType>(id))) return false;
            if (next.empty() || static_cast<uint32_t>(next.back())!=id) next.push_back(static_cast<ScienceType>(id));
        }
        known.swap(next);
    }
    rank=ps.rankLevel;
    skillPoints=static_cast<Int>(ps.skillPoints);
    points=static_cast<Int>(ps.sciencePurchasePoints);
    return true;
}
}
