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

// TheSuperHackers @feature QA 2026-12-29 v18 NetControl: read from the object on the server, written to the proxy on the client.
// Without it a client did not know what an upgrade had changed (an Overlord with a bunker kept the turret buttons and got no exit
// buttons) nor anything else that game logic decides about an object: reload times, ammunition, disabled, unmanned.

#include "GameNetwork/Net/ControlState.h"

#include "Common/BitFlags.h"
#include "Common/GlobalData.h"
#include "GameClient/ControlBar.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/BodyModule.h"
#include "GameLogic/Module/UpgradeModule.h"
#include "GameLogic/Object.h"
#include "GameLogic/Weapon.h"
#include "GameLogic/WeaponSet.h"

#include <algorithm>
#include <unordered_map>
#include <vector>

namespace Net
{

static_assert(DISABLED_COUNT <= 16, "NetControl::disabled is 16 bits");
static_assert(WEAPONSET_COUNT <= 32, "NetControl::weaponSet is 32 bits");
static_assert(ARMORSET_COUNT <= 8, "NetControl::armorSet is 8 bits");
static_assert(MAX_COMMANDS_PER_SET <= 32, "NetControl button masks are 32 bits");
static_assert(WEAPONSLOT_COUNT == 3, "NetControl::weapons");

namespace
{
constexpr uint32_t ICON_BONUSES = NetControl::ICON_BONUSES;
static_assert(ICON_BONUSES == ((1u << WEAPONBONUSCONDITION_ENTHUSIASTIC) | (1u << WEAPONBONUSCONDITION_SUBLIMINAL)), "NetControl::ICON_BONUSES");

struct SetInfo
{
	std::vector<std::pair<int, const CommandButton*>> logic; // buttons whose state depends on what the object is doing
	unsigned weaponSlots = 0;                                // weapons whose reload a button shows
};

// The command sets are loaded once per process.
const SetInfo& infoOf(const AsciiString& name)
{
	static std::unordered_map<std::string, SetInfo> cache;
	const auto it = cache.find(name.str());
	if (it != cache.end()) return it->second;
	SetInfo info;
	if (const CommandSet* set = name.isNotEmpty() ? TheControlBar->findCommandSet(name) : nullptr)
	{
		for (int i = 0; i < MAX_COMMANDS_PER_SET; ++i)
		{
			const CommandButton* b = set->getCommandButton(i);
			if (!b) continue;
			if (ControlBar::dependsOnObjectLogic(b)) info.logic.emplace_back(i, b);
			if (b->getCommandType() == GUI_COMMAND_FIRE_WEAPON) info.weaponSlots |= 1u << b->getWeaponSlot();
		}
	}
	return cache.emplace(name.str(), std::move(info)).first->second;
}
} // namespace

void readControlState(const Object* cobj, bool forOwner, NetControl& c)
{
	c = NetControl();
	Object* obj = const_cast<Object*>(cobj); // the module getters are not const
	const DisabledMaskType disabled = obj->getDisabledFlags();
	for (int i = 0; i < DISABLED_COUNT; ++i) if (disabled.test(i)) c.disabled |= static_cast<uint16_t>(1u << i);
	c.weaponSet = obj->getWeaponSetFlags().toUnsignedInt();
	AIUpdateInterface* ai = obj->getAIUpdateInterface();
	if (ai && ai->getCurLocomotor())
	{
		c.locoSet = static_cast<uint8_t>(std::max(0, static_cast<int>(ai->getCurLocomotorSetType())));
		c.loco = static_cast<uint8_t>(std::max(0, std::min(15, ai->getLocomotorSet().indexOf(ai->getCurLocomotor()))));
	}
	c.weaponBonus = static_cast<uint32_t>(obj->getWeaponBonusCondition());
	if (!forOwner)
	{
		c.weaponBonus &= ICON_BONUSES;
		return;
	}

	c.commandSet = obj->getCommandSetOverride().str();
	if (c.commandSet.size() > MAX_CONTROL_NAME_BYTES) c.commandSet.clear();
	size_t n = 0;
	for (BehaviorModule** m = obj->getBehaviorModules(); *m; ++m)
	{
		const UpgradeModuleInterface* u = (*m)->getUpgrade();
		if (!u) continue;
		if (u->isAlreadyUpgraded() && n / 8 < MAX_CONTROL_EXECUTED_BYTES)
		{
			if (c.executed.size() <= n / 8) c.executed.resize(n / 8 + 1, '\0');
			c.executed[n / 8] = static_cast<char>(c.executed[n / 8] | (1 << (n % 8)));
		}
		++n;
	}
	if (BodyModuleInterface* body = obj->getBodyModule())
		for (int i = 0; i < ARMORSET_COUNT; ++i)
			if (body->testArmorSetFlag(static_cast<ArmorSetType>(i))) c.armorSet |= static_cast<uint8_t>(1u << i);
	c.script = obj->getScriptStatus();

	const SetInfo& info = infoOf(obj->getCommandSetString());
	for (const auto& entry : info.logic)
	{
		const ObjectLogicButton state = ControlBar::getObjectLogicButton(entry.second, obj);
		if (state == OBJECT_LOGIC_BLOCKS) c.blocked |= 1u << entry.first;
		else if (state == OBJECT_LOGIC_ACTIVE) c.active |= 1u << entry.first;
	}

	if (const Weapon* cur = obj->getCurrentWeapon()) c.curWeapon = static_cast<uint8_t>(cur->getWeaponSlot());
	const UnsignedInt now = TheGameLogic->getFrame();
	for (int i = 0; i < WEAPONSLOT_COUNT; ++i)
	{
		const Weapon* w = obj->getWeaponInWeaponSlot(static_cast<WeaponSlotType>(i));
		if (!w || !((info.weaponSlots & (1u << i)) || w->isShowsAmmoPips())) continue;
		NetWeapon& out = c.weapons[i];
		out.sent = true;
		out.status = static_cast<uint8_t>(w->getStatus());
		out.ammo = w->getClipSize() > 0 ? static_cast<uint16_t>(std::min(0xFFFEu, static_cast<unsigned>(w->getRemainingAmmo()))) : 0xFFFFu;
		if (w->getStatus() == PRE_ATTACK) out.readyFrame = w->getPreAttackFinishedFrame();
		else if (w->getPossibleNextShotFrame() > now)
		{
			out.readyFrame = w->getPossibleNextShotFrame();
			out.startFrame = std::min<uint32_t>(w->getLastReloadStartedFrame(), out.readyFrame);
		}
	}
}

bool showControlState(Object* obj, const NetControl& c, const NetControl* old, bool own)
{
	bool redraw = false; // the command bar has to be filled again, not only refreshed
	if (!old || old->disabled != c.disabled)
	{
		// UNDERPOWERED follows the mirrored power grid.
		DisabledMaskType mask;
		for (int i = 0; i < DISABLED_COUNT; ++i)
			if (i == DISABLED_UNDERPOWERED ? obj->isDisabledByType(DISABLED_UNDERPOWERED) : (c.disabled & (1u << i)) != 0) mask.set(i);
		obj->setPresentationDisabled(mask);
		redraw = true;
	}
	if (obj->getWeaponSetFlags().toUnsignedInt() != c.weaponSet)
	{
		WeaponSetFlags flags;
		for (int i = 0; i < WEAPONSET_COUNT; ++i) if (c.weaponSet & (1u << i)) flags.set(i);
		obj->setPresentationWeaponSet(flags);
		redraw = true;
	}
	if (AIUpdateInterface* ai = obj->getAIUpdateInterface())
		ai->setPresentationLocomotor(static_cast<LocomotorSetType>(c.locoSet), c.loco);
	obj->setPresentationWeaponBonus(static_cast<WeaponBonusConditionFlags>(own ? c.weaponBonus :
		((static_cast<uint32_t>(obj->getWeaponBonusCondition()) & ~ICON_BONUSES) | (c.weaponBonus & ICON_BONUSES))));
	if (!own && (!old || old->samePrivate(c))) return redraw; // losing the object clears what only its owner knows

	const AsciiString set(c.commandSet.c_str());
	if (obj->getCommandSetOverride() != set)
	{
		obj->setCommandSetStringOverride(set);
		redraw = true;
	}
	if (!old || old->executed != c.executed)
	{
		size_t n = 0;
		for (BehaviorModule** m = obj->getBehaviorModules(); *m; ++m)
		{
			UpgradeModuleInterface* u = (*m)->getUpgrade();
			if (!u) continue;
			u->setExecutedOnServer(n / 8 < c.executed.size() && (static_cast<unsigned char>(c.executed[n / 8]) >> (n % 8) & 1));
			++n;
		}
		redraw = true;
	}
	if (BodyModuleInterface* body = obj->getBodyModule())
		for (int i = 0; i < ARMORSET_COUNT; ++i)
		{
			const ArmorSetType type = static_cast<ArmorSetType>(i);
			const bool want = (c.armorSet & (1u << i)) != 0;
			if (want == (body->testArmorSetFlag(type) != FALSE)) continue;
			if (want) body->setArmorSetFlag(type); else body->clearArmorSetFlag(type);
		}
	obj->setPresentationScriptStatus(c.script);
	obj->setPresentationCurrentWeapon(static_cast<WeaponSlotType>(c.curWeapon));
	for (int i = 0; i < WEAPONSLOT_COUNT; ++i)
	{
		const NetWeapon& in = c.weapons[i];
		if (!in.sent || (old && old->weapons[i] == in && old->weaponSet == c.weaponSet)) continue;
		if (Weapon* w = obj->getWeaponInWeaponSlot(static_cast<WeaponSlotType>(i)))
			w->setPresentationState(static_cast<WeaponStatus>(in.status), in.ammo == 0xFFFFu ? -1 : static_cast<Int>(in.ammo), in.readyFrame, in.startFrame);
	}
	return redraw;
}

// getObjectLogicButton only looks at buttons for jets, and all jets need the same places.
bool controlParkingFull(const Object* obj, const NetControl& c)
{
	if (c.blocked == 0u) return false;
	const CommandSet* set = TheControlBar->findCommandSet(obj->getCommandSetString());
	for (int i = 0; set && i < MAX_COMMANDS_PER_SET; ++i)
	{
		const CommandButton* b = (c.blocked & (1u << i)) ? set->getCommandButton(i) : nullptr;
		if (b && b->getCommandType() == GUI_COMMAND_UNIT_BUILD) return true;
	}
	return false;
}

int controlButtonState(const Object* obj, const NetControl& c, const CommandButton* button)
{
	if ((c.blocked | c.active) == 0u) return 0;
	const CommandSet* set = TheControlBar->findCommandSet(obj->getCommandSetString());
	auto stateOf = [&c](int i) { return (c.blocked & (1u << i)) ? 1 : (c.active & (1u << i)) ? 2 : 0; };
	int samePower = -1;
	for (int i = 0; set && i < MAX_COMMANDS_PER_SET; ++i)
	{
		const CommandButton* b = set->getCommandButton(i);
		if (!b) continue;
		if (b == button) return stateOf(i);
		// The same power on the shortcut bar is another button. Planting and setting off a charge, or the battle plans, are one
		// power told apart by the options.
		const UnsignedInt which = OPTION_ONE | OPTION_TWO | OPTION_THREE | CONTEXTMODE_COMMAND;
		if (samePower < 0 && b->getSpecialPowerTemplate() && b->getSpecialPowerTemplate() == button->getSpecialPowerTemplate() &&
			(b->getOptions() & which) == (button->getOptions() & which)) samePower = i;
	}
	return samePower < 0 ? 0 : stateOf(samePower);
}

} // namespace Net
