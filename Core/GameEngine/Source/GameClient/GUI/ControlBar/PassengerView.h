#pragma once
// Control-bar only. Native simulations retain their own ordering and slot rules.
#if defined(RTS_HAS_NETCODE) && defined(RTS_ZEROHOUR)
#include "GameNetwork/Net/ClientSnapshotApplier.h"
#endif

namespace PassengerView {
inline int read(Object* parent, void (*visit)(Object*,void*) = nullptr, void* data = nullptr)
{
	if (!parent) return 0;
#if defined(RTS_HAS_NETCODE) && defined(RTS_ZEROHOUR)
	const int n = Net::ClientSnapshotApplier::instance().passengers(parent->getID(), visit, data);
	if (n >= 0) return n;
#endif
	auto* native = parent->getContain();
	if (!native) return 0;
	if (visit) native->iterateContained(visit, data, FALSE);
	return native->getContainCount();
}

inline int extraSlots(Object* parent)
{
	if (!parent) return 0;
#if defined(RTS_HAS_NETCODE) && defined(RTS_ZEROHOUR)
	int slots = 0;
	const int count = Net::ClientSnapshotApplier::instance().passengers(parent->getID(), [](Object* p, void* out) {
		const int size = p->getTransportSlotCount();
		if (size > 1) *static_cast<int*>(out) += size - 1;
	}, &slots);
	if (count >= 0) return slots;
#endif
	auto* native = parent->getContain();
	return native ? native->getExtraSlotsInUse() : 0;
}
}
