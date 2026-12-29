// TheSuperHackers @feature QA 2026-12-29 Unit logic inventory (test builds only, included by TestApi.cpp, driven by
// scripts/unit-inventory). One text line per object with everything that upgrades, orders and passengers change, so the
// original game, our server and our client can be compared field by field.

template <class Flags>
void logicBits(std::string& out, const Flags& f)
{
	for (Int i = 0; i < Flags::NumBits; ++i)
		if (f.test(i)) { if (!out.empty() && out.back() != '=') out += ','; out += Flags::getNameFromSingleBit(i); }
}

// The add-on on top (Overlord turret, bunker) as the game shows it: natively from the contain module, on a client from the mirror.
const Object* logicRider(const Object* o)
{
	if (TheGlobalData->m_connectAddr.isNotEmpty()) return ClientSnapshotApplier::instance().displayRiderOf(o);
	return o->getContain() ? o->getContain()->friend_getRider() : nullptr;
}
// Bikes and the tank bunker: the rider is an ordinary passenger, so a client knows it as one.
const Object* logicRiderOrDriver(Object* o)
{
	const Object* rider = logicRider(o);
	if (!rider && o->getContain() && o->getContain()->isRiderChangeContain())
		PassengerView::read(o, [](Object* p, void* d) { *static_cast<const Object**>(d) = p; }, &rider);
	return rider;
}

void logicWeapon(std::string& out, const Object* o, int slot)
{
	const Weapon* w = o->getWeaponInWeaponSlot(static_cast<WeaponSlotType>(slot));
	if (!w) { out += '-'; return; }
	char buf[128];
	std::snprintf(buf, sizeof buf, ":r%.0f:c%u/%d", w->getAttackRange(o), w->getRemainingAmmo(), w->getClipSize());
	out += w->getName().str(); out += buf;
}

std::string logicLine(Object* o)
{
	std::string s;
	char buf[160];
	BodyModuleInterface* body = o->getBodyModule();
	std::snprintf(buf, sizeof buf, "id=%u\tt=%s\town=%d\thp=%.0f/%.0f\tvet=%d\tdmg=%s", unsigned(o->getID()), o->getTemplate()->getName().str(),
		o->getControllingPlayer() ? int(o->getControllingPlayer()->getPlayerIndex()) : -1, body ? body->getHealth() : 0.f, body ? body->getMaxHealth() : 0.f,
		int(o->getVeterancyLevel()), body ? damageStateName(body->getDamageState()) : "-");
	s += buf;
	s += "\tcs="; s += o->getCommandSetString().str();
	s += "\tup=";
	bool first = true;
	for (UpgradeTemplate* u = TheUpgradeCenter->firstUpgradeTemplate(); u; u = u->friend_getNext())
		if (u->getUpgradeType() == UPGRADE_TYPE_OBJECT && o->hasUpgrade(u)) { if (!first) s += ','; first = false; s += u->getUpgradeName().str(); }
	s += "\tex=";
	for (BehaviorModule** m = o->getBehaviorModules(); *m; ++m)
		if (UpgradeModuleInterface* u = (*m)->getUpgrade()) s += (TheGlobalData->m_connectAddr.isNotEmpty() ? u->isExecutedOnServer() : u->isAlreadyUpgraded()) ? '1' : '0';
	s += "\tst="; std::string bits; logicBits(bits, o->getStatusBits()); s += bits;
	s += "\tdis="; bits.clear(); logicBits(bits, o->getDisabledFlags()); s += bits;
	s += "\tws="; bits.clear(); logicBits(bits, o->getWeaponSetFlags()); s += bits;
	for (int i = 0; i < WEAPONSLOT_COUNT; ++i) { std::snprintf(buf, sizeof buf, "\tw%d=", i); s += buf; logicWeapon(s, o, i); }
	s += "\tcur="; const Weapon* cur = o->getCurrentWeapon(); s += cur ? cur->getName().str() : "-";
	s += "\tar=";
	bits.clear();
	if (body) for (Int i = 0; i < ARMORSET_COUNT; ++i)
		if (body->testArmorSetFlag(static_cast<ArmorSetType>(i))) { if (!bits.empty()) bits += ','; bits += ArmorSetFlags::getNameFromSingleBit(i); }
	s += bits;
	s += "\tlo=";
	if (const AIUpdateInterface* ai = o->getAIUpdateInterface())
		if (const Locomotor* l = ai->getCurLocomotor()) { std::snprintf(buf, sizeof buf, "%s:%.1f", l->getTemplateName().str(), l->getMaxSpeedForCondition(BODY_PRISTINE) * 30.f); s += buf; }
	std::snprintf(buf, sizeof buf, "\tvis=%.0f/%.0f", o->getVisionRange(), o->getShroudClearingRange()); s += buf;
	s += "\tq=";
	ProductionUpdateInterface* pu = o->getProductionUpdateInterface();
	first = true;
	for (const ProductionEntry* e = pu ? pu->firstProduction() : nullptr; e; e = pu->nextProduction(e))
	{
		if (!first) s += ','; first = false;
		s += e->getProductionType() == PRODUCTION_UPGRADE ? (e->getProductionUpgrade() ? e->getProductionUpgrade()->getUpgradeName().str() : "?")
			: (e->getProductionObject() ? e->getProductionObject()->getName().str() : "?");
	}
	s += "\tri="; const Object* rider = logicRiderOrDriver(o); s += rider ? rider->getTemplate()->getName().str() : "-";
	s += "\trw="; if (rider) logicWeapon(s, rider, 0); else s += '-';
	std::vector<std::string> names;
	PassengerView::read(o, [](Object* p, void* d) { static_cast<std::vector<std::string>*>(d)->push_back(p->getTemplate()->getName().str()); }, &names);
	std::sort(names.begin(), names.end());
	std::snprintf(buf, sizeof buf, "\tpa=%u/%d:", unsigned(names.size()), o->getContain() ? int(o->getContain()->getContainMax()) : 0); s += buf;
	for (const std::string& n : names) { s += n; s += ','; }
	s += "\tbt=";
	const CommandSet* set = TheControlBar->findCommandSet(o->getCommandSetString());
	first = true;
	for (Int i = 0; set && i < MAX_COMMANDS_PER_SET; ++i)
	{
		const CommandButton* b = set->getCommandButton(i);
		if (!b) continue;
		if (!first) s += ' '; first = false;
		std::snprintf(buf, sizeof buf, "%d:", i + 1); s += buf;
		s += b->getName().str(); s += ':';
		s += availabilityName(static_cast<CommandAvailability>(TestApi::buttonState(b, o)));
	}
	s += "\tmc="; bits.clear(); logicBits(bits, o->getDrawable() ? o->getDrawable()->getModelConditionFlags() : ModelConditionFlags()); s += bits;
	return s;
}

// Whole matches: server, client and the original playing the replay log the same frames, so every unit of a real battle can be compared.
FILE* g_matchLog = nullptr;
uint32_t g_matchEvery = 150, g_matchLast = 0xFFFFFFFFu;

bool matchLogStart(const std::string& path, int every)
{
	if (g_matchLog) std::fclose(g_matchLog);
	g_matchLog = path.empty() ? nullptr : std::fopen(path.c_str(), "wb");
	g_matchEvery = static_cast<uint32_t>(std::max(1, every));
	g_matchLast = 0xFFFFFFFFu;
	return path.empty() || g_matchLog;
}

void matchLogTick()
{
	if (!g_matchLog || !TheGameLogic || !TheGameLogic->isInGame()) return;
	const uint32_t frame = currentLogicFrame();
	if (frame / g_matchEvery == g_matchLast) return;
	g_matchLast = frame / g_matchEvery;
	for (Object* o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->isDestroyed()) continue;
		const Coord3D* p = o->getPosition();
		const Drawable* d = o->getDrawable();
		const BodyModuleInterface* body = o->getBodyModule();
		const UnsignedInt* healed = body && body->getHealth() != body->getMaxHealth() ? body->getLastHealingTimestamp() : nullptr; // as Drawable::drawHealing
		std::fprintf(g_matchLog, "%u\t%s\tpos=%.1f %.1f %.1f %.2f\thid=%d\tbuilt=%.0f\theal=%d\n", frame, logicLine(o).c_str(), p->x, p->y, p->z, o->getOrientation(),
			!d ? -1 : d->isDrawableEffectivelyHidden() ? 1 : 0, o->getConstructionPercent(), healed && frame > 90u && frame - *healed <= 90u ? 1 : 0);
	}
	std::fprintf(g_matchLog, "%u\tend\n", frame);
	std::fflush(g_matchLog);
}

std::string matchHot()
{
	std::ostringstream os;
	os << "[";
	bool first = true;
	for (const Object* o = TheGameLogic ? TheGameLogic->getFirstObject() : nullptr; o; o = o->getNextObject())
	{
		const Drawable* d = o->getDrawable();
		if (!d || o->isDestroyed() || o->isKindOf(KINDOF_PROJECTILE) || d->isDrawableEffectivelyHidden()) continue;
		int score = 0;
		std::string bits;
		logicBits(bits, d->getModelConditionFlags());
		for (const char* hot : { "FIRING", "DYING", "USING_ABILITY", "USING_WEAPON", "SPECIAL_DAMAGED", "RUBBLE", "UNPACKING", "DEPLOY", "PARACHUT", "RAPPEL", "FREEFALL", "SPLATTED", "EXPLODED" })
			if (bits.find(hot) != std::string::npos) score += 3;
		if (o->testStatus(OBJECT_STATUS_IS_ATTACKING)) ++score;
		if (!score) continue;
		os << (first ? "" : ",") << "[" << o->getID() << "," << jsonEscape(o->getTemplate()->getName().str()) << ","
		   << (o->getControllingPlayer() ? int(o->getControllingPlayer()->getPlayerIndex()) : -1) << "," << int(o->getPosition()->x) << "," << int(o->getPosition()->y) << "," << score << "]";
		first = false;
	}
	os << "]";
	return os.str();
}
