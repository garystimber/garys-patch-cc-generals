#pragma once
#include "GameNetwork/Net/EventCodec.h"
#include <deque>

namespace Net {
// Presentation events use the same delayed clock as render poses. Preserve order
// for equal timestamps, even when a later batch arrived first.
class PlaybackQueue {
	std::deque<NetEvent> pending;
public:
	bool push(const NetEvent& event) {
		if (pending.size() >= MAX_EVENTS_PER_BATCH || !event.nameId) return false;
		auto it = pending.end();
		while (it != pending.begin() && (it-1)->frame > event.frame) --it;
		pending.insert(it,event);
		return true;
	}
	bool pop(double frame, NetEvent& event) {
		while (!pending.empty() && pending.front().frame + 30.0 < frame) pending.pop_front();
		if (pending.empty() || pending.front().frame > frame) return false;
		event = pending.front();
		pending.pop_front();
		return true;
	}
};
}
