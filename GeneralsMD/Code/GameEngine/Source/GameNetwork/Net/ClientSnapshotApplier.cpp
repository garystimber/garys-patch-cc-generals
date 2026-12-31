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

#include "PreRTS.h" // Must be first in every GameEngine cpp

// TheSuperHackers @feature S5-02 ClientSnapshotApplier implementation (create/update/remove/ghosts/shroud).

#include "GameNetwork/Net/ClientSnapshotApplier.h"
#include "GameNetwork/Net/MotionSample.h"
#include "GameLogic/Module/PhysicsUpdate.h"
#include "Common/SpecialPower.h"
#include "GameLogic/Module/SpecialPowerModule.h"
#include "GameLogic/Module/SpecialPowerUpdateModule.h"
#include "GameNetwork/Net/NetClient.h"
#include "GameNetwork/Net/NetEventBus.h"
#include "GameNetwork/Net/ProgressionMirror.h"
#include "GameNetwork/Net/ClientTrace.h"
#include "GameNetwork/Net/CommandValidator.h"

#include "Common/Money.h"
#include "Common/MessageStream.h"
#include "Common/AudioEventRTS.h"
#include "Common/Energy.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/ThingFactory.h"
#include "Common/ThingTemplate.h"
#include "GameClient/Drawable.h"
#include "GameClient/GameClient.h"
#include "GameClient/ControlBar.h"
#include "GameClient/View.h"
#include "GameClient/Display.h"
#include "GameClient/InGameUI.h"
#include "GameLogic/Module/DamageModule.h"
#include "GameClient/Shell.h"
#include "Common/GlobalData.h"
#include "Common/FramePacer.h"
#include "GameLogic/AI.h"
#include "GameLogic/AIPathfind.h"
#include "GameLogic/ExperienceTracker.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Module/BodyModule.h"
#include "GameNetwork/Net/ControlState.h"
#include "GameLogic/Module/StealthUpdate.h"
#include "GameLogic/Module/OCLUpdate.h"
#include "Common/GameUtility.h"
#include "GameLogic/Module/ContainModule.h"
#include "GameLogic/Module/SupplyWarehouseDockUpdate.h"
#include "GameLogic/Module/ProductionUpdate.h"
#include "GameLogic/Object.h"
#include "GameLogic/PartitionManager.h"
#include "GameLogic/Squad.h"
#include "GameLogic/Module/EMPUpdate.h"
#include "GameLogic/Module/ProjectileStreamUpdate.h"
#include "GameLogic/Weapon.h"

#include <cmath>
#include <cstdio>
#include <unordered_set>

namespace Net
{

ClientSnapshotApplier& ClientSnapshotApplier::instance()
{
	static ClientSnapshotApplier applier;
	return applier;
}

int ClientSnapshotApplier::passengers(uint32_t parent, void (*visit)(Object*,void*), void* data) const
{
	if (!m_proxies.count(parent)) return -1;
	int count = 0;
	// An Overlord passes everything on to the bunker on its back; any other add-on is its one passenger (OverlordContain).
	const Object* container = TheGameLogic->findObjectByID(static_cast<ObjectID>(parent));
	const ContainModuleInterface* contain = container ? container->getContain() : nullptr;
	if (contain && (contain->isOverlordContain() || contain->isRiderChangeContain()))
	{
		if (Object* rider = displayRiderOf(container))
		{
			if (contain->isOverlordContain() && rider->getContain()) return passengers(static_cast<uint32_t>(rider->getID()), visit, data);
			if (visit) visit(rider, data);
			++count;
		}
	}
	const auto it = m_passengers.find(parent);
	if (it == m_passengers.end()) return count;
	for (auto id : it->second) {
		auto* passenger = TheGameLogic->findObjectByID(static_cast<ObjectID>(id));
		if (!passenger || passenger->isDestroyed()) continue;
		if (visit) visit(passenger, data);
		++count;
	}
	return count;
}

bool ClientSnapshotApplier::isProxy(uint32_t id) const
{
	return m_proxies.find(id) != m_proxies.end();
}

bool ClientSnapshotApplier::passengerCount(const Object* container, int& count, int& slots) const
{
	if (!container) return false;
	struct Sum { int slots; } sum = { 0 };
	const int n = passengers(static_cast<uint32_t>(container->getID()), [](Object* p, void* out) {
		static_cast<Sum*>(out)->slots += std::max(1, static_cast<int>(p->getTransportSlotCount()));
	}, &sum);
	if (n < 0) return false;
	count = n;
	slots = sum.slots;
	return true;
}

int ClientSnapshotApplier::buttonState(const Object* obj, const CommandButton* button) const
{
	const auto it = obj ? m_proxies.find(static_cast<uint32_t>(obj->getID())) : m_proxies.end();
	return it == m_proxies.end() || !it->second.hasControl ? 0 : controlButtonState(obj, it->second.control, button);
}

bool ClientSnapshotApplier::parkingFull(const Object* obj) const
{
	const auto it = obj ? m_proxies.find(static_cast<uint32_t>(obj->getID())) : m_proxies.end();
	return it != m_proxies.end() && it->second.hasControl && controlParkingFull(obj, it->second.control);
}

bool ClientSnapshotApplier::isDisplayContained(const Object* obj) const
{
	if (!obj) return false;
	const auto it = m_proxies.find(static_cast<uint32_t>(obj->getID()));
	if (it == m_proxies.end())
		return obj->isContained() != FALSE;
	return it->second.containedBy != 0u || obj->isContained() != FALSE;
}

Object* ClientSnapshotApplier::displayContainerOf(const Object* obj) const
{
	if (!obj) return nullptr;
	const auto it = m_proxies.find(static_cast<uint32_t>(obj->getID()));
	if (it == m_proxies.end())
		return const_cast<Object*>(obj->getContainedBy());
	const uint32_t parentID = it->second.containedBy;
	if (!parentID || parentID == it->first)
		return nullptr;
	const auto parentIt = m_proxies.find(parentID);
	if (parentIt == m_proxies.end() || parentIt->second.isGhost)
		return nullptr;
	if (!TheGameLogic)
		return nullptr;
	Object* parentObj = TheGameLogic->findObjectByID(static_cast<ObjectID>(parentID));
	if (!parentObj || parentObj->isDestroyed())
		return nullptr;
	return parentObj;
}

Object* ClientSnapshotApplier::displayRiderOf(const Object* container) const
{
	if (!container || !isProxy(static_cast<uint32_t>(container->getID())))
		return nullptr;
	const auto it = m_riders.find(static_cast<uint32_t>(container->getID()));
	if (it == m_riders.end() || !TheGameLogic)
		return nullptr;
	Object* rider = TheGameLogic->findObjectByID(static_cast<ObjectID>(it->second));
	return (rider && !rider->isDestroyed()) ? rider : nullptr;
}

Object* ClientSnapshotApplier::displayRiddenBy(const Object* rider) const
{
	if (!rider || !rider->isKindOf(KINDOF_PORTABLE_STRUCTURE) || !isProxy(static_cast<uint32_t>(rider->getID())))
		return nullptr;
	Object* parent = displayContainerOf(rider);
	return (parent && parent->getContain()) ? parent : nullptr;
}

Object* ClientSnapshotApplier::topDisplayContainerOf(Object* obj) const
{
	if (!obj || obj->isDestroyed()) return nullptr;
	const auto startIt = m_proxies.find(static_cast<uint32_t>(obj->getID()));
	if (startIt == m_proxies.end())
	{
		Object* cur = obj;
		while (cur && cur->getContainedBy())
			cur = cur->getContainedBy();
		return cur;
	}
	Object* cur = obj;
	for (int depth = 0; depth < 8; ++depth)
	{
		const auto it = m_proxies.find(static_cast<uint32_t>(cur->getID()));
		if (it == m_proxies.end())
			return cur;
		if (it->second.containedBy == 0u)
			return cur;
		Object* parent = displayContainerOf(cur);
		if (!parent)
			return nullptr;
		cur = parent;
	}
	return nullptr;
}

bool ClientSnapshotApplier::flashVisible(uint32_t id, int slot) const
{
	const auto it = m_proxies.find(id);
	return it != m_proxies.end() && !it->second.isGhost && !it->second.hiddenByContainer &&
		it->second.flashes.visible(slot);
}

bool ClientSnapshotApplier::flashBarrelVisible(uint32_t id, int slot, int barrelIdx, int barrelCount) const
{
	const auto it = m_proxies.find(id);
	return it != m_proxies.end() && !it->second.isGhost && !it->second.hiddenByContainer &&
		it->second.flashes.visible(slot) &&
		it->second.flashes.activeBarrel(slot, barrelCount) == barrelIdx;
}

bool ClientSnapshotApplier::renderConstruction(uint32_t id, float& percent) const
{
	const auto it = m_proxies.find(id);
	return it != m_proxies.end() && !it->second.isGhost && !it->second.hiddenByContainer &&
		it->second.track.construction(m_renderFrame, percent);
}

bool ClientSnapshotApplier::eventOrigin(uint32_t id, uint32_t tick, RenderPose& pose) const
{
	const auto it = m_proxies.find(id);
	if (it == m_proxies.end()) return m_recentOrigins.find(id,tick,pose);
	const ProxyRecord& rec = it->second;
	if (rec.isGhost || rec.hiddenByContainer || !rec.track.count)
		return m_recentOrigins.find(id, tick, pose);
	// A delayed cue can predate a replacement. Never clamp it to the new
	// instance if the previous instance still covers its timestamp.
	if (tick < rec.track.samples[0].frame && m_recentOrigins.find(id,tick,pose)) return true;
	RenderPose rate;
	return rec.track.sample(tick,pose,rate);
}

bool ClientSnapshotApplier::renderJoint(uint32_t id, int slot, float& yaw, float& pitch) const
{
	const auto it = m_proxies.find(id);
	return it != m_proxies.end() && !it->second.isGhost && !it->second.hiddenByContainer && !it->second.flies &&
		it->second.track.joint(m_renderFrame, slot, yaw, pitch);
}

bool ClientSnapshotApplier::renderPose(uint32_t id, RenderPose& pose, RenderPose& rate) const
{
	const auto it = m_proxies.find(id);
	if (it == m_proxies.end() || it->second.isGhost || it->second.hiddenByContainer || !it->second.track.sample(m_renderFrame, pose, rate))
		return false;
	if (it->second.flies) it->second.track.flight(m_renderFrame, pose);
	if (it->second.landed) it->second.track.coast(m_renderFrame, pose);
	return true;
}

bool ClientSnapshotApplier::drawnTransform(const Object* obj, Matrix3D& m, bool model) const
{
	RenderPose pose, rate;
	if (!renderPose(static_cast<uint32_t>(obj->getID()), pose, rate)) return false;
	const ProxyRecord& rec = m_proxies.at(static_cast<uint32_t>(obj->getID()));
	const Drawable* draw = obj->getDrawable();
	m = *obj->getTransformMatrix();
	m.Rotate_Z(yawDelta(obj->getOrientation(), pose.yaw));
	m.Set_Translation(Vector3(pose.x, pose.y, pose.z));
	if (rec.flies || (model && rec.shownLook.moved()))
	{
		if (draw && !draw->isInstanceIdentity())
		{
			const Vector3 at = draw->getInstanceMatrix()->Get_Translation();
			m.Translate(at.X, at.Y, at.Z);
		}
		m.Rotate_Y(pose.pitch);
		m.Rotate_X(pose.roll);
	}
	else if (model && draw && !draw->isInstanceIdentity())
		m.postMul(*draw->getInstanceMatrix());
	return true;
}

void ClientSnapshotApplier::reset()
{
	m_renderFrame = -1;
	m_statsTime = 0;
	m_statsFrames = 0;
	m_cameraPositioned = false;
	m_passengers.clear();
	m_riders.clear();
	m_windowGuns.clear();
	m_flights.clear();
	m_streams.clear();
	m_proxies.clear();
	m_recentOrigins = RecentEventOrigins{};
	m_lastAppliedSeq = 0;
	m_nextLogFrame = 300;
}

size_t ClientSnapshotApplier::ghostCount() const
{
	size_t count = 0;
	for (const auto& kv : m_proxies)
	{
		if (kv.second.isGhost)
			++count;
	}
	return count;
}

static bool isViewerOwned(const Player* owner, const Player* localPlayer)
{
	if (!owner || !localPlayer)
		return false;
	if (owner == localPlayer)
		return true;
	return owner->getRelationship(localPlayer->getDefaultTeam()) == ALLIES;
}

Object* ClientSnapshotApplier::createProxy(const NetObjectState& state)
{
	if (!TheThingFactory || !TheGameLogic || !ThePlayerList || state.objectID == 0u)
		return nullptr;

	const ThingTemplate* tmpl = TheThingFactory->findByTemplateID(static_cast<UnsignedShort>(state.templateID));
	if (!tmpl)
	{
		std::printf("[ClientApplier] Unknown templateID=%u for server objectID=%u\n",
			static_cast<unsigned>(state.templateID), static_cast<unsigned>(state.objectID));
		std::fflush(stdout);
		return nullptr;
	}

	Player* owner = nullptr;
	if (state.ownerPlayerIndex < static_cast<uint8_t>(ThePlayerList->getPlayerCount()))
		owner = ThePlayerList->getNthPlayer(static_cast<Int>(state.ownerPlayerIndex));
	if (!owner)
		owner = ThePlayerList->getNeutralPlayer();
	Team* team = owner ? owner->getDefaultTeam() : nullptr;

	// Preserve the monotonic local counter across all proxy and FX creations.
	if (static_cast<uint32_t>(TheGameLogic->getObjectIDCounter())<CLIENT_LOCAL_ID_BASE)
		TheGameLogic->setObjectIDCounter(static_cast<ObjectID>(CLIENT_LOCAL_ID_BASE));
	TheGameLogic->reserveNextProxyID(static_cast<ObjectID>(state.objectID));
	struct ClearReservation { ~ClearReservation() { TheGameLogic->reserveNextProxyID(INVALID_ID); } } clear;
	Object* obj = TheThingFactory->newObject(tmpl, team);

	if (obj && static_cast<uint32_t>(obj->getID()) != state.objectID)
	{
		std::printf("[ClientApplier] WARNING: ID mismatch expected=%u got=%u (%s)\n",
			static_cast<unsigned>(state.objectID),
			static_cast<unsigned>(obj->getID()),
			tmpl->getName().str());
		std::fflush(stdout);
	}
	return obj;
}

void ClientSnapshotApplier::applyObjectState(Object* obj, ProxyRecord& rec, const NetObjectState& state, bool isNew, int viewer)
{
	if (!obj)
		return;

	const bool posChanged = isNew ||
		rec.lastPosX != state.posX ||
		rec.lastPosY != state.posY ||
		rec.lastPosZ != state.posZ;
	const bool ownerChanged = isNew || (rec.ownerPlayerIndex != state.ownerPlayerIndex);

	// Group 6: Owner (apply before position/partition so looker uses the right player)
	if (ownerChanged && ThePlayerList &&
		state.ownerPlayerIndex < static_cast<uint8_t>(ThePlayerList->getPlayerCount()))
	{
		if (Player* newOwner = ThePlayerList->getNthPlayer(static_cast<Int>(state.ownerPlayerIndex)))
		{
			if (obj->getControllingPlayer() != newOwner)
			{
				obj->setTeam(newOwner->getDefaultTeam());
			}
		}
		rec.ownerPlayerIndex = state.ownerPlayerIndex;
	}

	// Group 0: Position
	if (posChanged)
	{
		Coord3D pos;
		pos.x = dequantizePosXY(state.posX);
		pos.y = dequantizePosXY(state.posY);
		pos.z = dequantizePosZ(state.posZ);
		obj->setPosition(&pos);
		rec.lastPosX = state.posX;
		rec.lastPosY = state.posY;
		rec.lastPosZ = state.posZ;
	}

	// Group 1: Orientation
	obj->setOrientation(dequantizeAngle(state.orientation));

	// Group 3: Status bits (MUST run before Group 2: Health so OBJECT_STATUS_UNDER_CONSTRUCTION
	// is set prior to ActiveBody::internalChangeHealth() on a newly spawned 1% HP building;
	// otherwise ActiveBody triggers evaluateVisualCondition() for BODY_REALLYDAMAGED flames.)
	ObjectStatusMaskType wantStatus;
	for (Int bit = 0; bit < static_cast<Int>(OBJECT_STATUS_COUNT); ++bit)
	{
		// DESTROYED is local queue membership, not a visual status. Setting it here
		// makes destroyObject skip scheduling deletion; clearing it queues twice.
		if (bit == OBJECT_STATUS_DESTROYED ? obj->isDestroyed() : (bit < 64 && (state.statusBits & (1ull << bit))))
			wantStatus.set(bit);
	}
	const ObjectStatusMaskType curStatus = obj->getStatusBits();
	const bool hadUnderConstStatus = curStatus.test(OBJECT_STATUS_UNDER_CONSTRUCTION) != FALSE;
	const bool wantUnderConstStatus = wantStatus.test(OBJECT_STATUS_UNDER_CONSTRUCTION) != FALSE;
	if (curStatus != wantStatus)
	{
		ObjectStatusMaskType toClear = curStatus;
		toClear.clear(wantStatus);
		ObjectStatusMaskType toSet = wantStatus;
		toSet.clear(curStatus);
		if (toClear.any())
			obj->setStatus(toClear, FALSE);
		if (toSet.any())
			obj->setStatus(toSet, TRUE);
	}

	// TheSuperHackers @bugfix QA 2026-12-19 Stealth look (translucent for friends, heat-vision when detected) is set
	// by StealthUpdate::update, which never runs on the client. Derive it from the mirrored status bits instead.
	if (StealthUpdate* stealth = obj->getStealth())
	{
		if (Drawable* draw = obj->getDrawable())
			draw->setStealthLook(stealth->calcStealthLookForPresentation(rts::getObservedOrLocalPlayer()));
	}

	// Group 2: Health
	if (BodyModuleInterface* body = obj->getBodyModule())
	{
		const Real targetMax = dequantizeHealth(state.maxHealth);
		if (targetMax >= 1.0f && std::fabs(body->getMaxHealth() - targetMax) > 0.5f)
			body->setMaxHealth(targetMax, SAME_CURRENTHEALTH);
		const bool deferDamage = rec.hasDisplayedSample && !state.isGhost && !rec.hiddenByContainer && !hadUnderConstStatus && !wantUnderConstStatus;
		const BodyDamageType oldDamageState = isNew ? BODY_PRISTINE : body->getDamageState();
		const Real targetHp = dequantizeHealth(state.health);
		const Real delta = targetHp - body->getHealth();
		if (std::fabs(delta) > 0.5f)
		{
			s_deferDamageVisuals = deferDamage;
			body->internalChangeHealth(delta);
			s_deferDamageVisuals = false;
		}
		// TheSuperHackers @bugfix QA 2026-12-20 Damage-state particles (TransitionDamageFX smoke/sparks) only start from
		// attemptDamage, which never runs on the client.
		const BodyDamageType newDamageState = body->getDamageState();
		if (newDamageState != oldDamageState && deferDamage)
		{
			if (!rec.damagePending) rec.damageFrom = static_cast<uint8_t>(oldDamageState);
			rec.damagePending = true;
			rec.damageTick = m_applyTick;
		}
		else if (newDamageState != oldDamageState && !obj->isEffectivelyDead() &&
			(!wantUnderConstStatus || newDamageState < oldDamageState))
		{
			for (BehaviorModule** m = obj->getBehaviorModules(); m && *m; ++m)
				if (DamageModuleInterface* d = (*m)->getDamage())
					d->mirrorBodyDamageStateFromNet(oldDamageState, newDamageState);
		}
		if (!isNew && hadUnderConstStatus && !wantUnderConstStatus)
		{
			body->evaluateVisualCondition();
		}
	}

	if (state.supplyBoxes >= 0)
	{
		static const NameKeyType warehouseKey = NAMEKEY("SupplyWarehouseDockUpdate");
		if (auto* warehouse = static_cast<SupplyWarehouseDockUpdate*>(obj->findUpdateModule(warehouseKey)))
			warehouse->mirrorBoxes(state.supplyBoxes);
	}

	// Visibility is immediate. Group 4 follows the delayed render clock for live proxies,
	// but ghosts have no presentation track so apply their ModelConditionFlags directly here.
	rec.containedBy = state.containedBy;
	// TheSuperHackers @bugfix QA 2026-12-20 Hide only what the container really encloses, like Object::onContainedBy.
	// Overlord / Helix add-ons and payload turrets (Contra Superweapon Avenger) ride on top and stay visible.
	bool isContained = (state.containedBy != 0u);
	if (isContained && TheGameLogic)
	{
		Object* parent = TheGameLogic->findObjectByID(static_cast<ObjectID>(state.containedBy));
		ContainModuleInterface* contain = parent ? parent->getContain() : nullptr;
		// The client proxy is never really inside (its contain list is empty), so OverlordContain would answer
		// "enclosing"; portable structures are exactly the riders it does not enclose. Other containers do hide them (the flag
		// of a propaganda officer and camouflage are props inside a soldier: their rank star was floating next to him).
		if (contain && ((contain->isSpecialOverlordStyleContainer() && obj->isKindOf(KINDOF_PORTABLE_STRUCTURE)) || !contain->isEnclosingContainerFor(obj)))
			isContained = false;
	}
	if (isNew)
	{
		rec.flies = obj->isKindOf(KINDOF_PROJECTILE) || obj->getProjectileUpdateInterface() != nullptr;
		rec.firstTick = m_applyTick;
		rec.waiting = rec.flies && !state.isGhost && !isContained && m_renderFrame >= 0 && m_renderFrame < m_applyTick;
		if (rec.waiting) m_flights.push_back(state.objectID);
	}
	rec.landed = false;
	if (Drawable* draw = obj->getDrawable())
	{
		// Group 8: Container visibility (hide contained proxies so they do not float outside transports/buildings)
		if (isContained != rec.hiddenByContainer)
		{
			draw->setDrawableHidden((isContained || state.look.hidden) ? TRUE : FALSE);
			rec.hiddenByContainer = isContained;
		}
		if (isNew || !(rec.look == state.look))
		{
			rec.look = state.look;
			// On screen with the model state of the same tick (a missile leaves the launcher when the shot is seen).
			// Shells hide after the hit: never before the picture has reached it, even when both arrive in the same frame.
			if (isNew || state.isGhost || isContained || (!rec.hasDisplayedSample && !rec.flies) || rec.looks.size() > 64u)
			{
				rec.looks.clear();
				showLook(obj, draw, rec, state.look);
				// A closed parachute hides itself when it is made; only the server knows when it opens.
				if (isNew) draw->setDrawableHidden((isContained || state.look.hidden || rec.waiting) ? TRUE : FALSE);
			}
			else
				rec.looks.emplace_back(m_applyTick, state.look);
		}
		if (state.isGhost)
		{
			ModelConditionFlags flags;
			for (Int bit = 0; bit < static_cast<Int>(MODELCONDITION_COUNT); ++bit)
			{
				const uint64_t word = bit < 64 ? state.modelCondLo : state.modelCondHi;
				if (word & (1ull << (bit % 64))) flags.set(bit);
			}
			if (draw->getModelConditionFlags() != flags)
				draw->replaceModelConditionFlags(flags, FALSE);
		}
	}
	else
	{
		rec.hiddenByContainer = isContained;
	}

	// TheSuperHackers @fix CTO2 2026-12-13 Mirror remote power and temporary outages.
	if ((isNew || ownerChanged) && obj->isKindOf(KINDOF_POWERED) && ThePlayerList)
	{
		const Player* owner = obj->getControllingPlayer();
		const Bool brownOut = owner && owner->getEnergy() && !owner->getEnergy()->hasSufficientPower();
		if (brownOut)
			obj->setDisabled(DISABLED_UNDERPOWERED);
		else
			obj->clearDisabled(DISABLED_UNDERPOWERED);
	}

	// Group 5: Construction percent
	const Real constr = (state.constructionPercent >= CONSTRUCTION_MAX)
		? -1.0f
		: static_cast<Real>(state.constructionPercent);
	obj->setConstructionPercent(constr);
	UpgradeMaskType completed;
	completed.clear();
	for (auto idx : state.objectUpgrades) completed.set(idx);
	// TheSuperHackers @bugfix QA 2026-12-20 Refresh the command card when an object upgrade lands (drone buttons stayed lit).
	if (!(completed == obj->getObjectCompletedUpgradeMask()))
	{
		obj->setPresentationUpgrades(completed);
		if (TheControlBar && obj->getDrawable() && obj->getDrawable()->isSelected())
			TheControlBar->markUIDirty();
	}

	if (!state.isGhost && (!rec.hasControl || !(rec.control == state.control)))
	{
		if (showControlState(obj, state.control, rec.hasControl ? &rec.control : nullptr, state.ownerPlayerIndex == viewer) &&
			TheControlBar && obj->getDrawable() && obj->getDrawable()->isSelected())
			TheControlBar->markUIDirty();
		rec.control = state.control;
		rec.hasControl = true;
	}

	// Group 7: Veterancy (no audio/FX feedback on client proxy sync)
	if (ExperienceTracker* et = obj->getExperienceTracker())
	{
		if (static_cast<uint8_t>(et->getVeterancyLevel()) != state.veterancy)
			et->setVeterancyLevel(static_cast<VeterancyLevel>(state.veterancy), FALSE);
	}

	// TheSuperHackers @feature S5-02/v13 Shroud, dynamic vision (Spy Drone/Satellite/ViewObjectRange),
	// spied enemy vision (CIA Intelligence/Satellite Hack), and overridable special-power steering.
	const bool nowUnderConst = (state.statusBits & (1ull << OBJECT_STATUS_UNDER_CONSTRUCTION)) != 0ull;
	const bool underConstChanged = isNew || (rec.wasUnderConstruction != nowUnderConst);
	rec.wasUnderConstruction = nowUnderConst;

	const Player* viewerPlayer = nullptr;
	if (ThePlayerList)
	{
		if (viewer >= 0 && viewer < ThePlayerList->getPlayerCount())
			viewerPlayer = ThePlayerList->getNthPlayer(viewer);
		if (!viewerPlayer)
			viewerPlayer = ThePlayerList->getLocalPlayer();
	}
	const bool viewerOwned = isViewerOwned(obj->getControllingPlayer(), viewerPlayer);
	const bool wantVisionSpied = !state.isGhost && state.visionSpied && !viewerOwned && viewerPlayer != nullptr;
	const int wantSpiedPlayer = wantVisionSpied ? static_cast<int>(viewerPlayer->getPlayerIndex()) : -1;

	bool partitionRefreshed = false;
	if (rec.visionSpiedPlayer != wantSpiedPlayer)
	{
		if (rec.visionSpiedPlayer >= 0)
		{
			obj->setVisionSpied(FALSE, rec.visionSpiedPlayer);
			rec.visionSpiedPlayer = -1;
			partitionRefreshed = true;
		}
	}

	if (!state.isGhost && (viewerOwned || wantVisionSpied))
	{
		const Real curRange = obj->getShroudClearingRange();
		const Real targetRange = static_cast<Real>(state.shroudClearingRange);
		rec.lastShroudClearingRange = state.shroudClearingRange;
		if (curRange != targetRange)
		{
			obj->setShroudClearingRange(targetRange);
			const Coord3D* p = obj->getPosition();
			if (p && (p->x || p->y || p->z))
				partitionRefreshed = true;
		}
	}

	if (rec.visionSpiedPlayer != wantSpiedPlayer && wantSpiedPlayer >= 0)
	{
		obj->setVisionSpied(TRUE, wantSpiedPlayer);
		rec.visionSpiedPlayer = wantSpiedPlayer;
		partitionRefreshed = true;
	}

	if (!partitionRefreshed && (posChanged || ownerChanged || underConstChanged) && (viewerOwned || wantVisionSpied))
	{
		obj->handlePartitionCellMaintenance();
	}

	const bool mirrorOverride = !state.isGhost && state.ownerPlayerIndex == viewer && state.overridableActive;
	for (auto m = obj->getBehaviorModules(); m && *m; ++m)
	{
		if (SpecialPowerUpdateInterface* spu = (*m)->getSpecialPowerUpdateInterface())
		{
			if (spu->doesSpecialPowerHaveOverridableDestination())
				spu->mirrorOverridableActive(mirrorOverride);
		}
	}

	// TheSuperHackers @bugfix QA 2026-12-20 Proxies run no AI, so DozerPrimaryIdleState never fills the idle-worker
	// button on the client. The server marks idle dozers/workers with NET_STATUS_IDLE_WORKER_BIT.
	if (TheInGameUI && obj->isKindOf(KINDOF_DOZER))
	{
		const Player* controller = obj->getControllingPlayer();
		const int idlePlayer = (!state.isGhost && controller && !obj->isEffectivelyDead() &&
			(state.statusBits & (1ull << NET_STATUS_IDLE_WORKER_BIT))) ? controller->getPlayerIndex() : -1;
		// Player::becomingTeamMember also adds a fresh proxy whose unticked AI reports idle; clear that too.
		if (idlePlayer < 0 && controller)
			TheInGameUI->removeIdleWorker(obj, controller->getPlayerIndex());
		if (rec.idleWorkerPlayer != idlePlayer)
		{
			if (rec.idleWorkerPlayer >= 0)
				TheInGameUI->removeIdleWorker(obj, rec.idleWorkerPlayer);
			if (idlePlayer >= 0)
				TheInGameUI->addIdleWorker(obj);
			rec.idleWorkerPlayer = idlePlayer;
		}
	}
}

// TheSuperHackers @feature CTO2 2026-12-13 Exercise real player-grid application in isolated proxy QA.
static void applyGridSnapshots(const NetPlayerState& ps)
{
	for (Int i=0;i<ThePlayerList->getPlayerCount() && static_cast<size_t>(i)<ps.grids.size();++i) {
		Player* owner=ThePlayerList->getNthPlayer(i);
		const auto& g=ps.grids[i];
		if (owner && owner->getEnergy()) owner->getEnergy()->setSnapshotTotals(g.produced,g.consumed,g.outageUntil);
	}
}

void ClientSnapshotApplier::applyPlayerState(const NetClient& client, const NetPlayerState& ps)
{
	if (!ThePlayerList)
		return;

	Player* localPlayer = ThePlayerList->getLocalPlayer();
	if (!localPlayer)
		localPlayer = ThePlayerList->getNthPlayer(static_cast<Int>(client.realPlayerIndex()));
	if (!localPlayer)
		return;

	localPlayer->refreshNetworkProgression();

	// The server emits contiguous entries per producer. Clear old mirrors on
	// completion, cancellation, loss of ownership or loss of visibility.
	for (const auto& pair : m_proxies)
	{
		Object* obj=TheGameLogic->findObjectByID(static_cast<ObjectID>(pair.first));
		auto* pu=obj ? obj->getProductionUpdateInterface() : nullptr;
		if (!pu) continue;
		const Net::QueueItem* first=nullptr;
		unsigned count=0;
		if (!pair.second.isGhost && obj->getControllingPlayer()==localPlayer)
		{
			for (const auto& q : ps.queues)
			{
				if (q.producer==pair.first) { if (!first) first=&q; ++count; }
				else if (first) break;
			}
		}
		pu->mirrorQueue(first,count);
	}
	applyGridSnapshots(ps);
	if (Money* money = localPlayer->getMoney())
	{
		const UnsignedInt cur = money->countMoney();
		const UnsignedInt target = static_cast<UnsignedInt>(ps.money);
		if (target > cur)
			money->deposit(target - cur, FALSE);
		else if (cur > target)
			money->withdraw(cur - target, FALSE);
	}

	// Mirror completed and in-progress player upgrades strictly as presentation masks
	// (never call Player::addUpgrade on a frozen client, which invokes gameplay UpgradeModules).
	{
		UpgradeMaskType completed;
		completed.clear();
		for (uint32_t idx : ps.upgrades)
		{
			if (idx < static_cast<uint32_t>(UPGRADE_MAX_COUNT))
				completed.set(static_cast<Int>(idx));
		}
		UpgradeMaskType inProgress;
		inProgress.clear();
		if (TheUpgradeCenter != nullptr)
		{
			for (const Net::QueueItem& q : ps.queues)
			{
				if (!q.upgrade)
					continue;
				if (const UpgradeTemplate* ut = TheUpgradeCenter->findUpgradeByKey(static_cast<NameKeyType>(q.key)))
				{
					if (ut->getUpgradeType() == UPGRADE_TYPE_PLAYER)
						inProgress.set(ut->getUpgradeMask());
				}
			}
		}
		if (localPlayer->setPresentationUpgrades(completed, inProgress))
		{
			if (TheControlBar)
				TheControlBar->markUIDirty();
		}
	}
}

static const ModelConditionFlagType s_usingFlags[3] = { MODELCONDITION_USING_WEAPON_A, MODELCONDITION_USING_WEAPON_B, MODELCONDITION_USING_WEAPON_C };
static const ModelConditionFlagType s_shotFlags[3][4] =
{
	{ MODELCONDITION_FIRING_A, MODELCONDITION_BETWEEN_FIRING_SHOTS_A, MODELCONDITION_RELOADING_A, MODELCONDITION_PREATTACK_A },
	{ MODELCONDITION_FIRING_B, MODELCONDITION_BETWEEN_FIRING_SHOTS_B, MODELCONDITION_RELOADING_B, MODELCONDITION_PREATTACK_B },
	{ MODELCONDITION_FIRING_C, MODELCONDITION_BETWEEN_FIRING_SHOTS_C, MODELCONDITION_RELOADING_C, MODELCONDITION_PREATTACK_C },
};

void ClientSnapshotApplier::showShot(uint32_t id, int slot, unsigned barrel, uint32_t tick, bool emptiesClip)
{
	m_shotsMarked = true;
	const auto it = m_proxies.find(id);
	if (it == m_proxies.end() || slot < 0 || slot >= 3 || m_renderFrame < 0) return;
	ProxyRecord& rec = it->second;
	if (rec.isGhost || rec.hiddenByContainer || !rec.hasDisplayedSample || m_renderFrame > tick + 6.0) return;
	Object* obj = TheGameLogic->findObjectByID(static_cast<ObjectID>(id));
	Drawable* draw = obj ? obj->getDrawable() : nullptr;
	if (!draw) return;
	rec.flashes.shot(slot, barrel);
	rec.shotSlot = slot;
	rec.shotTick = static_cast<uint32_t>(m_renderFrame);
	rec.shotServerTick = tick;
	rec.shotReloads = emptiesClip;
	ModelConditionFlags flags = draw->getModelConditionFlags();
	for (const auto& other : s_shotFlags)
		for (ModelConditionFlagType bit : other) flags.set(bit, 0);
	for (ModelConditionFlagType bit : s_usingFlags) flags.set(bit, 0);
	flags.set(s_usingFlags[slot]);
	flags.set(s_shotFlags[slot][0]);
	if (draw->getModelConditionFlags() != flags)
		draw->replaceModelConditionFlags(flags, FALSE);
}

// TheSuperHackers @bugfix QA 2026-12-29 Soldiers shooting out of a building: the "GarrisonGun" barrel in the window, which
// GarrisonContain makes in the original. No contain logic runs here; a soldier at a window is not at the building's position.
void ClientSnapshotApplier::updateWindowGuns()
{
	static const ThingTemplate* gunTemplate = TheThingFactory->findTemplate("GarrisonGun", FALSE);
	if (!gunTemplate || !TheGameClient) return;
	const auto windowOf = [](const ProxyRecord& rec) -> const Object* {
		if (rec.containedBy == 0u || !rec.hiddenByContainer || rec.isGhost) return nullptr;
		const Object* soldier = TheGameLogic->findObjectByID(static_cast<ObjectID>(rec.objectID));
		const Object* building = TheGameLogic->findObjectByID(static_cast<ObjectID>(rec.containedBy));
		if (!soldier || !building || !building->getContain() || !building->getContain()->isGarrisonable()) return nullptr;
		const Coord3D *a = soldier->getPosition(), *b = building->getPosition();
		return std::fabs(a->x - b->x) + std::fabs(a->y - b->y) + std::fabs(a->z - b->z) > 1.0f ? soldier : nullptr;
	};
	for (auto it = m_windowGuns.begin(); it != m_windowGuns.end();)
	{
		Drawable* gun = TheGameClient->findDrawableByID(static_cast<DrawableID>(it->second.drawable));
		const auto rec = m_proxies.find(it->first);
		if (!gun || rec == m_proxies.end() || !windowOf(rec->second))
		{
			if (gun) TheGameClient->destroyDrawable(gun);
			it = m_windowGuns.erase(it);
			continue;
		}
		if (it->second.flashEnd >= 0 && m_renderFrame > it->second.flashEnd)
		{
			gun->clearModelConditionState(MODELCONDITION_FIRING_A);
			it->second.flashEnd = -1;
		}
		++it;
	}
	for (const auto& entry : m_proxies)
	{
		const Object* soldier = windowOf(entry.second);
		if (!soldier) continue;
		WindowGun& slot = m_windowGuns[entry.first];
		Drawable* gun = slot.drawable ? TheGameClient->findDrawableByID(static_cast<DrawableID>(slot.drawable)) : nullptr;
		if (!gun)
		{
			gun = TheThingFactory->newDrawable(gunTemplate);
			if (!gun) continue;
			slot.drawable = static_cast<uint32_t>(gun->getID());
			const Coord3D* b = TheGameLogic->findObjectByID(static_cast<ObjectID>(entry.second.containedBy))->getPosition();
			gun->setOrientation(WWMath::Atan2(soldier->getPosition()->y - b->y, soldier->getPosition()->x - b->x)); // out of the window until the first shot
		}
		gun->setPosition(soldier->getPosition());
	}
}

void ClientSnapshotApplier::showWindowShot(uint32_t id, const Coord3D& target, bool flash)
{
	const auto it = m_windowGuns.find(id);
	Drawable* gun = it != m_windowGuns.end() ? TheGameClient->findDrawableByID(static_cast<DrawableID>(it->second.drawable)) : nullptr;
	if (!gun) return;
	gun->setOrientation(WWMath::Atan2(target.y - gun->getPosition()->y, target.x - gun->getPosition()->x));
	if (!flash) return;
	gun->setModelConditionState(MODELCONDITION_FIRING_A);
	it->second.flashEnd = m_renderFrame + LOGICFRAMES_PER_SECOND / 7; // MUZZLE_FLASH_LIFETIME
}

void ClientSnapshotApplier::setAnimTime(uint32_t id, uint32_t tick, uint32_t packed)
{
	const auto it = m_proxies.find(id);
	if (it == m_proxies.end() || it->second.isGhost) return;
	it->second.animTime = packed;
	it->second.animTimeTick = tick;
	it->second.animTimeApplied = false;
	// The model state it belongs to is on screen already, or comes with the next snapshot sample.
	if (it->second.hasDisplayedSample && it->second.displayedSample >= tick)
		if (Object* obj = TheGameLogic->findObjectByID(static_cast<ObjectID>(id)))
			applyAnimTime(obj->getDrawable(), it->second);
}

void ClientSnapshotApplier::applyAnimTime(Drawable* draw, ProxyRecord& rec)
{
	const uint32_t frames = rec.animTime & 0x00FFFFFFu;
	const AnimTimeKind kind = static_cast<AnimTimeKind>((rec.animTime >> 24) & 0x7Fu);
	// A snapshot stamped with the tick of the event can still hold the state before it: keep the time for the next one too.
	if (rec.displayedSample >= rec.animTimeTick + 2u) rec.animTime = 0;
	rec.animTimeApplied = true;
	if (!draw) return;
	switch (kind)
	{
	case AnimTimeKind::LOOP: if (frames) draw->setAnimationLoopDuration(frames); break;
	case AnimTimeKind::COMPLETE: if (frames) draw->setAnimationCompletionTime(frames); break;
	case AnimTimeKind::FRAME: draw->setAnimationFrame(static_cast<int>(frames)); break;
	}
}

static void showLookClip(Drawable* draw, const NetLook& look)
{
	if (!look.hasClip()) return;
	for (int slot = 0; slot < 3; ++slot)
		if (look.clip[2 * slot + 1] != 0u)
			draw->updateDrawableClipStatus(std::min(look.clip[2 * slot], look.clip[2 * slot + 1]), look.clip[2 * slot + 1], static_cast<WeaponSlotType>(slot));
}

static void setLookDecalSize(const Object* obj, Drawable* draw, uint8_t decal)
{
	if (decal == 0u || decal == TERRAIN_DECAL_CHEMSUIT + 1 || obj->isKindOf(KINDOF_INFANTRY)) return;
	const Real size = (decal == TERRAIN_DECAL_CRATE + 1 ? 2.5f : 3.5f) * obj->getGeometryInfo().getMajorRadius(); // CreateCrateDie, HordeUpdate
	draw->setTerrainDecalSize(size, size);
}

// TheSuperHackers @feature QA 2026-12-28 Show what the logic of the server did to the picture (see NetLook).
void ClientSnapshotApplier::showLook(Object* obj, Drawable* draw, ProxyRecord& rec, const NetLook& look)
{
	const NetLook& old = rec.shownLook;
	if (look.tint != old.tint)
		for (int bit = 0; bit < 5; ++bit)
		{
			const TintStatus status = static_cast<TintStatus>(1 << bit);
			if (look.tint & (1 << bit)) draw->setTintStatus(status); else draw->clearTintStatus(status);
		}
	if (look.decal != old.decal)
	{
		if (look.decal != 0u)
		{
			const TerrainDecalType type = static_cast<TerrainDecalType>(look.decal - 1);
			draw->setTerrainDecal(type);
			setLookDecalSize(obj, draw, look.decal);
			if (type != TERRAIN_DECAL_CHEMSUIT) draw->setTerrainDecalFadeTarget(1.0f, 0.03f);
		}
		else if (old.decal == TERRAIN_DECAL_CHEMSUIT + 1) draw->setTerrainDecal(TERRAIN_DECAL_NONE);
		else draw->setTerrainDecalFadeTarget(0.0f, -0.03f);
	}
	if (look.healing != old.healing)
		if (BodyModuleInterface* body = obj->getBodyModule())
			body->mirrorHealingFromNet(look.healing ? TRUE : FALSE);
	if (look.hidden != old.hidden && !rec.hiddenByContainer && !rec.waiting)
		draw->setDrawableHidden(look.hidden ? TRUE : FALSE);
	if (look.scale != old.scale)
		draw->setInstanceScale(look.scale ? look.scale / 256.0f : obj->getTemplate()->getAssetScale());
	if (look.moved())
	{
		float pitch, roll;
		look.angles(pitch, roll);
		Matrix3D m(1);
		m.Translate(look.move[0] / 8.0f, look.move[1] / 8.0f, look.move[2] / 8.0f);
		m.Rotate_Y(pitch);
		m.Rotate_X(roll);
		draw->setInstanceMatrix(&m);
	}
	else if (old.moved())
		draw->setInstanceMatrix(nullptr);
	if (look.parts != old.parts)
	{
		for (size_t i = 0; i < look.parts.size(); )
		{
			const size_t end = look.parts.find(';', i);
			if (end == std::string::npos) break;
			draw->showSubObject(AsciiString(look.parts.substr(i + 1, end - i - 1).c_str()), look.parts[i] == '+');
			i = end + 1;
		}
		draw->updateSubObjects();
	}
	rec.shownLook = look;
	showLookClip(draw, look);
}

bool ClientSnapshotApplier::s_deferDamageVisuals = false;

void ClientSnapshotApplier::showDamageState(Object* obj, Drawable* draw, ProxyRecord& rec, uint32_t tick)
{
	BodyModuleInterface* body = obj->getBodyModule();
	if (!body) { rec.damagePending = false; return; }
	const ModelConditionFlags shownFlags = draw->getModelConditionFlags();
	const BodyDamageType now = body->getDamageState();
	const BodyDamageType shown = shownFlags.test(MODELCONDITION_RUBBLE) ? BODY_RUBBLE
		: shownFlags.test(MODELCONDITION_REALLY_DAMAGED) ? BODY_REALLYDAMAGED
		: shownFlags.test(MODELCONDITION_DAMAGED) ? BODY_DAMAGED : BODY_PRISTINE;
	// Some objects do not show their damage in the model flags: go by the tick for them.
	if (shown != now && tick < rec.damageTick) return;
	const BodyDamageType from = static_cast<BodyDamageType>(rec.damageFrom);
	rec.damagePending = false;
	if (from == now) return;
	body->evaluateVisualCondition();
	if (!obj->isEffectivelyDead())
		for (BehaviorModule** m = obj->getBehaviorModules(); m && *m; ++m)
			if (DamageModuleInterface* d = (*m)->getDamage())
				d->mirrorBodyDamageStateFromNet(from, now);
	if (draw->getModelConditionFlags() != shownFlags)
		draw->replaceModelConditionFlags(shownFlags, FALSE);
}

void ClientSnapshotApplier::updatePresentationStates()
{
	static_assert(MODELCONDITION_COUNT <= 128, "Snapshot flag capacity exceeded");
	for (auto& entry : m_proxies)
	{
		ProxyRecord& rec = entry.second;
		if (rec.isGhost || rec.hiddenByContainer) continue;
		const auto* sample = rec.track.stateAt(m_renderFrame);
		const bool shotOver = rec.shotSlot >= 0 && static_cast<uint32_t>(m_renderFrame) > rec.shotTick;
		if (!sample || (rec.hasDisplayedSample && rec.displayedSample == sample->frame && !shotOver)) continue;
		Object* obj = TheGameLogic->findObjectByID(static_cast<ObjectID>(entry.first));
		Drawable* draw = obj ? obj->getDrawable() : nullptr;
		if (!draw) continue;
		if (PhysicsBehavior* physics = obj->getPhysics())
		{
			const MotionSample motion = MotionSample::unpack(sample->motion);
			Coord3D v, a;
			v.x = motion.vx; v.y = motion.vy; v.z = motion.vz;
			a.x = motion.ax; a.y = motion.ay; a.z = motion.az;
			physics->setPresentationMotion(v, a, static_cast<PhysicsTurningType>(motion.turn),
				motion.motive ? 0xffffffffu : 0u);
		}
		ModelConditionFlags flags;
		for (Int bit = 0; bit < static_cast<Int>(MODELCONDITION_COUNT); ++bit)
		{
			const uint64_t word = bit < 64 ? sample->lo : sample->hi;
			if (word & (1ull << (bit % 64))) flags.set(bit);
		}
		if (!m_shotsMarked)
			rec.track.visitChanges(rec.displayedSample, rec.hasDisplayedSample, m_renderFrame,
				[&rec](const PresentationTrack::Sample& s) {
					auto bit = [&s](int n) { return ((n<64 ? s.lo : s.hi) >> (n%64)) & 1u; };
					rec.flashes.observe(unsigned(bit(MODELCONDITION_FIRING_A) |
						(bit(MODELCONDITION_FIRING_B)<<1) | (bit(MODELCONDITION_FIRING_C)<<2)));
				});
		if (rec.shotSlot >= 0)
		{
			const auto& shot = s_shotFlags[rec.shotSlot];
			const auto clearShotFlags = [&flags]() {
				for (const auto& other : s_shotFlags)
					for (ModelConditionFlagType bit : other) flags.set(bit, 0);
				for (ModelConditionFlagType bit : s_usingFlags) flags.set(bit, 0);
			};
			if (!shotOver)
			{
				clearShotFlags();
				flags.set(s_usingFlags[rec.shotSlot]);
				flags.set(shot[0]);
			}
			else if (sample->frame <= rec.shotServerTick || (sample->frame == rec.shotServerTick + 1u && flags.test(shot[0])))
			{
				// The shot took one tick, but its sample (stamped with its tick or the next one) is held for two, or the sample
				// on screen is still the one before the shot. Show what really follows. A wrong state here restarts the
				// attack animation (infantry seemed to stutter while fighting) or cuts it short.
				const auto* next = rec.track.stateAfter(std::max<double>(m_renderFrame, rec.shotServerTick));
				const auto nextHas = [next](ModelConditionFlagType bit) {
					return (((bit < 64 ? next->lo : next->hi) >> (bit % 64)) & 1ull) != 0;
				};
				clearShotFlags();
				if (next && !nextHas(s_shotFlags[0][0]) && !nextHas(s_shotFlags[1][0]) && !nextHas(s_shotFlags[2][0]))
				{
					for (const auto& other : s_shotFlags)
						for (ModelConditionFlagType bit : other) if (nextHas(bit)) flags.set(bit);
					for (ModelConditionFlagType bit : s_usingFlags) if (nextHas(bit)) flags.set(bit);
				}
				else
				{
					flags.set(s_usingFlags[rec.shotSlot]);
					flags.set(rec.shotReloads ? shot[2] : shot[1]);
				}
			}
			else
				rec.shotSlot = -1;
		}

		const bool stateChanged = draw->getModelConditionFlags() != flags;
		if (stateChanged)
			draw->replaceModelConditionFlags(flags, FALSE);
		size_t lookCount = 0;
		while (lookCount < rec.looks.size() && rec.looks[lookCount].first <= sample->frame) ++lookCount;
		if (lookCount != 0)
		{
			const NetLook look = rec.looks[lookCount - 1].second;
			rec.looks.erase(rec.looks.begin(), rec.looks.begin() + lookCount);
			showLook(obj, draw, rec, look);
		}
		else if (stateChanged)
		{
			// A new model comes with all its missiles and the default circle.
			setLookDecalSize(obj, draw, rec.shownLook.decal);
			showLookClip(draw, rec.shownLook);
		}
		if (rec.shownLook.scale != 0u)
		{
			static const NameKeyType empKey = NAMEKEY("EMPUpdate");
			if (auto* emp = static_cast<EMPUpdate*>(obj->findUpdateModule(empKey))) emp->mirrorColorFromNet(sample->frame);
		}
		if (rec.damagePending)
			showDamageState(obj, draw, rec, sample->frame);
		rec.displayedSample = sample->frame;
		if (rec.animTime != 0 && sample->frame >= rec.animTimeTick)
		{
			if (stateChanged || !rec.animTimeApplied)
				applyAnimTime(draw, rec);
			else if (sample->frame >= rec.animTimeTick + 2u)
				rec.animTime = 0;
		}
		rec.hasDisplayedSample = true;
	}
}

void ClientSnapshotApplier::applyIfNeeded(NetClient& client)
{
	if (!TheGameLogic || !TheGameLogic->isInGame() || !client.hasValidBaseline())
		return;

	const uint64_t seq = client.snapshotSequence();
	const double latest = client.appliedFrame();
	const float dt = TheFramePacer->getUpdateTime();
	// TheSuperHackers @fix CTO2 2026-12-13 Align proxy playback with the native frozen/halted clock.
	const bool stopped=TheFramePacer->isTimeFrozen() || TheFramePacer->isGameHalted();
	if (!stopped) for (auto& entry : m_proxies) entry.second.flashes.advance(dt);
	const double previous = m_renderFrame;
	m_renderFrame=nextPresentationFrame(previous,latest,dt*LOGICFRAMES_PER_SECOND,seq!=m_lastAppliedSeq,stopped);
	m_lastDelayTicks = latest - m_renderFrame;
	m_fpsWindowTime += dt;
	++m_fpsWindowFrames;
	if (m_fpsWindowTime >= 0.5f)
	{
		m_lastFps = static_cast<float>(m_fpsWindowFrames) / m_fpsWindowTime;
		m_fpsWindowTime = 0;
		m_fpsWindowFrames = 0;
	}
	if (TheGlobalData->m_renderDiag)
	{
		m_statsTime += dt;
		++m_statsFrames;
		if (m_statsTime >= 3.f)
		{
			std::printf("[Presentation] fps=%.1f cap=%d logicHz=%d delayTicks=%.2f\n", m_statsFrames/m_statsTime,
				TheFramePacer->getActualFramesPerSecondLimit(), TheFramePacer->getActualLogicTimeScaleFps(), latest-m_renderFrame);
			std::fflush(stdout);
			m_statsFrames = 0;
			m_statsTime = 0;
		}
	}
	// Keep the displayed samples resident through long pauses. NetClient still
	// receives and validates packets; apply its newest baseline on resume.
	if (stopped && previous >= 0 && latest >= previous) return;
	updateFlights();
	if (seq == m_lastAppliedSeq)
	{
		if (std::floor(previous) != std::floor(m_renderFrame)) { updatePresentationStates(); updateWindowGuns(); }
		return;
	}
	m_lastAppliedSeq = seq;
	m_recentOrigins.expire(m_renderFrame);

	// TheSuperHackers @bugfix QA 2026-12-30 After a long frame only the newest world counted: shells that came and went meanwhile
	// were never seen, and longer flights lost the turns between.
	for (const NetClient::SkippedWorld& world : client.takeSkippedWorlds())
		if (world.frame + 12.0 > m_renderFrame) applyObjects(world.objects, world.frame, client.realPlayerIndex(), true);
	applyObjects(client.worldObjects(),client.appliedFrame(),client.realPlayerIndex());
	// Flush destroyed proxies immediately so high-FPS render frames never draw/query onDelete()'d modules.
	TheGameLogic->processDestroyList();
	TheAI->pathfinder()->processPathfindQueue(); // no units wait for a path here, only new or lost buildings change the zones
	applyPlayerState(client, client.playerState());

	if (!m_cameraPositioned)
		ensureCameraOnOwnBase(client);

	const uint32_t serverFrame = client.appliedFrame();
	if (serverFrame >= m_nextLogFrame)
	{
		logPeriodicStats(client, serverFrame);
		while (m_nextLogFrame <= serverFrame)
			m_nextLogFrame += 300u;
	}
}

void ClientSnapshotApplier::removeProxy(std::unordered_map<uint32_t, ProxyRecord>::iterator it, uint32_t tick)
{
	if (!it->second.isGhost && !it->second.hiddenByContainer)
		m_recentOrigins.remember(it->first, tick, it->second.track);
	Net::traceStep("remove",it->first,it->second.templateID);
	if (Object* obj = TheGameLogic->findObjectByID(static_cast<ObjectID>(it->first)))
	{
		if (it->second.visionSpiedPlayer >= 0 && !obj->isDestroyed())
		{
			obj->setVisionSpied(FALSE, it->second.visionSpiedPlayer);
			it->second.visionSpiedPlayer = -1;
		}
		if (TheInGameUI && it->second.idleWorkerPlayer >= 0)
			TheInGameUI->removeIdleWorker(obj, it->second.idleWorkerPlayer);
		TheGameLogic->destroyObject(obj);
	}
	m_proxies.erase(it);
}

// TheSuperHackers @bugfix QA 2026-12-30 The jets of flame and toxin weapons join the projectiles of one weapon. Only the logic of the server
// knew which ones (Weapon::newProjectileFired), so players never saw them. Find the new projectile and the stream object of a shot.
void ClientSnapshotApplier::showStream(uint32_t shooter, const WeaponTemplate* weapon, const Coord3D& target, uint32_t tick)
{
	if (!weapon || !weapon->getProjectileTemplate() || weapon->getProjectileStreamName().isEmpty() || !TheGameLogic) return;
	const auto source = m_proxies.find(shooter);
	const ThingTemplate* streamTmpl = TheThingFactory->findTemplate(weapon->getProjectileStreamName());
	if (source == m_proxies.end() || !source->second.track.count || !streamTmpl) return;
	Stream& stream = m_streams[{shooter, weapon}];
	const RenderPose at = source->second.track.samples[source->second.track.count - 1].pose;
	const auto dist2 = [&at](const ProxyRecord& r) {
		const RenderPose& p = r.track.samples[0].pose;
		return (p.x - at.x) * (p.x - at.x) + (p.y - at.y) * (p.y - at.y);
	};
	const uint16_t shotType = weapon->getProjectileTemplate()->getTemplateID(), streamType = streamTmpl->getTemplateID();
	const bool searchStream = m_proxies.find(stream.id) == m_proxies.end();
	uint32_t projectile = 0, found = 0;
	float bestShot = 1e9f, bestStream = 1e9f;
	for (const auto& entry : m_proxies)
	{
		const ProxyRecord& r = entry.second;
		if (r.isGhost || !r.track.count || r.ownerPlayerIndex != source->second.ownerPlayerIndex) continue;
		if (r.templateID == shotType && entry.first > stream.lastShot && r.firstTick >= tick && r.firstTick <= tick + 4u)
		{
			const float d = dist2(r);
			if (d < bestShot && d < 80.0f * 80.0f) { bestShot = d; projectile = entry.first; }
		}
		else if (searchStream && r.templateID == streamType)
		{
			bool taken = false;
			for (const auto& other : m_streams) taken = taken || other.second.id == entry.first;
			const float d = dist2(r);
			if (!taken && d < bestStream) { bestStream = d; found = entry.first; }
		}
	}
	if (searchStream) stream.id = found;
	const Object* obj = stream.id ? TheGameLogic->findObjectByID(static_cast<ObjectID>(stream.id)) : nullptr;
	if (!obj || !projectile) return;
	static const NameKeyType key = NAMEKEY("ProjectileStreamUpdate");
	if (auto* update = static_cast<ProjectileStreamUpdate*>(obj->findUpdateModule(key)))
	{
		const float dx = target.x - stream.x, dy = target.y - stream.y;
		update->mirrorProjectile(static_cast<ObjectID>(shooter), static_cast<ObjectID>(projectile), stream.lastShot != 0u && dx * dx + dy * dy < 30.0f * 30.0f);
	}
	stream.lastShot = projectile;
	stream.x = target.x;
	stream.y = target.y;
}

// TheSuperHackers @bugfix QA 2026-12-30 The picture runs about four ticks behind the snapshots. Missiles and shells were made and
// removed with the snapshot: they hung at the barrel before the shot and were gone up to 80 feet short of the explosion.
void ClientSnapshotApplier::updateFlights()
{
	bool removed = false;
	for (size_t i = 0; i < m_flights.size(); )
	{
		const auto it = m_proxies.find(m_flights[i]);
		if (it != m_proxies.end() && it->second.waiting && m_renderFrame >= it->second.firstTick)
		{
			ProxyRecord& rec = it->second;
			rec.waiting = false;
			const Object* obj = TheGameLogic->findObjectByID(static_cast<ObjectID>(it->first));
			if (Drawable* draw = obj ? obj->getDrawable() : nullptr)
				draw->setDrawableHidden((rec.shownLook.hidden || rec.hiddenByContainer) ? TRUE : FALSE);
		}
		const bool over = it != m_proxies.end() && it->second.landed &&
			(!it->second.track.count || m_renderFrame >= it->second.track.samples[it->second.track.count - 1].frame + 1.0);
		if (over) { removeProxy(it, it->second.landedTick); removed = true; }
		if (over || it == m_proxies.end() || (!it->second.waiting && !it->second.landed))
		{
			m_flights[i] = m_flights.back();
			m_flights.pop_back();
		}
		else ++i;
	}
	if (removed) TheGameLogic->processDestroyList();
}

void ClientSnapshotApplier::applyObjects(const std::vector<NetObjectState>& objs, uint32_t tick, int viewer, bool onlyFlights)
{
	std::unordered_set<uint32_t> seenIds;
	m_applyTick = tick;
	seenIds.reserve(objs.size() * 2u + 16u);
	bool ownedUiDirty = false;
	std::vector<Object*> newBuildings;

	for (const NetObjectState& state : objs)
	{
		if (onlyFlights)
		{
			const ThingTemplate* type = TheThingFactory ? TheThingFactory->findByTemplateID(state.templateID) : nullptr;
			if (!type || !type->isKindOf(KINDOF_PROJECTILE) || state.isGhost || state.containedBy != 0u) continue;
		}
		Net::traceStep("apply",state.objectID,state.templateID);
		seenIds.insert(state.objectID);

		auto it = m_proxies.find(state.objectID);
		Object* obj = TheGameLogic->findObjectByID(static_cast<ObjectID>(state.objectID));

		// Never apply state to an instance whose onDestroy callbacks already ran.
		if (it != m_proxies.end() && (it->second.templateID != state.templateID || (obj && obj->isDestroyed())))
		{
			if (it->second.ownerPlayerIndex == viewer)
				ownedUiDirty = true;
			if (!it->second.isGhost && !it->second.hiddenByContainer)
				m_recentOrigins.remember(it->first,tick,it->second.track);
			if (obj && !obj->isDestroyed())
			{
				if (it->second.visionSpiedPlayer >= 0)
				{
					obj->setVisionSpied(FALSE, it->second.visionSpiedPlayer);
					it->second.visionSpiedPlayer = -1;
				}
				if (TheInGameUI && it->second.idleWorkerPlayer >= 0)
					TheInGameUI->removeIdleWorker(obj, it->second.idleWorkerPlayer);
				TheGameLogic->destroyObject(obj);
			}
			m_proxies.erase(it);
			it = m_proxies.end();
			obj = nullptr;
		}

		if (it == m_proxies.end() || !obj)
		{
			obj = createProxy(state);
			if (!obj)
				continue;
			ProxyRecord rec;
			rec.objectID = state.objectID;
			rec.templateID = state.templateID;
			rec.ownerPlayerIndex = state.ownerPlayerIndex;
			rec.isGhost = state.isGhost;
			applyObjectState(obj, rec, state, true, viewer);
			m_proxies[state.objectID] = rec;
			if (!state.isGhost && state.ownerPlayerIndex == viewer)
				ownedUiDirty = true;
			// TheSuperHackers @bugfix QA 2027-01-01 Buildings block the ground around them. Without them the placement preview was
			// green in narrow gaps between buildings, which the server then refused. Added below in the order they were built.
			if (obj->isKindOf(KINDOF_STRUCTURE))
				newBuildings.push_back(obj);
		}
		else
		{
			ProxyRecord& rec = it->second;
			const bool wasOwned = (rec.ownerPlayerIndex == viewer);
			const bool nowOwned = (state.ownerPlayerIndex == viewer);
			const bool wasGhost = rec.isGhost;
			const bool wasUnderConst = obj->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) != FALSE;
			const bool nowUnderConst = (state.statusBits & (1ull << OBJECT_STATUS_UNDER_CONSTRUCTION)) != 0ull;
			if ((wasOwned != nowOwned) || (nowOwned && (wasUnderConst != nowUnderConst || wasGhost != state.isGhost)))
				ownedUiDirty = true;
			if (state.isGhost)
			{
				// TheSuperHackers @feature S5-02 Ghost structure: preserve recent origin on live->ghost
				// transition, then freeze at last seen state.
				if (!rec.isGhost && !rec.hiddenByContainer)
					m_recentOrigins.remember(state.objectID, tick, rec.track);
				if (rec.visionSpiedPlayer >= 0)
				{
					obj->setVisionSpied(FALSE, rec.visionSpiedPlayer);
					rec.visionSpiedPlayer = -1;
				}
				for (auto m = obj->getBehaviorModules(); m && *m; ++m)
				{
					if (SpecialPowerUpdateInterface* spu = (*m)->getSpecialPowerUpdateInterface())
						spu->mirrorOverridableActive(false);
				}
				rec.isGhost = true;
			}
			else
			{
				if (!rec.isGhost && !rec.hiddenByContainer && rec.containedBy == 0u && state.containedBy != 0u)
					m_recentOrigins.remember(state.objectID, tick, rec.track);
				rec.isGhost = false;
				applyObjectState(obj, rec, state, false, viewer);
			}
		}
		for (auto m=obj->getBehaviorModules(); m && *m; ++m) {
			auto* sp=(*m)->getSpecialPower();
			if (!sp || !sp->getSpecialPowerTemplate()) continue;
			const auto id=sp->getSpecialPowerTemplate()->getID();
			const auto itTimer=std::find_if(state.timers.begin(),state.timers.end(),[id](const PowerTimer& t){return t.id==id;});
			if (state.isGhost || itTimer==state.timers.end()) sp->mirrorCooldown(false,0,0);
			else sp->mirrorCooldown(true,itTimer->deadlineAt(tick),itTimer->progress);
		}
		// TheSuperHackers @feature QA 2026-12-19 Supply Drop Zone countdown: the client OCLUpdate never runs, so its
		// frames stayed at 0 and "next drop" showed millions of minutes. Mirror the server frames.
		{
			static const NameKeyType key_OCLUpdate = NAMEKEY("OCLUpdate");
			auto findTimer = [&state](uint32_t id) { return std::find_if(state.timers.begin(), state.timers.end(), [id](const PowerTimer& t){ return t.id==id; }); };
			const auto itNext = findTimer(OCL_TIMER_NEXT_ID), itStart = findTimer(OCL_TIMER_START_ID);
			if (!state.isGhost && itNext != state.timers.end() && itStart != state.timers.end())
				if (auto* ocl = static_cast<OCLUpdate*>(obj->findUpdateModule(key_OCLUpdate)))
					ocl->mirrorTimer(itNext->readyFrame, itStart->readyFrame);
		}
		if (auto* exit=obj->getObjectExitInterface()) {
			Coord3D p;
			p.x=dequantizePosXY(state.rally.x); p.y=dequantizePosXY(state.rally.y); p.z=dequantizePosZ(state.rally.z);
			const bool visible=state.rally.set && !state.isGhost && state.ownerPlayerIndex==viewer;
			if (exit->mirrorRally(visible ? &p : nullptr) && TheControlBar && obj->getDrawable() && obj->getDrawable()->isSelected())
				TheControlBar->markUIDirty();
		}
		// TheSuperHackers @bugfix QA 2027-01-01 Riders that stay in sight (add-on armor and turrets of tanks, soldiers and crates on
		// parachutes) need their model state and smooth turret too: the second turret of the ECM tank never got its firing state.
		if (!state.isGhost && !m_proxies.at(state.objectID).hiddenByContainer)
		{
			float pitch, roll;
			state.look.angles(pitch, roll);
			m_proxies.at(state.objectID).track.push(tick,
				{dequantizePosXY(state.posX), dequantizePosXY(state.posY), dequantizePosZ(state.posZ),
				 dequantizeAngle(state.orientation), pitch, roll}, false, state.modelCondLo, state.modelCondHi, state.motion, state.artPose, state.constructionPercent,
				!m_proxies.at(state.objectID).flies);
		}
		else
		{
			ProxyRecord& rec = m_proxies.at(state.objectID);
			rec.track.count = 0;
			rec.flashes = FlashPulses{};
			rec.hasDisplayedSample = false;
		}
	}

	if (onlyFlights) return;

	std::sort(newBuildings.begin(), newBuildings.end(), [](const Object* a, const Object* b) { return a->getID() < b->getID(); });
	for (Object* building : newBuildings)
		if (!building->isDestroyed()) TheAI->pathfinder()->addObjectToPathfindMap(building);

	// Remove proxies that are no longer in the snapshot (no death FX/OCL side effects).
	for (auto it = m_proxies.begin(); it != m_proxies.end(); )
	{
		if (seenIds.find(it->first) == seenIds.end())
		{
			if (it->second.ownerPlayerIndex == viewer)
				ownedUiDirty = true;
			ProxyRecord& rec = it->second;
			const auto next = std::next(it);
			if (rec.flies && !rec.isGhost && !rec.hiddenByContainer && rec.track.count && m_renderFrame >= 0 &&
				m_renderFrame < rec.track.samples[rec.track.count - 1].frame + 1.0)
			{
				if (!rec.landed)
				{
					rec.landed = true;
					rec.landedTick = tick;
					if (std::find(m_flights.begin(), m_flights.end(), it->first) == m_flights.end()) m_flights.push_back(it->first);
				}
			}
			else
				removeProxy(it, tick);
			it = next;
		}
		else
		{
			++it;
		}
	}

	// Riding add-ons of every owner, for the Overlord-style draw modules (W3DOverlord*Draw / W3DDependencyModelDraw).
	m_riders.clear();
	for (const auto& s : objs)
	{
		if (!s.containedBy || s.containedBy == s.objectID || s.isGhost || !m_proxies.count(s.containedBy)) continue;
		const Object* o = TheGameLogic ? TheGameLogic->findObjectByID(static_cast<ObjectID>(s.objectID)) : nullptr;
		if (o && !o->isDestroyed() && o->isKindOf(KINDOF_PORTABLE_STRUCTURE))
			m_riders[s.containedBy] = s.objectID;
	}

	// Build only after all proxies exist. Never run simulation containment on mirrors.
	decltype(m_passengers) next;
	std::vector<uint32_t> ownedTunnels;
	std::vector<uint32_t> tunnelPassengers;
	auto isOwnedLiveTunnel = [&](uint32_t id) -> bool {
		const auto it = m_proxies.find(id);
		if (it == m_proxies.end() || it->second.isGhost || it->second.ownerPlayerIndex != viewer)
			return false;
		const Object* obj = TheGameLogic ? TheGameLogic->findObjectByID(static_cast<ObjectID>(id)) : nullptr;
		return obj && !obj->isDestroyed() && obj->getContain() && obj->getContain()->isTunnelContain();
	};
	for (const auto& kv : m_proxies)
	{
		if (isOwnedLiveTunnel(kv.first))
			ownedTunnels.push_back(kv.first);
	}
	for (const auto& s : objs) {
		if (!s.containedBy || s.containedBy == s.objectID || s.isGhost || s.ownerPlayerIndex != viewer) continue;
		const auto parent = m_proxies.find(s.containedBy);
		if (parent == m_proxies.end() || parent->second.isGhost || !m_proxies.count(s.objectID)) continue;
		// Portable structures (Overlord/Helix gatling, bunker, speaker tower) are upgrades, not ejectable passengers.
		const Object* passengerObj = TheGameLogic ? TheGameLogic->findObjectByID(static_cast<ObjectID>(s.objectID)) : nullptr;
		if (passengerObj && passengerObj->isKindOf(KINDOF_PORTABLE_STRUCTURE)) continue;
		if (isOwnedLiveTunnel(s.containedBy))
			tunnelPassengers.push_back(s.objectID);
		else
			next[s.containedBy].push_back(s.objectID);
	}
	if (!tunnelPassengers.empty())
	{
		std::sort(tunnelPassengers.begin(), tunnelPassengers.end());
		for (uint32_t tid : ownedTunnels)
			next[tid] = tunnelPassengers;
	}
	for (auto& group : next) std::sort(group.second.begin(), group.second.end());
	if (next != m_passengers) {
		m_passengers.swap(next);
		if (TheControlBar) TheControlBar->markUIDirty(); // includes same-count replacements
	}
	else if (ownedUiDirty && TheControlBar)
	{
		TheControlBar->markUIDirty();
	}

	Net::traceStep("presentation");
	updatePresentationStates();
	updateWindowGuns();
}

#include "ProxyLifecycleRegression.inl"

void ClientSnapshotApplier::ensureCameraOnOwnBase(const NetClient& client)
{
	if (!TheGameLogic || !TheTacticalView)
		return;

	const uint8_t localPlayerIdx = client.realPlayerIndex();
	const Object* best = nullptr;
	for (const auto& kv : m_proxies)
	{
		if (kv.second.ownerPlayerIndex != localPlayerIdx)
			continue;
		const Object* obj = TheGameLogic->findObjectByID(static_cast<ObjectID>(kv.first));
		if (!obj || !obj->getPosition())
			continue;
		if (obj->isKindOf(KINDOF_COMMANDCENTER))
		{
			best = obj;
			break;
		}
		if (!best)
			best = obj;
	}

	if (!best)
		return;

	Coord3D pos = *best->getPosition();
	TheTacticalView->lookAt(&pos);
	// TheSuperHackers @bugfix QA 2026-12-19 Same sequence as GameLogic::startNewGame: without the defaults
	// the net client kept a close-up height instead of the original (max) starting zoom.
	TheTacticalView->initHeightForMap();
	TheTacticalView->setAngleToDefault();
	TheTacticalView->setPitchToDefault();
	TheTacticalView->setZoomToDefault();
	m_cameraPositioned = true;

	std::printf("[ClientApplier] Camera positioned on own object id=%u %s @(%.1f,%.1f,%.1f)\n",
		static_cast<unsigned>(best->getID()),
		best->getTemplate() ? best->getTemplate()->getName().str() : "?",
		static_cast<float>(pos.x), static_cast<float>(pos.y), static_cast<float>(pos.z));
	std::fflush(stdout);
}

void ClientSnapshotApplier::logPeriodicStats(const NetClient& client, uint32_t serverFrame) const
{
	const uint8_t localPlayerIdx = client.realPlayerIndex();
	size_t ownProxies = 0;
	size_t ghosts = 0;
	std::vector<const Object*> ownSample;
	ownSample.reserve(3);

	for (const NetObjectState& s : client.worldObjects())
	{
		auto it = m_proxies.find(s.objectID);
		if (it == m_proxies.end())
			continue;
		if (it->second.isGhost)
			++ghosts;
		if (it->second.ownerPlayerIndex == localPlayerIdx)
		{
			++ownProxies;
			if (ownSample.size() < 3u && TheGameLogic)
			{
				if (const Object* obj = TheGameLogic->findObjectByID(static_cast<ObjectID>(s.objectID)))
					ownSample.push_back(obj);
			}
		}
	}

	// Check shroud status at first own object as a quick sanity metric.
	int ownCellClear = -1;
	if (!ownSample.empty() && ThePartitionManager && ThePlayerList && ThePlayerList->getLocalPlayer())
	{
		const Coord3D* p = ownSample[0]->getPosition();
		if (p)
		{
			const CellShroudStatus cs = ThePartitionManager->getShroudStatusForPlayer(
				ThePlayerList->getLocalPlayer()->getPlayerIndex(), p);
			ownCellClear = (cs == CELLSHROUD_CLEAR) ? 1 : 0;
		}
	}

	std::printf("[ClientApplier] Frame %u: proxies=%u (logicObjs=%u) own=%u ghosts=%u ownCellClear=%d ownSample:",
		static_cast<unsigned>(serverFrame),
		static_cast<unsigned>(m_proxies.size()),
		TheGameLogic ? static_cast<unsigned>(TheGameLogic->getObjectCount()) : 0u,
		static_cast<unsigned>(ownProxies),
		static_cast<unsigned>(ghosts),
		ownCellClear);
	for (const Object* obj : ownSample)
	{
		const Coord3D* p = obj->getPosition();
		std::printf(" [id=%u %s @(%.1f,%.1f,%.1f)]",
			static_cast<unsigned>(obj->getID()),
			obj->getTemplate() ? obj->getTemplate()->getName().str() : "?",
			p ? static_cast<float>(p->x) : 0.0f,
			p ? static_cast<float>(p->y) : 0.0f,
			p ? static_cast<float>(p->z) : 0.0f);
	}
	if (ownSample.empty())
		std::printf(" (none)");
	std::printf("\n");

	// TheSuperHackers @debug CTO 12/12/2026 Render-path diagnostics for the net client black-screen bug.
	{
		size_t withDrawable = 0;
		for (const auto& kv : m_proxies)
		{
			if (const Object* o = TheGameLogic->findObjectByID(static_cast<ObjectID>(kv.first)))
				if (o->getDrawable())
					++withDrawable;
		}
		Coord3D viewPos;
		viewPos.zero();
		if (TheTacticalView)
			viewPos = TheTacticalView->getPosition();
		std::printf("[ClientApplier] Render diag: loadScreenRender=%d gameMode=%d drawables=%u/%u view=(%.1f,%.1f,%.1f) viewWH=%ux%u zoom=%.2f display=%ux%u inGameUI=%d shellScreens=%d\n",
			TheGlobalData ? (int)TheGlobalData->m_loadScreenRender : -1,
			TheGameLogic ? (int)TheGameLogic->getGameMode() : -1,
			static_cast<unsigned>(withDrawable),
			static_cast<unsigned>(m_proxies.size()),
			static_cast<float>(viewPos.x), static_cast<float>(viewPos.y), static_cast<float>(viewPos.z),
			TheTacticalView ? static_cast<unsigned>(TheTacticalView->getWidth()) : 0u,
			TheTacticalView ? static_cast<unsigned>(TheTacticalView->getHeight()) : 0u,
			TheTacticalView ? static_cast<float>(TheTacticalView->getZoom()) : 0.0f,
			TheDisplay ? static_cast<unsigned>(TheDisplay->getWidth()) : 0u,
			TheDisplay ? static_cast<unsigned>(TheDisplay->getHeight()) : 0u,
			TheInGameUI ? 1 : 0,
			TheShell ? (int)TheShell->getScreenCount() : -1);
		if (TheTacticalView && TheGlobalData)
			std::printf("[ClientApplier] Camera diag: heightAboveGround=%.1f current=%.1f maxCameraHeight=%.1f minCameraHeight=%.1f pitch=%.1f userControlled=%d\n",
				static_cast<float>(TheTacticalView->getHeightAboveGround()),
				static_cast<float>(TheTacticalView->getCurrentHeightAboveGround()),
				static_cast<float>(TheGlobalData->m_maxCameraHeight),
				static_cast<float>(TheGlobalData->m_minCameraHeight),
				static_cast<float>(TheGlobalData->m_cameraPitch),
				(int)TheTacticalView->isUserControlled());
		std::printf("[ClientApplier] Pacing diag: paused=%d timeFrozen=%d gameHalted=%d logicFps=%d\n",
			TheGameLogic ? (int)TheGameLogic->isGamePaused() : -1,
			TheFramePacer ? (int)TheFramePacer->isTimeFrozen() : -1,
			TheFramePacer ? (int)TheFramePacer->isGameHalted() : -1,
			TheFramePacer ? (int)TheFramePacer->getActualLogicTimeScaleFps() : -1);
	}
	std::fflush(stdout);
}

} // namespace Net
