/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// TheSuperHackers @bugfix QA 2026-12-20 Overlord-style riders (Overlord / Helix add-ons, Contra Superweapon Avenger
// turret) are drawn by their container and placed on its bone. Netcode client proxies are never really contained,
// so take the link from the mirrored snapshot there; everything else keeps the original OverlordContain answer.

#pragma once

#include "Common/KindOf.h"
#include "GameLogic/Module/ContainModule.h"
#include "GameLogic/Object.h"
#if defined(RTS_HAS_NETCODE) && defined(RTS_ZEROHOUR)
#include "GameNetwork/Net/ClientSnapshotApplier.h"
#endif

/// The add-on riding on top of this container, or null.
inline Object* overlordRiderOf(const Object* me)
{
	if (!me)
		return nullptr;
#if defined(RTS_HAS_NETCODE) && defined(RTS_ZEROHOUR)
	if (Object* proxyRider = Net::ClientSnapshotApplier::instance().displayRiderOf(me))
		return proxyRider;
#endif
	return me->getContain() ? const_cast<Object*>(me->getContain()->friend_getRider()) : nullptr;
}

/// The container this add-on rides on (not one that encloses it), or null.
inline Object* overlordRiddenBy(const Object* me)
{
	if (!me)
		return nullptr;
#if defined(RTS_HAS_NETCODE) && defined(RTS_ZEROHOUR)
	if (Object* proxyParent = Net::ClientSnapshotApplier::instance().displayRiddenBy(me))
		return proxyParent;
#endif
	Object* parent = const_cast<Object*>(me->getContainedBy());
	if (parent && parent->getContain() && !parent->getContain()->isEnclosingContainerFor(me))
		return parent;
	return nullptr;
}
