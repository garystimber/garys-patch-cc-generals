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

#include "GameNetwork/Net/TestApi.h"

#if defined(RTS_HAS_NETCODE) && defined(RTS_TEST_API)

#ifndef INVALID_SOCKET
#include <winsock2.h>
#endif

#include "Common/DisabledTypes.h"
#include "Common/Energy.h"
#include "Common/FramePacer.h"
#include "Common/GameEngine.h"
#include "Common/GlobalData.h"
#include "Common/KindOf.h"
#include "Common/MessageStream.h"
#include "Common/Money.h"
#include "Common/NameKeyGenerator.h"
#include "Common/ObjectStatusTypes.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/ThingTemplate.h"
#include "Common/Upgrade.h"
#include "GameClient/ControlBar.h"
#include "GameClient/Display.h"
#include "GameClient/Drawable.h"
#include "GameClient/GadgetPushButton.h"
#include "GameClient/GameClient.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/InGameUI.h"
#include "GameClient/TerrainVisual.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/Keyboard.h"
#include "GameClient/Mouse.h"
#include "GameClient/Shell.h"
#include "GameClient/View.h"
#include "Common/ActionManager.h"
#include "Common/GameUtility.h"
#include "Common/Recorder.h"
#include "GameLogic/ExperienceTracker.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Module/BodyModule.h"
#include "GameLogic/Module/ContainModule.h"
#include "GameLogic/Module/CommandSetUpgrade.h"
#include "GameLogic/Module/UpgradeModule.h"
#include "GameLogic/Locomotor.h"
#include "../../../../../../Core/GameEngine/Source/GameClient/GUI/ControlBar/PassengerView.h"
#include "GameLogic/Module/ProductionUpdate.h"
#include "GameLogic/Module/UpdateModule.h"
#include "GameLogic/Object.h"
#include "Common/Science.h"
#include "Common/SpecialPower.h"
#include "Common/Team.h"
#include "Common/ThingFactory.h"
#include "GameLogic/AI.h"
#include "GameLogic/AIPathfind.h"
#include "GameLogic/TerrainLogic.h"
#include "GameLogic/Weapon.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/SpecialPowerModule.h"
#include "GameNetwork/Net/ClientSnapshotApplier.h"
#include "GameNetwork/Net/NetClient.h"
#include "Common/CRCDebug.h"
#include "Common/BuildAssistant.h"
#include "GameLogic/Module/CreateModule.h"
#include "GameLogic/Module/ProductionUpdate.h"
#include "GameClient/ControlBar.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

// Defined in Win32Mouse.cpp (keeps GameEngineDevice headers out of z_gameengine).
extern bool testApiInjectWin32MouseEvent(unsigned int msg, unsigned int wParam, long lParam, unsigned long time);
extern Bool Net_QaAnimInfo(const Drawable* draw, Int part, const char*& anim, Real& frame, Int& total, Int& mode); // W3DModelDraw.cpp
extern void Net_QaHidden(const Drawable* draw, std::string& out);

namespace Net
{

// Sentinel checked by scripts/make-friend-package.ps1 to guarantee RTS_TEST_API is never shipped.
static const char* const kTestApiBuildMarker = "ZH_TEST_API_BUILD_ENABLED";

// Every particle system ("P:"), laser beam ("L:") and sound ("A:") this window made, by name (fx.sum).
static std::map<std::string, unsigned> g_qaEffects;

namespace
{

uint64_t nowWallMs()
{
	return static_cast<uint64_t>(::GetTickCount64());
}

uint32_t currentLogicFrame()
{
	return TheGameLogic ? static_cast<uint32_t>(TheGameLogic->getFrame()) : 0u;
}

uint32_t currentAppliedFrame()
{
	return TheNetClient ? TheNetClient->appliedFrame() : 0u;
}

std::string jsonEscape(const std::string& s)
{
	std::string out;
	out.reserve(s.size() + 2);
	out.push_back('"');
	for (unsigned char c : s)
	{
		switch (c)
		{
			case '"':  out += "\\\""; break;
			case '\\': out += "\\\\"; break;
			case '\b': out += "\\b"; break;
			case '\f': out += "\\f"; break;
			case '\n': out += "\\n"; break;
			case '\r': out += "\\r"; break;
			case '\t': out += "\\t"; break;
			default:
				if (c < 0x20)
				{
					char buf[8];
					std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(c));
					out += buf;
				}
				else
				{
					out.push_back(static_cast<char>(c));
				}
				break;
		}
	}
	out.push_back('"');
	return out;
}

std::string jsonEscape(const char* s)
{
	return jsonEscape(std::string(s ? s : ""));
}

std::string jsonNum(double v)
{
	if (!std::isfinite(v))
		return "null";
	char buf[64];
	if (std::floor(v) == v && std::fabs(v) < 1e15)
		std::snprintf(buf, sizeof(buf), "%.0f", v);
	else
		std::snprintf(buf, sizeof(buf), "%.3f", v);
	return buf;
}

std::string trim(const std::string& s)
{
	size_t a = 0;
	while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
	size_t b = s.size();
	while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
	return s.substr(a, b - a);
}

std::string toUpper(std::string s)
{
	for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	return s;
}

bool iequals(const std::string& a, const std::string& b)
{
	return _stricmp(a.c_str(), b.c_str()) == 0;
}

// Minimal recursive-descent JSON value for NDJSON request decoding.
struct JVal
{
	enum Type { Null, Bool, Number, String, Array, Object } type = Null;
	bool b = false;
	double n = 0.0;
	std::string s;
	std::vector<JVal> arr;
	std::map<std::string, JVal> obj;

	const JVal* get(const char* k) const
	{
		if (type != Object) return nullptr;
		auto it = obj.find(k);
		return (it == obj.end()) ? nullptr : &it->second;
	}
	bool has(const char* k) const { return get(k) != nullptr; }
	std::string str(const char* k, const std::string& def = "") const
	{
		const JVal* v = get(k);
		return (v && v->type == String) ? v->s : def;
	}
	double num(const char* k, double def = 0.0) const
	{
		const JVal* v = get(k);
		return (v && v->type == Number) ? v->n : def;
	}
	int64_t i64(const char* k, int64_t def = 0) const
	{
		const JVal* v = get(k);
		return (v && v->type == Number) ? static_cast<int64_t>(v->n) : def;
	}
	int i32(const char* k, int def = 0) const
	{
		return static_cast<int>(i64(k, def));
	}
	bool flag(const char* k, bool def = false) const
	{
		const JVal* v = get(k);
		if (!v) return def;
		if (v->type == Bool) return v->b;
		if (v->type == Number) return v->n != 0.0;
		return def;
	}
};

struct JParser
{
	const char* p;
	const char* end;

	void ws()
	{
		while (p < end && std::isspace(static_cast<unsigned char>(*p))) ++p;
	}
	bool parse(JVal& out)
	{
		ws();
		if (p >= end) return false;
		char c = *p;
		if (c == '{') return parseObj(out);
		if (c == '[') return parseArr(out);
		if (c == '"') { out.type = JVal::String; return parseStr(out.s); }
		if (c == 't' && end - p >= 4 && std::memcmp(p, "true", 4) == 0) { p += 4; out.type = JVal::Bool; out.b = true; return true; }
		if (c == 'f' && end - p >= 5 && std::memcmp(p, "false", 5) == 0) { p += 5; out.type = JVal::Bool; out.b = false; return true; }
		if (c == 'n' && end - p >= 4 && std::memcmp(p, "null", 4) == 0) { p += 4; out.type = JVal::Null; return true; }
		if (c == '-' || (c >= '0' && c <= '9'))
		{
			char* ep = nullptr;
			out.n = std::strtod(p, &ep);
			if (ep == p) return false;
			p = ep;
			out.type = JVal::Number;
			return true;
		}
		return false;
	}
	bool parseStr(std::string& out)
	{
		if (p >= end || *p != '"') return false;
		++p;
		out.clear();
		while (p < end)
		{
			char c = *p++;
			if (c == '"') return true;
			if (c == '\\')
			{
				if (p >= end) return false;
				char e = *p++;
				switch (e)
				{
					case '"': out.push_back('"'); break;
					case '\\': out.push_back('\\'); break;
					case '/': out.push_back('/'); break;
					case 'b': out.push_back('\b'); break;
					case 'f': out.push_back('\f'); break;
					case 'n': out.push_back('\n'); break;
					case 'r': out.push_back('\r'); break;
					case 't': out.push_back('\t'); break;
					case 'u':
						if (end - p < 4) return false;
						{
							char hex[5] = { p[0], p[1], p[2], p[3], 0 };
							unsigned cp = static_cast<unsigned>(std::strtoul(hex, nullptr, 16));
							out.push_back(cp < 128 ? static_cast<char>(cp) : '?');
							p += 4;
						}
						break;
					default: out.push_back(e); break;
				}
			}
			else
			{
				out.push_back(c);
			}
		}
		return false;
	}
	bool parseArr(JVal& out)
	{
		++p; // '['
		out.type = JVal::Array;
		out.arr.clear();
		ws();
		if (p < end && *p == ']') { ++p; return true; }
		while (p < end)
		{
			JVal item;
			if (!parse(item)) return false;
			out.arr.push_back(std::move(item));
			ws();
			if (p < end && *p == ',') { ++p; continue; }
			if (p < end && *p == ']') { ++p; return true; }
			return false;
		}
		return false;
	}
	bool parseObj(JVal& out)
	{
		++p; // '{'
		out.type = JVal::Object;
		out.obj.clear();
		ws();
		if (p < end && *p == '}') { ++p; return true; }
		while (p < end)
		{
			ws();
			std::string k;
			if (!parseStr(k)) return false;
			ws();
			if (p >= end || *p != ':') return false;
			++p;
			JVal v;
			if (!parse(v)) return false;
			out.obj[std::move(k)] = std::move(v);
			ws();
			if (p < end && *p == ',') { ++p; continue; }
			if (p < end && *p == '}') { ++p; return true; }
			return false;
		}
		return false;
	}
};

std::string buildReply(int64_t id, bool ok, const std::string& bodyJson, const char* errMsg = nullptr)
{
	std::ostringstream os;
	os << "{\"id\":" << id
	   << ",\"ok\":" << (ok ? "true" : "false")
	   << ",\"frame\":" << currentLogicFrame()
	   << ",\"appliedFrame\":" << currentAppliedFrame()
	   << ",\"wallMs\":" << nowWallMs();
	if (ok)
		os << ",\"result\":" << (bodyJson.empty() ? "null" : bodyJson);
	else
		os << ",\"error\":" << jsonEscape(errMsg ? errMsg : "error");
	os << "}\n";
	return os.str();
}

const char* contextName(ControlBarContext ctx)
{
	switch (ctx)
	{
		case CB_CONTEXT_NONE: return "NONE";
		case CB_CONTEXT_COMMAND: return "COMMAND";
		case CB_CONTEXT_STRUCTURE_INVENTORY: return "STRUCTURE_INVENTORY";
		case CB_CONTEXT_BEACON: return "BEACON";
		case CB_CONTEXT_UNDER_CONSTRUCTION: return "UNDER_CONSTRUCTION";
		case CB_CONTEXT_MULTI_SELECT: return "MULTI_SELECT";
		case CB_CONTEXT_OBSERVER_INFO: return "OBSERVER_INFO";
		case CB_CONTEXT_OBSERVER_LIST: return "OBSERVER_LIST";
		case CB_CONTEXT_OCL_TIMER: return "OCL_TIMER";
		default: return "UNKNOWN";
	}
}

const char* availabilityName(CommandAvailability a)
{
	switch (a)
	{
		case COMMAND_RESTRICTED: return "RESTRICTED";
		case COMMAND_AVAILABLE: return "AVAILABLE";
		case COMMAND_ACTIVE: return "ACTIVE";
		case COMMAND_HIDDEN: return "HIDDEN";
		case COMMAND_NOT_READY: return "NOT_READY";
		case COMMAND_CANT_AFFORD: return "CANT_AFFORD";
		default: return "UNKNOWN";
	}
}

const char* damageStateName(BodyDamageType d)
{
	switch (d)
	{
		case BODY_PRISTINE: return "PRISTINE";
		case BODY_DAMAGED: return "DAMAGED";
		case BODY_REALLYDAMAGED: return "REALLYDAMAGED";
		case BODY_RUBBLE: return "RUBBLE";
		default: return "UNKNOWN";
	}
}

bool parseKindOf(const std::string& raw, KindOfType& out)
{
	const std::string u = toUpper(raw);
	struct Entry { const char* name; KindOfType kind; };
	static const Entry kTable[] = {
		{ "COMMANDCENTER", KINDOF_COMMANDCENTER },
		{ "STRUCTURE", KINDOF_STRUCTURE },
		{ "DOZER", KINDOF_DOZER },
		{ "HARVESTER", KINDOF_HARVESTER },
		{ "INFANTRY", KINDOF_INFANTRY },
		{ "VEHICLE", KINDOF_VEHICLE },
		{ "AIRCRAFT", KINDOF_AIRCRAFT },
		{ "POWERED", KINDOF_POWERED },
		{ "FS_POWER", KINDOF_FS_POWER },
		{ "FS_BARRACKS", KINDOF_FS_BARRACKS },
		{ "FS_WARFACTORY", KINDOF_FS_WARFACTORY },
		{ "FS_SUPPLY_CENTER", KINDOF_FS_SUPPLY_CENTER },
		{ "FS_AIRFIELD", KINDOF_FS_AIRFIELD },
		{ "FS_STRATEGY_CENTER", KINDOF_FS_STRATEGY_CENTER },
		{ "FS_SUPERWEAPON", KINDOF_FS_SUPERWEAPON },
		{ "SELECTABLE", KINDOF_SELECTABLE },
		{ "SCORE", KINDOF_SCORE },
		{ "CAN_ATTACK", KINDOF_CAN_ATTACK },
		{ "HERO", KINDOF_HERO },
		{ "TECH_BUILDING", KINDOF_TECH_BUILDING },
		{ "SUPPLY_SOURCE", KINDOF_SUPPLY_SOURCE },
		{ "SHRUBBERY", KINDOF_SHRUBBERY },
		{ "REBUILD_HOLE", KINDOF_REBUILD_HOLE },
	};
	for (const auto& e : kTable)
	{
		if (u == e.name) { out = e.kind; return true; }
	}
	return false;
}

bool parseKeyDef(const std::string& raw, KeyDefType& out)
{
	const std::string u = toUpper(trim(raw));
	if (u.size() == 1)
	{
		char c = u[0];
		static const KeyDefType kLetters[26] = {
			KEY_A, KEY_B, KEY_C, KEY_D, KEY_E, KEY_F, KEY_G, KEY_H, KEY_I, KEY_J, KEY_K, KEY_L, KEY_M,
			KEY_N, KEY_O, KEY_P, KEY_Q, KEY_R, KEY_S, KEY_T, KEY_U, KEY_V, KEY_W, KEY_X, KEY_Y, KEY_Z
		};
		static const KeyDefType kDigits[10] = {
			KEY_0, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9
		};
		if (c >= 'A' && c <= 'Z') { out = kLetters[c - 'A']; return true; }
		if (c >= '0' && c <= '9') { out = kDigits[c - '0']; return true; }
	}
	struct Entry { const char* name; KeyDefType key; };
	static const Entry kTable[] = {
		{ "ESC", KEY_ESC }, { "ESCAPE", KEY_ESC },
		{ "ENTER", KEY_ENTER }, { "RETURN", KEY_ENTER },
		{ "SPACE", KEY_SPACE }, { "TAB", KEY_TAB },
		{ "BACKSPACE", KEY_BACKSPACE }, { "DEL", KEY_DEL }, { "DELETE", KEY_DEL },
		{ "UP", KEY_UP }, { "DOWN", KEY_DOWN }, { "LEFT", KEY_LEFT }, { "RIGHT", KEY_RIGHT },
		{ "HOME", KEY_HOME }, { "END", KEY_END }, { "PGUP", KEY_PGUP }, { "PGDN", KEY_PGDN },
		{ "INS", KEY_INS }, { "INSERT", KEY_INS },
		{ "F1", KEY_F1 }, { "F2", KEY_F2 }, { "F3", KEY_F3 }, { "F4", KEY_F4 },
		{ "F5", KEY_F5 }, { "F6", KEY_F6 }, { "F7", KEY_F7 }, { "F8", KEY_F8 },
		{ "F9", KEY_F9 }, { "F10", KEY_F10 }, { "F11", KEY_F11 }, { "F12", KEY_F12 },
		{ "MINUS", KEY_MINUS }, { "EQUAL", KEY_EQUAL }, { "COMMA", KEY_COMMA },
		{ "PERIOD", KEY_PERIOD }, { "SLASH", KEY_SLASH }, { "BACKSLASH", KEY_BACKSLASH },
		{ "LBRACKET", KEY_LBRACKET }, { "RBRACKET", KEY_RBRACKET },
		{ "SEMICOLON", KEY_SEMICOLON }, { "APOSTROPHE", KEY_APOSTROPHE }, { "TICK", KEY_TICK },
	};
	for (const auto& e : kTable)
	{
		if (u == e.name) { out = e.key; return true; }
	}
	return false;
}

std::string windowName(GameWindow* w)
{
	if (!w) return "";
	WinInstanceData* inst = w->winGetInstanceData();
	if (!inst) return "";
	return inst->m_decoratedNameString.str() ? inst->m_decoratedNameString.str() : "";
}

GameWindow* findWindowByNameRecursive(GameWindow* head, const std::string& target)
{
	for (GameWindow* w = head; w != nullptr; w = w->winGetNext())
	{
		if (iequals(windowName(w), target))
			return w;
		if (GameWindow* c = findWindowByNameRecursive(w->winGetChild(), target))
			return c;
	}
	return nullptr;
}

std::set<std::string> listPngFiles(const std::string& dir)
{
	std::set<std::string> files;
	if (dir.empty()) return files;
	std::string pattern = dir;
	if (pattern.back() != '\\' && pattern.back() != '/') pattern.push_back('\\');
	std::string base = pattern;
	pattern += "*.png";
	WIN32_FIND_DATAA fd;
	HANDLE h = ::FindFirstFileA(pattern.c_str(), &fd);
	if (h != INVALID_HANDLE_VALUE)
	{
		do
		{
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
				files.insert(base + fd.cFileName);
		} while (::FindNextFileA(h, &fd));
		::FindClose(h);
	}
	return files;
}

std::string serializeObject(const Object* obj, bool serverMode)
{
	std::ostringstream os;
	const ThingTemplate* tmpl = obj->getTemplate();
	const Player* owner = obj->getControllingPlayer();
	const Coord3D* pos = obj->getPosition();
	const BodyModuleInterface* body = obj->getBodyModule();
	const ExperienceTracker* xp = obj->getExperienceTracker();
	const ObjectStatusMaskType st = obj->getStatusBits();

	uint64_t statusLo = 0;
	for (int b = 0; b < 64 && b < static_cast<int>(OBJECT_STATUS_COUNT); ++b)
		if (st.test(b)) statusLo |= (1ull << b);

	uint32_t disLo = 0;
	for (int b = 0; b < 32 && b < static_cast<int>(DISABLED_COUNT); ++b)
		if (obj->isDisabledByType(static_cast<DisabledType>(b))) disLo |= (1u << b);

	os << "{\"id\":" << static_cast<uint32_t>(obj->getID())
	   << ",\"template\":" << jsonEscape(tmpl ? tmpl->getName().str() : "")
	   << ",\"templateId\":" << (tmpl ? static_cast<int>(tmpl->getTemplateID()) : -1)
	   << ",\"owner\":" << (owner ? static_cast<int>(owner->getPlayerIndex()) : -1);

	if (pos)
		os << ",\"pos\":{\"x\":" << jsonNum(pos->x) << ",\"y\":" << jsonNum(pos->y) << ",\"z\":" << jsonNum(pos->z) << "}";
	else
		os << ",\"pos\":null";

	os << ",\"health\":" << jsonNum(body ? body->getHealth() : 0.0)
	   << ",\"maxHealth\":" << jsonNum(body ? body->getMaxHealth() : 0.0)
	   << ",\"damageState\":" << jsonEscape(body ? damageStateName(body->getDamageState()) : "NONE")
	   << ",\"constructionPercent\":" << jsonNum(obj->getConstructionPercent())
	   << ",\"statusBits\":" << statusLo
	   << ",\"statusNames\":[";

	struct StEntry { ObjectStatusTypes bit; const char* name; };
	static const StEntry kSt[] = {
		{ OBJECT_STATUS_DESTROYED, "DESTROYED" },
		{ OBJECT_STATUS_UNDER_CONSTRUCTION, "UNDER_CONSTRUCTION" },
		{ OBJECT_STATUS_SOLD, "SOLD" },
		{ OBJECT_STATUS_STEALTHED, "STEALTHED" },
		{ OBJECT_STATUS_DETECTED, "DETECTED" },
		{ OBJECT_STATUS_AIRBORNE_TARGET, "AIRBORNE_TARGET" },
	};
	bool first = true;
	for (const auto& e : kSt)
	{
		if (st.test(e.bit))
		{
			if (!first) os << ',';
			first = false;
			os << jsonEscape(e.name);
		}
	}
	os << "],\"disabledBits\":" << disLo << ",\"disabledNames\":[";
	struct DisEntry { DisabledType bit; const char* name; };
	static const DisEntry kDis[] = {
		{ DISABLED_UNDERPOWERED, "DISABLED_UNDERPOWERED" },
		{ DISABLED_EMP, "DISABLED_EMP" },
		{ DISABLED_HACKED, "DISABLED_HACKED" },
		{ DISABLED_HELD, "DISABLED_HELD" },
		{ DISABLED_SUBDUED, "DISABLED_SUBDUED" },
		{ DISABLED_UNMANNED, "DISABLED_UNMANNED" },
	};
	first = true;
	for (const auto& e : kDis)
	{
		if (obj->isDisabledByType(e.bit))
		{
			if (!first) os << ',';
			first = false;
			os << jsonEscape(e.name);
		}
	}
	os << "],\"veterancy\":" << (xp ? static_cast<int>(xp->getVeterancyLevel()) : 0)
	   << ",\"experience\":" << (xp ? static_cast<int>(xp->getCurrentExperience()) : 0);

	// Production queue
	os << ",\"queue\":[";
	if (const ProductionUpdateInterface* pu = const_cast<Object*>(obj)->getProductionUpdateInterface())
	{
		first = true;
		for (const ProductionEntry* pe = pu->firstProduction(); pe != nullptr; pe = pu->nextProduction(pe))
		{
			if (!first) os << ',';
			first = false;
			const bool isUnit = (pe->getProductionType() == PRODUCTION_UNIT);
			const char* nm = isUnit
				? (pe->getProductionObject() ? pe->getProductionObject()->getName().str() : "")
				: (pe->getProductionUpgrade() ? pe->getProductionUpgrade()->getUpgradeName().str() : "");
			os << "{\"id\":" << static_cast<uint32_t>(pe->getProductionID())
			   << ",\"kind\":" << (isUnit ? "\"unit\"" : "\"upgrade\"")
			   << ",\"name\":" << jsonEscape(nm)
			   << ",\"percent\":" << jsonNum(pe->getPercentComplete())
			   << ",\"qty\":" << static_cast<int>(pe->getProductionQuantity())
			   << ",\"remaining\":" << static_cast<int>(pe->getProductionQuantityRemaining()) << "}";
		}
	}
	os << "]";

	// Rally point
	const Coord3D* rally = nullptr;
	if (ExitInterface* exit = const_cast<Object*>(obj)->getObjectExitInterface())
	{
		rally = serverMode ? exit->getRallyPoint() : exit->displayRally();
	}
	if (rally)
		os << ",\"rallyPoint\":{\"x\":" << jsonNum(rally->x) << ",\"y\":" << jsonNum(rally->y) << ",\"z\":" << jsonNum(rally->z) << "}";
	else
		os << ",\"rallyPoint\":null";
	if (const Drawable* draw = obj->getDrawable())
		os << ",\"drawHidden\":" << (draw->isDrawableEffectivelyHidden() ? "true" : "false")
		   << ",\"drawShrouded\":" << (const_cast<Drawable*>(draw)->getFullyObscuredByShroud() ? "true" : "false");
	if (const Drawable* d2 = obj->getDrawable()) { const Vector3* sc = d2->getSelectionColor(); const Vector3* tc = d2->getTintColor();
		if (sc) os << ",\"selColor\":[" << sc->X << "," << sc->Y << "," << sc->Z << "]";
		if (tc) os << ",\"tintColor\":[" << tc->X << "," << tc->Y << "," << tc->Z << "]"; }
	else
		os << ",\"drawHidden\":null";

	os << "}";
	return os.str();
}

// ---- Workshop (QA 2026-12-20) ----
Player* wsPlayer(int index)
{
	if (!ThePlayerList) return nullptr;
	if (index < 0) return ThePlayerList->getNeutralPlayer();
	return index < ThePlayerList->getPlayerCount() ? ThePlayerList->getNthPlayer(index) : nullptr;
}

std::vector<Object*> wsObjects(const JVal& args)
{
	std::vector<Object*> out;
	auto add = [&out](double v) { if (Object* o = TheGameLogic->findObjectByID(static_cast<ObjectID>(v))) if (!o->isEffectivelyDead()) out.push_back(o); };
	if (const JVal* ids = args.get("ids"))
	{
		if (ids->type == JVal::Array) for (const JVal& v : ids->arr) { if (v.type == JVal::Number) add(v.n); }
	}
	if (args.has("id")) add(args.num("id"));
	return out;
}

Coord3D wsPos(const JVal& args, const char* kx = "x", const char* ky = "y")
{
	Coord3D p;
	p.x = static_cast<Real>(args.num(kx));
	p.y = static_cast<Real>(args.num(ky));
	p.z = TheTerrainLogic ? TheTerrainLogic->getGroundHeight(p.x, p.y) : 0.0f;
	return p;
}

#include "TestApiLogic.inl"

const char* wsCategory(const ThingTemplate* t)
{
	if (t->isKindOf(KINDOF_STRUCTURE)) return "structure";
	if (t->isKindOf(KINDOF_INFANTRY)) return "infantry";
	if (t->isKindOf(KINDOF_AIRCRAFT)) return "aircraft";
	if (t->isKindOf(KINDOF_VEHICLE)) return "vehicle";
	return "other";
}

std::vector<std::string> g_wsTrace;
bool g_wsTraceOn = false;
FILE* g_wsTraceFile = nullptr;

void wsTraceTick()
{
	if (!g_wsTraceOn || !TheGameLogic || !TheTerrainLogic || g_wsTrace.size() > 40000) return;
	for (const Object* o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->isDestroyed()) continue;
		bool flies = o->isKindOf(KINDOF_PROJECTILE);	// some bombs lack the flag
		for (BehaviorModule** b = o->getBehaviorModules(); !flies && *b; ++b) flies = (*b)->getProjectileUpdateInterface() != nullptr;
		if (!flies) continue;
		const Coord3D* p = o->getPosition();
		if (g_wsTraceFile)
		{
			const Drawable* dr = o->getDrawable();
			Matrix3D m = *o->getTransformMatrix();
			double time = TheGameLogic->getFrame();
			if (TheGlobalData->m_connectAddr.isNotEmpty()) // the window: what it draws, by its own clock
			{
				auto& applier = ClientSnapshotApplier::instance();
				time = applier.renderFrame();
				applier.drawnTransform(o, m, true);
			}
			else if (dr && !dr->isInstanceIdentity()) m.postMul(*dr->getInstanceMatrix());
			const Vector3 dir = m.Get_X_Vector(), at = m.Get_Translation();
			fprintf(g_wsTraceFile, "%.2f\t%u\t%s\t%.2f\t%.2f\t%.2f\t%.2f\t%.3f\t%.3f\t%.3f\t%d\n", time, static_cast<unsigned>(o->getID()),
				o->getTemplate()->getName().str(), at.X, at.Y, at.Z, TheTerrainLogic->getGroundHeight(at.X, at.Y), dir.X, dir.Y, dir.Z,
				dr ? (dr->isDrawableEffectivelyHidden() ? 1 : 0) : 2);
			continue;
		}
		std::ostringstream os;
		os << "[" << TheGameLogic->getFrame() << "," << static_cast<uint32_t>(o->getID()) << "," << jsonEscape(o->getTemplate()->getName().str())
		   << "," << p->x << "," << p->y << "," << p->z << "," << TheTerrainLogic->getGroundHeight(p->x, p->y) << "]";
		g_wsTrace.push_back(os.str());
	}
}

std::set<uint32_t> g_animIds;
std::vector<std::string> g_animTrace;
bool g_animSumOn = false;
struct FlagStat { float ticks = 0; int rises = 0; bool on = false; };
struct AnimStat { int starts = 0; float ticks = 0, last = 0; };
struct AnimSum { int frames = 0, shots = 0, fire[5] = {}, slide = 0, treadmill = 0, lastFire = 0; double x = 0, y = 0; float lastFrame[12] = {}; std::string lastAnim[12]; std::map<std::string, AnimStat> anims; std::map<int, FlagStat> flags; double lastTime = -1; };
std::map<uint32_t, AnimSum> g_animSum;

// ws.audit: shooter\/target pairs, both healed every tick; counts the shots and the damage that comes from that very shooter.
struct AuditPair { uint32_t shooter = 0, target = 0, lastHit = 0; int shots = 0, hits = 0; float damage = 0, x = 0, y = 0; bool shooterDied = false, targetDied = false; };
std::vector<AuditPair> g_audit;
bool g_auditHeal = true;

// ws.build: buildings going up without a dozer; same steps as DozerActionDoActionState, in a fixed number of ticks.
std::map<uint32_t, float> g_building; // id -> percent per tick

void auditTick()
{
	if (!TheGameLogic) return;
	for (auto it = g_building.begin(); it != g_building.end();)
	{
		Object* o = TheGameLogic->findObjectByID(static_cast<ObjectID>(it->first));
		if (!o) { it = g_building.erase(it); continue; }
		o->clearAndSetModelConditionFlags(MAKE_MODELCONDITION_MASK(MODELCONDITION_AWAITING_CONSTRUCTION),
			MAKE_MODELCONDITION_MASK2(MODELCONDITION_PARTIALLY_CONSTRUCTED, MODELCONDITION_ACTIVELY_BEING_CONSTRUCTED));
		o->setConstructionPercent(o->getConstructionPercent() + it->second);
		if (o->getConstructionPercent() < 100.0f) { ++it; continue; }
		o->clearStatus(MAKE_OBJECT_STATUS_MASK(OBJECT_STATUS_UNDER_CONSTRUCTION));
		o->clearModelConditionFlags(MAKE_MODELCONDITION_MASK3(MODELCONDITION_AWAITING_CONSTRUCTION, MODELCONDITION_PARTIALLY_CONSTRUCTED, MODELCONDITION_ACTIVELY_BEING_CONSTRUCTED));
		o->setConstructionPercent(CONSTRUCTION_COMPLETE);
		o->getBodyModule()->evaluateVisualCondition();
		o->getControllingPlayer()->onStructureConstructionComplete(nullptr, o, FALSE);
		for (BehaviorModule** m = o->getBehaviorModules(); *m; ++m)
			if (CreateModuleInterface* create = (*m)->getCreate()) create->onBuildComplete();
		o->updateUpgradeModules();
		it = g_building.erase(it);
	}
	const UnsignedInt now = TheGameLogic->getFrame();
	for (AuditPair& a : g_audit)
	{
		Object* s = TheGameLogic->findObjectByID(static_cast<ObjectID>(a.shooter));
		Object* t = TheGameLogic->findObjectByID(static_cast<ObjectID>(a.target));
		if (!s || s->isEffectivelyDead()) a.shooterDied = true;
		else
		{
			for (int w = 0; w < WEAPONSLOT_COUNT; ++w)
				if (const Weapon* weapon = s->getWeaponInWeaponSlot(static_cast<WeaponSlotType>(w)))
					if (weapon->getLastShotFrame() != 0 && weapon->getLastShotFrame() == now - 1) ++a.shots;
			a.x = s->getPosition()->x; a.y = s->getPosition()->y;
			if (BodyModuleInterface* b = g_auditHeal ? s->getBodyModule() : nullptr) b->internalChangeHealth(b->getMaxHealth() - b->getHealth());
		}
		if (!t) { a.targetDied = true; continue; }
		BodyModuleInterface* b = t->getBodyModule();
		if (!b) continue;
		const UnsignedInt* stamp = b->getLastDamageTimestamp();
		if (stamp && *stamp != a.lastHit)
		{
			a.lastHit = *stamp;
			const DamageInfo* d = b->getLastDamageInfo();
			uint32_t src = d ? static_cast<uint32_t>(d->in.m_sourceID) : 0u;
			for (int hop = 0; hop < 4 && src != 0u && src != a.shooter; ++hop)
			{
				const Object* so = TheGameLogic->findObjectByID(static_cast<ObjectID>(src));
				src = so ? static_cast<uint32_t>(so->getProducerID()) : 0u;
			}
			if (src == a.shooter && src != 0u) { ++a.hits; a.damage += d->out.m_actualDamageDealt; }
		}
		if (t->isEffectivelyDead()) a.targetDied = true;
		else b->internalChangeHealth(b->getMaxHealth() - b->getHealth());
	}
}

// ZH_QA_LOOKLOG=<file>: every 6th logic frame, how each object looks apart from animation. Our client and the original playing
// the replay of the same match write one each; frame and object id are the key.
void lookLogTick()
{
	static FILE* file = nullptr;
	static bool tried = false;
	static long last = -1;
	if (!tried) { tried = true; if (const char* path = std::getenv("ZH_QA_LOOKLOG")) file = std::fopen(path, "w"); }
	if (!file || !TheGameLogic || !TheGameLogic->isInGame() || TheGlobalData->m_headless) return;
	const bool netClient = TheGlobalData->m_connectAddr.isNotEmpty();
	const long now = netClient ? static_cast<long>(ClientSnapshotApplier::instance().renderFrame()) : static_cast<long>(TheGameLogic->getFrame());
	if (now / 6 == last) return;
	last = now / 6;
	for (const Object* o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		const Drawable* d = o->getDrawable();
		if (!d || o->isDestroyed()) continue;
		int tint = 0;
		for (int bit = 0; bit < 5; ++bit) if (d->testTintStatus(static_cast<TintStatus>(1 << bit))) tint |= 1 << bit;
		const Matrix3D& m = *d->getInstanceMatrix();
		std::string hidden;
		Net_QaHidden(d, hidden);
		std::fprintf(file, "%ld\t%u\t%s\ttint=%d\tdecal=%d\tscale=%.2f\tup=%.2f\ttilt=%.2f\topac=%.2f\thid=%d\tsub=%s\n", now, static_cast<unsigned>(o->getID()), o->getTemplate()->getName().str(),
			tint, static_cast<int>(d->getTerrainDecalType()), d->getInstanceScale(), d->isInstanceIdentity() ? 0.0f : m.Get_Z_Translation(), d->isInstanceIdentity() ? 1.0f : m[2][2],
			const_cast<Drawable*>(d)->friend_getExplicitOpacity(), d->isDrawableEffectivelyHidden() ? 1 : 0, hidden.c_str());
	}
}

// anim.trace: one row per rendered frame (server: per tick) and unit:
// [frame, id, x, y, yaw, fire, moving, attacking, animName, animFrame, animFrames, mode]; fire: 0 none, 1 firing, 2 between, 3 reloading, 4 pre-attack.
void animTraceTick()
{
	lookLogTick();
	if (g_animIds.empty() || !TheGameLogic || g_animTrace.size() > 60000) return;
	const bool netClient = TheGlobalData->m_connectAddr.isNotEmpty();
	auto& applier = ClientSnapshotApplier::instance();
	for (uint32_t id : g_animIds)
	{
		const Object* o = TheGameLogic->findObjectByID(static_cast<ObjectID>(id));
		const Drawable* d = o ? o->getDrawable() : nullptr;
		if (!d) continue;
		RenderPose pose{ o->getPosition()->x, o->getPosition()->y, o->getPosition()->z, o->getOrientation() }, rate{};
		if (netClient) applier.renderPose(id, pose, rate);
		const ModelConditionFlags& mc = d->getModelConditionFlags();
		int fire = 0;
		if (mc.test(MODELCONDITION_FIRING_A) || mc.test(MODELCONDITION_FIRING_B) || mc.test(MODELCONDITION_FIRING_C)) fire = 1;
		else if (mc.test(MODELCONDITION_BETWEEN_FIRING_SHOTS_A) || mc.test(MODELCONDITION_BETWEEN_FIRING_SHOTS_B) || mc.test(MODELCONDITION_BETWEEN_FIRING_SHOTS_C)) fire = 2;
		else if (mc.test(MODELCONDITION_RELOADING_A) || mc.test(MODELCONDITION_RELOADING_B) || mc.test(MODELCONDITION_RELOADING_C)) fire = 3;
		else if (mc.test(MODELCONDITION_PREATTACK_A) || mc.test(MODELCONDITION_PREATTACK_B) || mc.test(MODELCONDITION_PREATTACK_C)) fire = 4;
		const char* anim = ""; Real frame = 0; Int total = 0, mode = -1;
		if (!TheGlobalData->m_headless) Net_QaAnimInfo(d, 0, anim, frame, total, mode);
		if (g_animSumOn)
		{
			AnimSum& s = g_animSum[id];
			const double time = netClient ? applier.renderFrame() : static_cast<double>(TheGameLogic->getFrame());
			const float dt = s.lastTime < 0 ? 0.0f : static_cast<float>(time - s.lastTime);
			s.lastTime = time;
			for (int bit = 0; bit < MODELCONDITION_COUNT; ++bit)
			{
				const bool on = mc.test(static_cast<ModelConditionFlagType>(bit));
				if (!on && s.flags.find(bit) == s.flags.end()) continue;
				FlagStat& fs = s.flags[bit];
				if (fs.on) fs.ticks += dt;
				if (on && !fs.on) ++fs.rises;
				fs.on = on;
			}
			const double moved = std::hypot(pose.x - s.x, pose.y - s.y);
			const bool moving = mc.test(MODELCONDITION_MOVING);
			if (s.frames++ > 0) { if (moving && moved < 0.001) ++s.treadmill; if (!moving && moved > 0.05) ++s.slide; }
			s.x = pose.x; s.y = pose.y;
			++s.fire[fire];
			if (fire == 1 && s.lastFire != 1) ++s.shots;
			s.lastFire = fire;
			for (int part = 0; part < 12 && !TheGlobalData->m_headless; ++part)
			{
				anim = ""; frame = 0;
				const Bool found = Net_QaAnimInfo(d, part, anim, frame, total, mode); // 2 = the part has no animation now
				if (!found) break;
				if (found == 2) { s.lastAnim[part].clear(); continue; }
				AnimStat& as = s.anims[anim];
				if (s.lastAnim[part] != anim || frame < s.lastFrame[part] - 0.3f) ++as.starts;
				as.ticks += dt; as.last = std::max(as.last, static_cast<float>(frame));
				s.lastAnim[part] = anim; s.lastFrame[part] = frame;
			}
			continue;
		}
		std::ostringstream os;
		os << "[" << (netClient ? applier.renderFrame() : static_cast<double>(TheGameLogic->getFrame())) << "," << id << "," << pose.x << "," << pose.y << "," << pose.yaw
		   << "," << fire << "," << (mc.test(MODELCONDITION_MOVING) ? 1 : 0) << "," << (o->testStatus(OBJECT_STATUS_IS_ATTACKING) ? 1 : 0)
		   << "," << jsonEscape(anim) << "," << frame << "," << total << "," << mode << "]";
		g_animTrace.push_back(os.str());
	}
}

bool workshopCommand(const std::string& cmd, const JVal& args, std::ostringstream& os, std::string& err)
{
	if (!TheGameLogic || !TheThingFactory) { err = "game not running"; return false; }

	// ws.templates {side?, filter?, category?, all?} - buildable things (what a player can make) unless all=true.
	if (cmd == "ws.templates")
	{
		const std::string side = args.str("side"), filter = args.str("filter"), cat = args.str("category");
		const bool all = args.flag("all");
		os << "[";
		bool first = true;
		for (const ThingTemplate* t = TheThingFactory->firstTemplate(); t; t = t->friend_getNextTemplate())
		{
			if (!all && (t->friend_getBuildCost() <= 0 || t->getBuildable() != BSTATUS_YES)) continue;
			if (!side.empty() && !iequals(side, t->getDefaultOwningSide().str())) continue;
			if (!filter.empty())
			{
				std::string n = t->getName().str(), f = filter;
				std::transform(n.begin(), n.end(), n.begin(), ::tolower);
				std::transform(f.begin(), f.end(), f.begin(), ::tolower);
				if (n.find(f) == std::string::npos) continue;
			}
			if (!cat.empty() && !iequals(cat, wsCategory(t))) continue;
			os << (first ? "" : ",") << "{\"name\":" << jsonEscape(t->getName().str())
			   << ",\"side\":" << jsonEscape(t->getDefaultOwningSide().str())
			   << ",\"category\":\"" << wsCategory(t) << "\",\"cost\":" << t->friend_getBuildCost() << "}";
			first = false;
		}
		os << "]";
		return true;
	}

	// ws.players - index, side and name of every player (owner ids for the other commands; -1 = neutral).
	if (cmd == "ws.players")
	{
		os << "[";
		for (Int i = 0; ThePlayerList && i < ThePlayerList->getPlayerCount(); ++i)
		{
			const Player* p = ThePlayerList->getNthPlayer(i);
			os << (i ? "," : "") << "{\"index\":" << i << ",\"side\":" << jsonEscape(p->getSide().str())
			   << ",\"neutral\":" << (p == ThePlayerList->getNeutralPlayer() ? "true" : "false") << "}";
		}
		os << "]";
		return true;
	}

	// ws.spawn {template, owner, x, y, count=1, spacing=40, angle=0, veterancy=0}
	if (cmd == "ws.spawn")
	{
		const std::string name = args.str("template");
		const ThingTemplate* t = TheThingFactory->findTemplate(AsciiString(name.c_str()));
		if (!t) { err = "unknown template: " + name; return false; }
		Player* owner = wsPlayer(args.i32("owner", 0));
		if (!owner || !owner->getDefaultTeam()) { err = "bad owner"; return false; }
		const int count = std::max(1, std::min(64, args.i32("count", 1)));
		const Real spacing = static_cast<Real>(args.num("spacing", 40.0));
		const int perRow = std::max(1, static_cast<int>(std::ceil(std::sqrt(static_cast<double>(count)))));
		const Coord3D base = wsPos(args);
		const int vet = args.i32("veterancy", 0);
		os << "[";
		for (int i = 0; i < count; ++i)
		{
			Object* obj = TheThingFactory->newObject(t, owner->getDefaultTeam());
			if (!obj) { err = "newObject failed"; return false; }
			Coord3D p = base;
			p.x += (i % perRow) * spacing;
			p.y += (i / perRow) * spacing;
			p.z = TheTerrainLogic ? TheTerrainLogic->getGroundHeight(p.x, p.y) : p.z;
			obj->setOrientation(static_cast<Real>(args.num("angle", 0.0)));
			obj->setPosition(&p);
			if (obj->isKindOf(KINDOF_STRUCTURE) && TheAI && TheAI->pathfinder())
				TheAI->pathfinder()->addObjectToPathfindMap(obj);
			if (vet > 0 && obj->getExperienceTracker())
				obj->getExperienceTracker()->setVeterancyLevel(static_cast<VeterancyLevel>(std::min(3, vet)));
			os << (i ? "," : "") << obj->getID();
		}
		os << "]";
		return true;
	}

	// ws.order {ids|id, action: move|attack|forceattack|attackpos|guard|stop|enter, target?, x?, y?}
	if (cmd == "ws.order")
	{
		const std::vector<Object*> objs = wsObjects(args);
		if (objs.empty()) { err = "no live objects in ids/id"; return false; }
		const std::string action = args.str("action", "move");
		Object* target = args.has("target") ? TheGameLogic->findObjectByID(static_cast<ObjectID>(args.num("target"))) : nullptr;
		const Coord3D pos = wsPos(args);
		int ordered = 0;
		for (Object* o : objs)
		{
			AIUpdateInterface* ai = o->getAIUpdateInterface();
			if (!ai) continue;
			if (action == "move") ai->aiMoveToPosition(&pos, CMD_FROM_SCRIPT);
			else if (action == "moveby")
			{
				Coord3D to = *o->getPosition();
				to.x += static_cast<Real>(args.num("dx")); to.y += static_cast<Real>(args.num("dy"));
				to.z = TheTerrainLogic->getGroundHeight(to.x, to.y);
				ai->aiMoveToPosition(&to, CMD_FROM_SCRIPT);
			}
			else if (action == "hack") ai->aiHackInternet(CMD_FROM_SCRIPT);
			else if (action == "evacuate") ai->aiEvacuate(FALSE, CMD_FROM_SCRIPT);
			else if (action == "attack" && target) ai->aiAttackObject(target, NO_MAX_SHOTS_LIMIT, CMD_FROM_SCRIPT);
			else if (action == "forceattack" && target) ai->aiForceAttackObject(target, NO_MAX_SHOTS_LIMIT, CMD_FROM_SCRIPT);
			else if (action == "attackpos") ai->aiAttackPosition(&pos, NO_MAX_SHOTS_LIMIT, CMD_FROM_SCRIPT);
			else if (action == "drop") ai->aiCombatDrop(target, pos, CMD_FROM_SCRIPT);
			else if (action == "guard") ai->aiGuardPosition(&pos, GUARDMODE_NORMAL, CMD_FROM_SCRIPT);
			else if (action == "enter" && target) ai->aiEnter(target, CMD_FROM_SCRIPT);
			else if (action == "stop") ai->aiIdle(CMD_FROM_SCRIPT);
			else { err = "bad action or missing target: " + action; return false; }
			++ordered;
		}
		os << "{\"ordered\":" << ordered << "}";
		return true;
	}

	// ws.powers {ids|id} - special powers / abilities each object has.
	if (cmd == "ws.powers")
	{
		os << "[";
		bool first = true;
		for (Object* o : wsObjects(args))
		{
			os << (first ? "" : ",") << "{\"id\":" << o->getID() << ",\"powers\":[";
			first = false;
			bool firstPower = true;
			for (BehaviorModule** m = o->getBehaviorModules(); m && *m; ++m)
				if (SpecialPowerModuleInterface* p = (*m)->getSpecialPower())
				{
					os << (firstPower ? "" : ",") << jsonEscape(p->getPowerName().str());
					firstPower = false;
				}
			os << "]}";
		}
		os << "]";
		return true;
	}

	// ws.sell {ids} - sell buildings; ws.produce {ids, upgrades?} - queue the quickest unit (or upgrade) of each one's command set.
	if (cmd == "ws.sell")
	{
		int n = 0;
		for (Object* o : wsObjects(args)) if (o->isKindOf(KINDOF_STRUCTURE)) { TheBuildAssistant->sellObject(o); ++n; }
		os << "{\"sold\":" << n << "}";
		return true;
	}
	if (cmd == "ws.produce")
	{
		const bool upgrades = args.flag("upgrades");
		os << "[";
		bool first = true;
		for (Object* o : wsObjects(args))
		{
			ProductionUpdateInterface* pu = o->getProductionUpdateInterface();
			const CommandSet* set = pu ? TheControlBar->findCommandSet(o->getCommandSetString()) : nullptr;
			if (!set) continue;
			const ThingTemplate* best = nullptr; const UpgradeTemplate* up = nullptr; Int bestTime = 0;
			for (Int i = 0; i < MAX_COMMANDS_PER_SET; ++i)
			{
				const CommandButton* b = set->getCommandButton(i);
				if (!b) continue;
				if (!upgrades && b->getCommandType() == GUI_COMMAND_UNIT_BUILD && b->getThingTemplate())
				{
					const Int t = b->getThingTemplate()->calcTimeToBuild(o->getControllingPlayer());
					if (!best || t < bestTime) { best = b->getThingTemplate(); bestTime = t; }
				}
				if (upgrades && !up && (b->getCommandType() == GUI_COMMAND_OBJECT_UPGRADE || b->getCommandType() == GUI_COMMAND_PLAYER_UPGRADE)) up = b->getUpgradeTemplate();
			}
			bool ok = false;
			if (best) ok = pu->queueCreateUnit(best, pu->requestUniqueUnitID());
			else if (up && up->getUpgradeType() == UPGRADE_TYPE_OBJECT) { o->giveUpgrade(up); ok = true; }
			else if (up) { o->getControllingPlayer()->addUpgrade(up, UPGRADE_STATUS_COMPLETE); ok = true; }
			os << (first ? "" : ",") << "{\"id\":" << o->getID() << ",\"what\":" << jsonEscape(best ? best->getName().str() : up ? up->getUpgradeName().str() : "") << ",\"ticks\":" << bestTime << ",\"ok\":" << (ok ? "true" : "false") << "}";
			first = false;
		}
		os << "]";
		return true;
	}

	// ws.purchases {all?} - "unit<TAB>button<TAB>seconds" for every upgrade a buildable template can buy for itself, over all command sets
	// it can switch to.
	if (cmd == "ws.purchases")
	{
		Player* p = wsPlayer(args.i32("owner", 2));
		os << "[";
		bool first = true;
		for (const ThingTemplate* t = TheThingFactory->firstTemplate(); p && t; t = t->friend_getNextTemplate())
		{
			if (!args.flag("all") && (t->friend_getBuildCost() <= 0 || t->getBuildable() != BSTATUS_YES)) continue;
			std::vector<AsciiString> sets(1, t->friend_getCommandSetString());
			const ModuleInfo& mi = t->getBehaviorModuleInfo();
			for (Int i = 0; i < mi.getCount(); ++i)
				if (mi.getNthName(i) == "CommandSetUpgrade")
				{
					const CommandSetUpgradeModuleData* d = static_cast<const CommandSetUpgradeModuleData*>(mi.getNthData(i));
					sets.push_back(d->m_newCommandSet);
					sets.push_back(d->m_newCommandSetAlt);
				}
			std::vector<const CommandButton*> buttons;
			for (const AsciiString& s : sets)
			{
				const CommandSet* cs = s.isEmpty() ? nullptr : TheControlBar->findCommandSet(s);
				for (int i = 0; cs && i < MAX_COMMANDS_PER_SET; ++i)
				{
					const CommandButton* b = cs->getCommandButton(i);
					if (b && b->getCommandType() == GUI_COMMAND_OBJECT_UPGRADE && b->getUpgradeTemplate() && std::find(buttons.begin(), buttons.end(), b) == buttons.end())
						buttons.push_back(b);
				}
			}
			for (const CommandButton* b : buttons)
			{
				os << (first ? "" : ",") << jsonEscape(std::string(t->getName().str()) + "\t" + b->getName().str() + "\t" +
					std::to_string(b->getUpgradeTemplate()->calcTimeToBuild(p) / LOGICFRAMES_PER_SECOND));
				first = false;
			}
		}
		os << "]";
		return true;
	}

	// ws.buy {pairs:[[id,"CommandButton"],...]} - what a click on an upgrade button leads to: AIGroup::queueUpgrade with all its checks.
	if (cmd == "ws.buy")
	{
		const JVal* pairs = args.get("pairs");
		if (!pairs || pairs->type != JVal::Array) { err = "pairs missing"; return false; }
		os << "[";
		bool first = true;
		for (const JVal& p : pairs->arr)
		{
			if (p.type != JVal::Array || p.arr.size() < 2) continue;
			Object* o = TheGameLogic->findObjectByID(static_cast<ObjectID>(p.arr[0].n));
			const CommandButton* b = TheControlBar->findCommandButton(p.arr[1].s.c_str());
			std::string res = "gone";
			if (o && b && b->getUpgradeTemplate())
			{
				res = availabilityName(static_cast<CommandAvailability>(TestApi::buttonState(b, o)));
				if (res == "AVAILABLE")
				{
					AIGroupPtr group = TheAI->createGroup();
					group->add(o);
					group->queueUpgrade(b->getUpgradeTemplate());
#if RETAIL_COMPATIBLE_AIGROUP
					TheAI->destroyGroup(group);
#else
					group->removeAll();
#endif
				}
			}
			os << (first ? "" : ",") << jsonEscape(res); first = false;
		}
		os << "]";
		return true;
	}

	// ws.power {id, power, target?|x,y} - fire a special power / ability (CaptureBuilding, hacker, superweapons...).
	if (cmd == "ws.power")
	{
		const std::vector<Object*> objs = wsObjects(args);
		const std::string pname = args.str("power");
		const SpecialPowerTemplate* sp = TheSpecialPowerStore ? TheSpecialPowerStore->findSpecialPowerTemplate(AsciiString(pname.c_str())) : nullptr;
		if (objs.empty() || !sp) { err = "need a live id and a known power"; return false; }
		SpecialPowerModuleInterface* m = objs[0]->getSpecialPowerModule(sp);
		if (!m) { err = "object has no module for " + pname; return false; }
		if (args.has("target"))
		{
			Object* target = TheGameLogic->findObjectByID(static_cast<ObjectID>(args.num("target")));
			if (!target) { err = "target not found"; return false; }
			m->doSpecialPowerAtObject(target, 0);
		}
		else if (args.has("x"))
		{
			const Coord3D pos = wsPos(args);
			m->doSpecialPowerAtLocation(&pos, 0.0f, 0);
		}
		else
			m->doSpecialPower(0);
		os << "{\"fired\":true}";
		return true;
	}

	// ws.owner {ids|id, owner} - instant capture / defect.
	if (cmd == "ws.owner")
	{
		Player* p = wsPlayer(args.i32("owner", 0));
		if (!p) { err = "bad owner"; return false; }
		int n = 0;
		for (Object* o : wsObjects(args)) { o->defect(p->getDefaultTeam(), 0); ++n; }
		os << "{\"changed\":" << n << "}";
		return true;
	}

	// ws.damage {ids|id, amount} (negative heals), ws.kill {ids|id}
	if (cmd == "ws.damage" || cmd == "ws.kill")
	{
		int n = 0;
		for (Object* o : wsObjects(args))
		{
			if (cmd == "ws.kill") o->kill();
			else if (BodyModuleInterface* body = o->getBodyModule())
				body->internalChangeHealth(-static_cast<Real>(args.num("amount", 100.0)));
			++n;
		}
		os << "{\"affected\":" << n << "}";
		return true;
	}

	// ws.money {owner, amount}, ws.rank {owner, level}, ws.science {owner, name}, ws.upgrade {owner|id, name}
	if (cmd == "ws.money" || cmd == "ws.rank" || cmd == "ws.science" || cmd == "ws.upgrade")
	{
		Player* p = wsPlayer(args.i32("owner", 0));
		if (!p) { err = "bad owner"; return false; }
		if (cmd == "ws.money") p->getMoney()->deposit(static_cast<UnsignedInt>(std::max(0, args.i32("amount", 10000))), FALSE);
		else if (cmd == "ws.rank") { if (!p->setRankLevel(args.i32("level", 5))) { err = "setRankLevel failed"; return false; } }
		else if (cmd == "ws.science")
		{
			const ScienceType s = TheScienceStore ? TheScienceStore->getScienceFromInternalName(AsciiString(args.str("name").c_str())) : SCIENCE_INVALID;
			if (s == SCIENCE_INVALID || !p->grantScience(s)) { err = "science not granted"; return false; }
		}
		else
		{
			const UpgradeTemplate* u = TheUpgradeCenter ? TheUpgradeCenter->findUpgrade(AsciiString(args.str("name").c_str())) : nullptr;
			if (!u) { err = "unknown upgrade"; return false; }
			const std::vector<Object*> objs = wsObjects(args);
			if (!objs.empty()) for (Object* o : objs) o->giveUpgrade(u);
			else p->addUpgrade(u, UPGRADE_STATUS_COMPLETE);
		}
		os << "{\"ok\":true}";
		return true;
	}

	// ws.clear {owner?, structures?} - remove units (infantry, vehicles, aircraft) of a player or of everyone; structures=true also removes buildings.
	if (cmd == "ws.clear")
	{
		const int ownerIdx = args.i32("owner", -2);
		const bool structures = args.flag("structures"); // off by default: removing the base ends the match
		int n = 0;
		for (Object* o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		{
			if (o->isEffectivelyDead() || o->isKindOf(KINDOF_PROJECTILE)) continue;
			const Player* p = o->getControllingPlayer();
			if (ownerIdx == -2 || (p && p->getPlayerIndex() == ownerIdx))
			{
				if (!o->isKindOf(KINDOF_INFANTRY) && !o->isKindOf(KINDOF_VEHICLE) && !o->isKindOf(KINDOF_AIRCRAFT) && !(structures && o->isKindOf(KINDOF_STRUCTURE))) continue;
				TheGameLogic->destroyObject(o);
				++n;
			}
		}
		os << "{\"removed\":" << n << "}";
		return true;
	}

	// ws.heights {x0,y0,step,nx,ny} - ground heights as rows (find cliffs for firing tests); also returns the map extent.
	if (cmd == "ws.heights")
	{
		const double x0 = args.num("x0"), y0 = args.num("y0"), step = args.num("step", 50.0);
		const int nx = std::max(1, std::min(200, args.i32("nx", 40))), ny = std::max(1, std::min(200, args.i32("ny", 40)));
		Region3D ext;
		TheTerrainLogic->getExtent(&ext);
		os << "{\"extent\":[" << ext.lo.x << "," << ext.lo.y << "," << ext.hi.x << "," << ext.hi.y << "],\"rows\":[";
		for (int j = 0; j < ny; ++j)
		{
			os << (j ? ",[" : "[");
			for (int i = 0; i < nx; ++i)
				os << (i ? "," : "") << static_cast<int>(TheTerrainLogic->getGroundHeight(static_cast<Real>(x0 + i * step), static_cast<Real>(y0 + j * step)));
			os << "]";
		}
		os << "]}";
		return true;
	}

	// ws.trace {on, path?} - record every projectile's position on every tick; ws.traceGet returns [frame,id,template,x,y,z,ground].
	// With a path the rows go to that file (tab separated, plus the direction of the model and hidden: 1, no drawable: 2).
	if (cmd == "ws.trace")
	{
		g_wsTrace.clear();
		g_wsTraceOn = args.flag("on", true);
		if (g_wsTraceFile) { fclose(g_wsTraceFile); g_wsTraceFile = nullptr; }
		if (g_wsTraceOn && args.has("path")) g_wsTraceFile = fopen(args.str("path").c_str(), "w");
		os << "{\"on\":" << (g_wsTraceOn ? "true" : "false") << "}";
		return true;
	}
	if (cmd == "ws.traceGet")
	{
		os << "[";
		bool first = true;
		for (const std::string& row : g_wsTrace) { os << (first ? "" : ",") << row; first = false; }
		os << "]";
		return true;
	}

	// ws.auditSpawn {owner, enemy, pairs:[[template,x,y,angle,targetTemplate,tx,ty],...]} - spawn all pairs in one tick, order the
	// attacks and watch them. Returns the shooter ids (0 = no such template) and whether each has a weapon.
	if (cmd == "ws.auditSpawn")
	{
		if (!args.flag("append")) g_audit.clear();
		const bool attack = args.flag("attack", true);
		const int buildTicks = args.i32("build", 0);
		g_auditHeal = attack;
		Player* owner = wsPlayer(args.i32("owner", 2)); Player* enemy = wsPlayer(args.i32("enemy", 3));
		const JVal* list = args.get("pairs");
		if (!owner || !enemy || !list || list->type != JVal::Array) { err = "owner, enemy and pairs are needed"; return false; }
		auto make = [buildTicks](const std::string& name, Player* p, double x, double y, double angle) -> Object* {
			const ThingTemplate* t = TheThingFactory->findTemplate(AsciiString(name.c_str()), FALSE);
			const bool raise = buildTicks > 0 && t && t->isKindOf(KINDOF_STRUCTURE);
			ObjectStatusMaskType status;
			if (raise) status = MAKE_OBJECT_STATUS_MASK(OBJECT_STATUS_UNDER_CONSTRUCTION);
			Object* o = t ? TheThingFactory->newObject(t, p->getDefaultTeam(), status) : nullptr;
			if (!o) return nullptr;
			Coord3D pos; pos.x = static_cast<Real>(x); pos.y = static_cast<Real>(y); pos.z = TheTerrainLogic->getGroundHeight(pos.x, pos.y);
			o->setOrientation(static_cast<Real>(angle));
			o->setPosition(&pos);
			if (o->isKindOf(KINDOF_STRUCTURE)) TheAI->pathfinder()->addObjectToPathfindMap(o);
			if (raise)
			{
				o->setConstructionPercent(0.0f);
				o->clearAndSetModelConditionFlags(MAKE_MODELCONDITION_MASK2(MODELCONDITION_PARTIALLY_CONSTRUCTED, MODELCONDITION_ACTIVELY_BEING_CONSTRUCTED),
					MAKE_MODELCONDITION_MASK(MODELCONDITION_AWAITING_CONSTRUCTION));
				g_building[o->getID()] = 100.0f / buildTicks;
			}
			return o;
		};
		os << "[";
		for (size_t i = 0; i < list->arr.size(); ++i)
		{
			const std::vector<JVal>& r = list->arr[i].arr;
			if (r.size() != 7) { err = "each pair needs 7 values"; return false; }
			Object* s = make(r[0].s, owner, r[1].n, r[2].n, r[3].n);
			Object* t = make(r[4].s, enemy, r[5].n, r[6].n, r[3].n + 3.14159);
			AuditPair a; a.shooter = s ? s->getID() : 0u; a.target = t ? t->getID() : 0u;
			g_audit.push_back(a);
			if (attack && s && t && s->getAIUpdateInterface()) s->getAIUpdateInterface()->aiForceAttackObject(t, NO_MAX_SHOTS_LIMIT, CMD_FROM_SCRIPT);
			os << (i ? "," : "") << "{\"id\":" << a.shooter << ",\"target\":" << a.target << ",\"weapon\":" << (s && s->hasAnyWeapon() ? 1 : 0) << ",\"ai\":" << (s && s->getAIUpdateInterface() ? 1 : 0) << "}";
		}
		os << "]";
		return true;
	}
	// ws.auditClear - destroy every pair without death effects.
	if (cmd == "ws.auditClear")
	{
		for (const AuditPair& a : g_audit)
			for (uint32_t id : { a.shooter, a.target })
				if (Object* o = TheGameLogic->findObjectByID(static_cast<ObjectID>(id))) TheGameLogic->destroyObject(o);
		g_audit.clear();
		os << "{}";
		return true;
	}

	// ws.audit {shooters:[],targets:[]} - watch pairs (same order); ws.auditGet returns one row per pair.
	if (cmd == "ws.audit")
	{
		g_audit.clear();
		const JVal* s = args.get("shooters"); const JVal* t = args.get("targets");
		if (!s || !t || s->type != JVal::Array || t->type != JVal::Array || s->arr.size() != t->arr.size()) { err = "shooters and targets must be arrays of the same size"; return false; }
		for (size_t i = 0; i < s->arr.size(); ++i) { AuditPair a; a.shooter = static_cast<uint32_t>(s->arr[i].n); a.target = static_cast<uint32_t>(t->arr[i].n); g_audit.push_back(a); }
		os << "{\"pairs\":" << g_audit.size() << "}";
		return true;
	}
	if (cmd == "ws.auditGet")
	{
		os << "{\"frame\":" << TheGameLogic->getFrame() << ",\"rows\":[";
		bool first = true;
		for (const AuditPair& a : g_audit)
		{
			os << (first ? "" : ",") << "{\"shooter\":" << a.shooter << ",\"shots\":" << a.shots << ",\"hits\":" << a.hits << ",\"damage\":" << a.damage << ",\"x\":" << a.x << ",\"y\":" << a.y
			   << ",\"shooterDied\":" << (a.shooterDied ? "true" : "false") << ",\"targetDied\":" << (a.targetDied ? "true" : "false") << "}";
			first = false;
		}
		os << "]}";
		return true;
	}

	err = "unknown workshop command: " + cmd;
	return false;
}

} // anonymous namespace

int TestApi::buttonState(const CommandButton* b, Object* o) { return TheControlBar->getCommandAvailability(b, o, nullptr); }

struct TestApi::Impl
{
	struct ClientConn
	{
		SOCKET sock = INVALID_SOCKET;
		std::string inBuf;
		std::string outBuf;
		bool dead = false;
	};

	struct ScheduledAction
	{
		uint64_t duePump = 0;
		uint64_t dueWallMs = 0;
		enum Kind { Mouse, Key } kind = Mouse;
		unsigned int mouseMsg = 0;
		unsigned int mouseWParam = 0;
		int mx = 0;
		int my = 0;
		KeyDefType key = KEY_NONE;
		KeyState keyState = KEY_STATE_NONE;
	};

	struct PendingWait
	{
		SOCKET sock = INVALID_SOCKET;
		int64_t id = 0;
		enum Kind { Frames, Until, Screenshot } kind = Frames;
		uint64_t targetPump = 0;
		uint64_t deadlineMs = 0;
		std::string expr;
		std::string wantPath;
		std::string scanDir;
		std::set<std::string> beforeFiles;
	};

	struct MsgRecord
	{
		uint64_t index = 0;
		uint32_t frame = 0;
		uint64_t wallMs = 0;
		uint32_t seq = 0;
		uint16_t msgType = 0;
		std::string args;
	};

	struct TextRecord
	{
		uint64_t index = 0;
		uint32_t frame = 0;
		uint64_t wallMs = 0;
		std::string text;
	};

	struct ServerCmdRecord
	{
		uint64_t index = 0;
		uint32_t frame = 0;
		uint64_t wallMs = 0;
		int player = -1;
		uint16_t msgType = 0;
		uint32_t seq = 0;
		bool accepted = false;
		std::string code;
		std::string reason;
	};

	static constexpr size_t MAX_RING = 512;

	bool wsaStarted = false;
	bool serverMode = false;
	int port = 0;
	std::string token;
	NetServerManager* serverMgr = nullptr;
	SOCKET listenSock = INVALID_SOCKET;
	uint64_t pumpCount = 0;
	uint32_t lastServerOverruns = 0;

	std::vector<ClientConn> clients;
	std::vector<ScheduledAction> scheduled;
	std::vector<PendingWait> waits;

	uint64_t nextLocalMsgIdx = 1;
	uint64_t nextSentCmdIdx = 1;
	uint64_t nextEvaIdx = 1;
	uint64_t nextTextIdx = 1;
	uint64_t nextServerCmdIdx = 1;

	std::deque<MsgRecord> localMsgs;
	std::deque<MsgRecord> sentCmds;
	std::deque<TextRecord> evas;
	std::deque<TextRecord> texts;
	std::deque<ServerCmdRecord> serverCmds;

	void enqueueReply(SOCKET sock, const std::string& data)
	{
		for (auto& c : clients)
		{
			if (c.sock == sock && !c.dead)
			{
				c.outBuf += data;
				return;
			}
		}
	}

	bool injectMouse(unsigned int msg, unsigned int wParam, int x, int y)
	{
		const long lp = static_cast<long>(MAKELPARAM(x, y));
		return testApiInjectWin32MouseEvent(msg, wParam, lp, ::timeGetTime());
	}

	void scheduleMouse(uint64_t duePump, uint64_t dueWall, unsigned int msg, unsigned int wp, int x, int y)
	{
		ScheduledAction a;
		a.duePump = duePump;
		a.dueWallMs = dueWall;
		a.kind = ScheduledAction::Mouse;
		a.mouseMsg = msg;
		a.mouseWParam = wp;
		a.mx = x;
		a.my = y;
		scheduled.push_back(a);
	}

	void scheduleKey(uint64_t duePump, KeyDefType k, KeyState st)
	{
		ScheduledAction a;
		a.duePump = duePump;
		a.dueWallMs = 0;
		a.kind = ScheduledAction::Key;
		a.key = k;
		a.keyState = st;
		scheduled.push_back(a);
	}

	struct HitInfo
	{
		GameWindow* win = nullptr;
		std::string name;
		std::string parent;
		UnsignedInt flags = 0;
		bool hidden = false;
		bool enabled = false;
		bool noInput = false;
		bool mouseLocked = false;
		bool scrolling = false;
		bool inputEnabled = true;
		bool shellActive = false;
		std::string target = "world";
		std::string grabWindow;
		std::string mouseCaptor;
		std::string modalWindow;
	};

	HitInfo runHitTest(int x, int y) const
	{
		HitInfo hi;
		hi.mouseLocked = (TheTacticalView && TheTacticalView->isMouseLocked()) ? true : false;
		hi.scrolling = (TheInGameUI && TheInGameUI->isScrolling()) ? true : false;
		hi.inputEnabled = (!TheInGameUI || TheInGameUI->getInputEnabled()) ? true : false;
		hi.shellActive = (TheShell && TheShell->isShellActive()) ? true : false;

		if (!TheWindowManager || TheWindowManager->isDummy())
		{
			if (!hi.inputEnabled || hi.shellActive) hi.target = "ui";
			return hi;
		}

		hi.grabWindow = windowName(TheWindowManager->m_grabWindow);
		hi.mouseCaptor = windowName(TheWindowManager->m_mouseCaptor);
		hi.modalWindow = (TheWindowManager->m_modalHead && TheWindowManager->m_modalHead->window)
			? windowName(TheWindowManager->m_modalHead->window)
			: "";

		GameWindow* w = nullptr;
		if (TheWindowManager->m_mouseCaptor)
			w = TheWindowManager->m_mouseCaptor->winPointInChild(x, y);
		else if (TheWindowManager->m_modalHead && TheWindowManager->m_modalHead->window)
			w = TheWindowManager->m_modalHead->window->winPointInChild(x, y);
		else
			w = TheWindowManager->getWindowUnderCursor(x, y, TRUE);

		hi.win = w;
		if (w)
		{
			hi.name = windowName(w);
			hi.parent = windowName(w->winGetParent());
			hi.flags = w->winGetStatus();
			hi.hidden = w->winIsHidden() != FALSE;
			hi.enabled = (hi.flags & WIN_STATUS_ENABLED) != 0;
			hi.noInput = (hi.flags & WIN_STATUS_NO_INPUT) != 0;
		}

		const bool blockedByLock = hi.mouseLocked && !hi.scrolling;
		if (hi.shellActive || !hi.inputEnabled)
		{
			hi.target = "ui";
		}
		else if (!blockedByLock && w && !hi.hidden && !hi.noInput)
		{
			// Check whether the hit window or any ancestor has a non-default input handler.
			bool handled = false;
			for (GameWindow* cur = w; cur != nullptr; cur = cur->winGetParent())
			{
				GameWinInputFunc fn = cur->winGetInputFunc();
				if (fn != nullptr && fn != TheWindowManager->getDefaultInput())
				{
					handled = true;
					break;
				}
			}
			hi.target = handled ? "ui" : "world";
		}
		return hi;
	}

	std::string formatHitInfo(const HitInfo& hi, int x, int y) const
	{
		std::ostringstream os;
		os << "{\"x\":" << x << ",\"y\":" << y
		   << ",\"window\":" << (hi.win ? jsonEscape(hi.name) : "null")
		   << ",\"parent\":" << (hi.parent.empty() ? "null" : jsonEscape(hi.parent))
		   << ",\"flags\":" << static_cast<uint32_t>(hi.flags)
		   << ",\"hidden\":" << (hi.hidden ? "true" : "false")
		   << ",\"disabled\":" << ((hi.win && !hi.enabled) ? "true" : "false")
		   << ",\"enabled\":" << (hi.enabled ? "true" : "false")
		   << ",\"noInput\":" << (hi.noInput ? "true" : "false")
		   << ",\"mouseLocked\":" << (hi.mouseLocked ? "true" : "false")
		   << ",\"scrolling\":" << (hi.scrolling ? "true" : "false")
		   << ",\"inputEnabled\":" << (hi.inputEnabled ? "true" : "false")
		   << ",\"grabWindow\":" << (hi.grabWindow.empty() ? "null" : jsonEscape(hi.grabWindow))
		   << ",\"mouseCaptor\":" << (hi.mouseCaptor.empty() ? "null" : jsonEscape(hi.mouseCaptor))
		   << ",\"modalWindow\":" << (hi.modalWindow.empty() ? "null" : jsonEscape(hi.modalWindow))
		   << ",\"target\":" << jsonEscape(hi.target) << "}";
		return os.str();
	}

	bool doMouseClick(int x, int y, const std::string& button, int holdMs, bool moveFirst, std::string& err)
	{
		unsigned int downMsg = WM_LBUTTONDOWN, upMsg = WM_LBUTTONUP, wp = MK_LBUTTON;
		const std::string b = toUpper(button);
		if (b == "RIGHT" || b == "R") { downMsg = WM_RBUTTONDOWN; upMsg = WM_RBUTTONUP; wp = MK_RBUTTON; }
		else if (b == "MIDDLE" || b == "M") { downMsg = WM_MBUTTONDOWN; upMsg = WM_MBUTTONUP; wp = MK_MBUTTON; }
		else if (b != "LEFT" && b != "L" && !b.empty()) { err = "invalid button: " + button; return false; }

		if (moveFirst && !injectMouse(WM_MOUSEMOVE, 0, x, y))
		{
			err = "Win32Mouse unavailable (headless mode)";
			return false;
		}
		if (!injectMouse(downMsg, wp, x, y))
		{
			err = "Win32Mouse unavailable (headless mode)";
			return false;
		}
		if (holdMs > 0)
			scheduleMouse(pumpCount + 1, nowWallMs() + static_cast<uint64_t>(holdMs), upMsg, 0, x, y);
		else
			injectMouse(upMsg, 0, x, y);
		return true;
	}

	bool evalPredicate(const std::string& rawExpr, std::string& err) const
	{
		const std::string e = trim(rawExpr);
		auto compareNum = [](int64_t lhs, const std::string& op, int64_t rhs) -> bool {
			if (op == "<=") return lhs <= rhs;
			if (op == ">=") return lhs >= rhs;
			if (op == "==") return lhs == rhs;
			if (op == "!=") return lhs != rhs;
			if (op == "<") return lhs < rhs;
			if (op == ">") return lhs > rhs;
			return false;
		};
		auto splitOp = [](const std::string& s, std::string& lhs, std::string& op, std::string& rhs) -> bool {
			static const char* const ops[] = { "<=", ">=", "==", "!=", "<", ">" };
			for (const char* o : ops)
			{
				size_t pos = s.find(o);
				if (pos != std::string::npos)
				{
					lhs = trim(s.substr(0, pos));
					op = o;
					rhs = trim(s.substr(pos + std::strlen(o)));
					return true;
				}
			}
			return false;
		};

		if (e.rfind("selectionContains", 0) == 0)
		{
			const uint32_t wantId = static_cast<uint32_t>(std::strtoul(trim(e.substr(17)).c_str(), nullptr, 10));
			if (!TheInGameUI) return false;
			if (const DrawableList* dl = TheInGameUI->getAllSelectedDrawables())
			{
				for (const Drawable* d : *dl)
				{
					if (d && d->getObject() && static_cast<uint32_t>(d->getObject()->getID()) == wantId)
						return true;
				}
			}
			return false;
		}
		if (e.rfind("uiHitTestable", 0) == 0)
		{
			const std::string rest = trim(e.substr(13));
			int x = 0, y = 0;
			if (std::sscanf(rest.c_str(), "%d , %d", &x, &y) != 2 && std::sscanf(rest.c_str(), "%d %d", &x, &y) != 2)
			{
				err = "bad uiHitTestable coords";
				return false;
			}
			return runHitTest(x, y).target == "ui";
		}
		if (e.rfind("windowOpen", 0) == 0)
		{
			const std::string want = trim(e.substr(10));
			if (!TheWindowManager || TheWindowManager->isDummy()) return false;
			GameWindow* w = TheWindowManager->winGetWindowFromId(nullptr, TheNameKeyGenerator->nameToKey(want.c_str()));
			if (!w) w = findWindowByNameRecursive(TheWindowManager->winGetWindowList(), want);
			return w && !w->winIsHidden();
		}
		if (e.rfind("objectCount", 0) == 0)
		{
			size_t lb = e.find('{');
			size_t rb = (lb != std::string::npos) ? e.find('}', lb) : std::string::npos;
			std::string tmplFilter;
			int ownerFilter = -1;
			std::string tail;
			if (lb != std::string::npos && rb != std::string::npos)
			{
				std::string inner = e.substr(lb + 1, rb - lb - 1);
				tail = trim(e.substr(rb + 1));
				std::stringstream ss(inner);
				std::string tok;
				while (std::getline(ss, tok, ','))
				{
					size_t sep = tok.find('=');
					if (sep == std::string::npos) sep = tok.find(':');
					if (sep != std::string::npos)
					{
						std::string k = trim(tok.substr(0, sep));
						std::string v = trim(tok.substr(sep + 1));
						if (v.size() >= 2 && ((v.front() == '"' && v.back() == '"') || (v.front() == '\'' && v.back() == '\'')))
							v = v.substr(1, v.size() - 2);
						if (k == "template") tmplFilter = v;
						else if (k == "owner") ownerFilter = std::atoi(v.c_str());
					}
				}
			}
			else
			{
				tail = trim(e.substr(11));
			}
			std::string dummy, op, rhs;
			if (!splitOp("x" + tail, dummy, op, rhs))
			{
				err = "bad objectCount predicate";
				return false;
			}
			int64_t count = 0;
			if (TheGameLogic)
			{
				for (const Object* obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject())
				{
					if (obj->isDestroyed()) continue;
					if (ownerFilter >= 0)
					{
						const Player* p = obj->getControllingPlayer();
						if (!p || static_cast<int>(p->getPlayerIndex()) != ownerFilter) continue;
					}
					if (!tmplFilter.empty())
					{
						const ThingTemplate* t = obj->getTemplate();
						if (!t || !iequals(t->getName().str(), tmplFilter)) continue;
					}
					++count;
				}
			}
			return compareNum(count, op, std::strtoll(rhs.c_str(), nullptr, 10));
		}

		std::string lhs, op, rhs;
		if (!splitOp(e, lhs, op, rhs))
		{
			err = "unsupported predicate: " + e;
			return false;
		}
		if (lhs == "money")
		{
			const Player* lp = ThePlayerList ? ThePlayerList->getLocalPlayer() : nullptr;
			const int64_t m = (lp && lp->getMoney()) ? static_cast<int64_t>(lp->getMoney()->countMoney()) : 0;
			return compareNum(m, op, std::strtoll(rhs.c_str(), nullptr, 10));
		}
		if (lhs == "appliedFrame")
			return compareNum(static_cast<int64_t>(currentAppliedFrame()), op, std::strtoll(rhs.c_str(), nullptr, 10));
		if (lhs == "frame")
			return compareNum(static_cast<int64_t>(currentLogicFrame()), op, std::strtoll(rhs.c_str(), nullptr, 10));
		if (lhs == "commandBarContext")
		{
			int64_t cid = -1;
			if (TheControlBar && TheControlBar->m_currentSelectedDrawable && TheControlBar->m_currentSelectedDrawable->getObject())
				cid = static_cast<int64_t>(TheControlBar->m_currentSelectedDrawable->getObject()->getID());
			return compareNum(cid, op, std::strtoll(rhs.c_str(), nullptr, 10));
		}
		if (lhs == "quitMenuOpen")
		{
			const bool want = (rhs == "true" || rhs == "1");
			const bool got = (TheInGameUI && TheInGameUI->isQuitMenuVisible());
			return (op == "!=") ? (got != want) : (got == want);
		}
		if (lhs == "inGame")
		{
			const bool want = (rhs == "true" || rhs == "1");
			const bool got = (TheGameLogic && TheGameLogic->isInGame());
			return (op == "!=") ? (got != want) : (got == want);
		}
		if (lhs == "connected")
		{
			const bool want = (rhs == "true" || rhs == "1");
			const bool got = (TheNetClient && TheNetClient->isConnected() && TheNetClient->isHandshakeAccepted());
			return (op == "!=") ? (got != want) : (got == want);
		}
		if (lhs == "matchStarted")
		{
			const bool want = (rhs == "true" || rhs == "1");
			bool got = false;
			if (serverMode)
			{
				TestApiServerSummary ss;
				got = testApiGetServerSummary(serverMgr, ss) ? ss.matchStarted : (TheGameLogic && TheGameLogic->isInGame());
			}
			else
			{
				got = (TheNetClient && TheNetClient->isMatchStarted() && TheNetClient->isMapLoaded());
			}
			return (op == "!=") ? (got != want) : (got == want);
		}
		err = "unknown predicate lhs: " + lhs;
		return false;
	}

	std::string queryObjects(const JVal& args) const
	{
		const bool hasOwner = args.has("owner");
		const int ownerFilter = args.i32("owner", -1);
		const bool mineOnly = args.flag("mine", false);
		const std::string tmplFilter = args.str("template", "");
		const std::string kindFilter = args.str("kind", "");
		KindOfType wantKind = KINDOF_INVALID;
		bool hasKind = false;
		if (!kindFilter.empty())
		{
			if (!parseKindOf(kindFilter, wantKind))
				return "[]";
			hasKind = true;
		}
		int localIdx = -1;
		if (mineOnly && ThePlayerList && ThePlayerList->getLocalPlayer())
			localIdx = static_cast<int>(ThePlayerList->getLocalPlayer()->getPlayerIndex());

		std::ostringstream os;
		os << "[";
		bool first = true;
		if (TheGameLogic)
		{
			for (const Object* obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject())
			{
				if (obj->isDestroyed()) continue;
				const Player* owner = obj->getControllingPlayer();
				const int oi = owner ? static_cast<int>(owner->getPlayerIndex()) : -1;
				if (hasOwner && oi != ownerFilter) continue;
				if (mineOnly && oi != localIdx) continue;
				if (!tmplFilter.empty())
				{
					const ThingTemplate* t = obj->getTemplate();
					if (!t || !iequals(t->getName().str(), tmplFilter)) continue;
				}
				if (hasKind && !obj->isKindOf(wantKind)) continue;
				if (!first) os << ',';
				first = false;
				os << serializeObject(obj, serverMode);
			}
		}
		os << "]";
		return os.str();
	}

	void handleRequest(SOCKET sock, const std::string& line)
	{
		JVal req;
		JParser parser{ line.data(), line.data() + line.size() };
		if (!parser.parse(req) || req.type != JVal::Object)
		{
			enqueueReply(sock, buildReply(0, false, "", "invalid JSON"));
			return;
		}
		const int64_t id = req.i64("id", 0);
		if (!token.empty() && req.str("token") != token)
		{
			enqueueReply(sock, buildReply(id, false, "", "unauthorized (invalid or missing token)"));
			return;
		}
		const std::string cmd = req.str("cmd");
		static const JVal kEmptyObj = []() { JVal v; v.type = JVal::Object; return v; }();
		const JVal& args = (req.get("args") && req.get("args")->type == JVal::Object) ? *req.get("args") : kEmptyObj;

		if (cmd == "ping")
		{
			std::ostringstream os;
			os << "{\"mode\":" << (serverMode ? "\"server\"" : "\"client\"")
			   << ",\"pumpCount\":" << pumpCount
			   << ",\"marker\":" << jsonEscape(kTestApiBuildMarker) << "}";
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}
		if (cmd == "quit")
		{
			if (TheGameEngine) TheGameEngine->setQuitting(TRUE);
			enqueueReply(sock, buildReply(id, true, "{\"quitting\":true}"));
			return;
		}

		// ---- Synchronisation ----
		if (cmd == "wait.frames")
		{
			int n = args.i32("n", 1);
			if (n <= 0)
			{
				enqueueReply(sock, buildReply(id, true, "{\"waited\":0}"));
				return;
			}
			PendingWait pw;
			pw.sock = sock;
			pw.id = id;
			pw.kind = PendingWait::Frames;
			pw.targetPump = pumpCount + static_cast<uint64_t>(n);
			pw.deadlineMs = nowWallMs() + 60000u;
			waits.push_back(std::move(pw));
			return;
		}
		if (cmd == "wait.until")
		{
			const std::string expr = args.str("expr");
			const int timeoutMs = std::max(1, args.i32("timeoutMs", 15000));
			std::string perr;
			if (evalPredicate(expr, perr))
			{
				enqueueReply(sock, buildReply(id, true, "{\"matched\":true}"));
				return;
			}
			if (!perr.empty())
			{
				enqueueReply(sock, buildReply(id, false, "", perr.c_str()));
				return;
			}
			PendingWait pw;
			pw.sock = sock;
			pw.id = id;
			pw.kind = PendingWait::Until;
			pw.expr = expr;
			pw.deadlineMs = nowWallMs() + static_cast<uint64_t>(timeoutMs);
			waits.push_back(std::move(pw));
			return;
		}
		if (cmd == "capture.png")
		{
			if (serverMode || !TheGlobalData || TheGlobalData->m_headless || !TheMessageStream)
			{
				enqueueReply(sock, buildReply(id, false, "", "capture.png requires a non-headless client"));
				return;
			}
			PendingWait pw;
			pw.sock = sock;
			pw.id = id;
			pw.kind = PendingWait::Screenshot;
			pw.wantPath = args.str("path", "");
			pw.scanDir = std::string(TheGlobalData->getPath_UserData().str()) + "Screenshots";
			pw.beforeFiles = listPngFiles(pw.scanDir);
			pw.deadlineMs = nowWallMs() + 5000u;
			TheMessageStream->appendMessage(GameMessage::MSG_META_TAKE_SCREENSHOT_PNG);
			waits.push_back(std::move(pw));
			return;
		}

		// ---- Server commands ----
		if (cmd == "server.summary")
		{
			if (!serverMode) { enqueueReply(sock, buildReply(id, false, "", "not in dedicated server mode")); return; }
			TestApiServerSummary ss;
			testApiGetServerSummary(serverMgr, ss);
			std::ostringstream os;
			os << "{\"matchStarted\":" << (ss.matchStarted ? "true" : "false")
			   << ",\"inGame\":" << ((TheGameLogic && TheGameLogic->isInGame()) ? "true" : "false")
			   << ",\"overruns\":" << lastServerOverruns
			   << ",\"humanSlotCount\":" << ss.humanSlotCount
			   << ",\"connectedHumanCount\":" << ss.connectedHumanCount
			   << ",\"receivedCmds\":" << ss.receivedCmds
			   << ",\"acceptedCmds\":" << ss.acceptedCmds
			   << ",\"rejectedCmds\":" << ss.rejectedCmds
			   << ",\"pausePhase\":" << ss.pausePhase
			   << ",\"pauseBySlot\":" << ss.pauseBySlot
			   << ",\"slots\":[";
			for (size_t i = 0; i < ss.slots.size(); ++i)
			{
				const auto& s = ss.slots[i];
				if (i > 0) os << ',';
				os << "{\"slotIndex\":" << s.slotIndex
				   << ",\"playerIndex\":" << s.playerIndex
				   << ",\"isHuman\":" << (s.isHuman ? "true" : "false")
				   << ",\"spectator\":" << (s.spectator ? "true" : "false")
				   << ",\"connected\":" << (s.connected ? "true" : "false")
				   << ",\"playerName\":" << jsonEscape(s.playerName)
				   << ",\"snapshotsSent\":" << s.snapshotsSent
				   << ",\"fullSnapshotsSent\":" << s.fullSnapshotsSent
				   << ",\"deltaSnapshotsSent\":" << s.deltaSnapshotsSent
				   << ",\"newestAckedFrame\":" << s.newestAckedFrame
				   << ",\"totalEventsSent\":" << s.totalEventsSent
				   << ",\"pausesUsed\":" << s.pausesUsed << "}";
			}
			os << "]}";
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}
		if (cmd == "server.accepted")
		{
			if (!serverMode) { enqueueReply(sock, buildReply(id, false, "", "not in dedicated server mode")); return; }
			const uint64_t since = static_cast<uint64_t>(std::max<int64_t>(0, args.i64("since", 0)));
			const size_t limit = static_cast<size_t>(std::max<int64_t>(1, args.i64("limit", 256)));
			std::ostringstream os;
			os << "[";
			size_t emitted = 0;
			for (const auto& r : serverCmds)
			{
				if (r.index <= since) continue;
				if (emitted > 0) os << ',';
				os << "{\"index\":" << r.index
				   << ",\"frame\":" << r.frame
				   << ",\"wallMs\":" << r.wallMs
				   << ",\"player\":" << r.player
				   << ",\"msgType\":" << r.msgType
				   << ",\"seq\":" << r.seq
				   << ",\"accepted\":" << (r.accepted ? "true" : "false")
				   << ",\"code\":" << jsonEscape(r.code)
				   << ",\"reason\":" << jsonEscape(r.reason) << "}";
				if (++emitted >= limit) break;
			}
			os << "]";
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}
		if (cmd == "server.objects")
		{
			if (!serverMode) { enqueueReply(sock, buildReply(id, false, "", "not in dedicated server mode")); return; }
			enqueueReply(sock, buildReply(id, true, queryObjects(args)));
			return;
		}
		if (cmd == "server.dropSlot")
		{
			if (!serverMode) { enqueueReply(sock, buildReply(id, false, "", "not in dedicated server mode")); return; }
			const int slot = args.i32("slot", -1);
			const std::string reason = args.str("reason", "dropped by test api");
			const bool dropped = testApiDropServerSlot(serverMgr, slot, reason.c_str());
			std::ostringstream os;
			os << "{\"slot\":" << slot << ",\"dropped\":" << (dropped ? "true" : "false") << "}";
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}

		// TheSuperHackers @feature QA 2026-12-20 Workshop: spawn and drive any unit on the authoritative server so its
		// animations, particles and status looks can be checked on the clients (scripts/workshop.ps1). QA builds only.
		if (cmd.compare(0, 3, "ws.") == 0)
		{
			if (TheGlobalData->m_connectAddr.isNotEmpty() && cmd != "ws.trace" && cmd != "ws.traceGet" && cmd != "ws.heights") { enqueueReply(sock, buildReply(id, false, "", "workshop commands run on the dedicated server or in single player")); return; }
			TheDebugIgnoreReplaySyncErrors = TRUE; // spawned units are not in a replay; do not pause on the mismatch
			std::string err;
			std::ostringstream os;
			if (workshopCommand(cmd, args, os, err))
				enqueueReply(sock, buildReply(id, true, os.str()));
			else
				enqueueReply(sock, buildReply(id, false, "", err.c_str()));
			return;
		}

		if (cmd == "logic.get") // {ids:[..]|owner} on the server, a client or the original
		{
			std::ostringstream os;
			os << "[";
			bool first = true;
			for (Object* o : wsObjects(args)) { os << (first ? "" : ",") << jsonEscape(logicLine(o)); first = false; }
			os << "]";
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}
		if (cmd == "match.log") // {path, every:150} writes logicLine of every object each N frames; works in all three games
		{
			enqueueReply(sock, buildReply(id, matchLogStart(args.str("path"), args.i32("every", 150)), "{}", "cannot open the file"));
			return;
		}
		if (cmd == "match.hot") // where units fight, die or use abilities now: [[id,template,owner,x,y,score],...]
		{
			enqueueReply(sock, buildReply(id, true, matchHot()));
			return;
		}
		if (cmd == "match.fast") // {on} replay as fast as the PC can
		{
			TheWritableGlobalData->m_TiVOFastMode = args.flag("on") ? TRUE : FALSE;
			enqueueReply(sock, buildReply(id, true, "{}"));
			return;
		}
		if (cmd == "logic.enter") // {pairs:[[unit,container],...]} 1 = the mouse offers to enter
		{
			std::string s = "\"";
			if (const JVal* pairs = args.get("pairs"))
				for (const JVal& p : pairs->arr)
				{
					Object* o = p.arr.size() > 1 ? TheGameLogic->findObjectByID(static_cast<ObjectID>(p.arr[0].n)) : nullptr;
					Object* t = o ? TheGameLogic->findObjectByID(static_cast<ObjectID>(p.arr[1].n)) : nullptr;
					s += t && TheActionManager->canEnterObject(o, t, CMD_FROM_PLAYER, CHECK_CAPACITY) ? '1' : '0';
				}
			enqueueReply(sock, buildReply(id, true, s + "\""));
			return;
		}
		if (cmd == "logic.play") // {player:2} a replay window (our stand-in for the original game) becomes that player, whose clicks then count
		{
			Player* p = TheRecorder && TheRecorder->isPlaybackMode() && ThePlayerList ? ThePlayerList->getNthPlayer(args.i32("player", 2)) : nullptr;
			if (!p || !p->getPlayerTemplate() || !TheControlBar) { enqueueReply(sock, buildReply(id, false, "", "only in a replay, with a playing player")); return; }
			rts::changeLocalPlayer(p);
			s_playing = true;
			enqueueReply(sock, buildReply(id, true, "{}"));
			return;
		}
		// {clicks:[[[ids],"CommandButton"],...]} selects and presses the real button, as the mouse does. "queue:0" is the first entry
		// of the production queue (a click cancels it), "build:<Template>",x,y places a building with the selected dozer.
		if (cmd == "logic.click")
		{
			const JVal* clicks = args.get("clicks");
			if (!clicks || clicks->type != JVal::Array || !TheControlBar || !TheInGameUI) { enqueueReply(sock, buildReply(id, false, "", "clicks missing")); return; }
			std::ostringstream os;
			os << "[";
			bool first = true;
			for (const JVal& c : clicks->arr)
			{
				if (c.type != JVal::Array || c.arr.empty()) continue;
				TheInGameUI->deselectAllDrawables();
				GameMessage* sel = TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
				sel->appendBooleanArgument(TRUE);
				for (const JVal& v : c.arr[0].arr)
					if (Object* o = TheGameLogic->findObjectByID(static_cast<ObjectID>(v.n)))
						if (o->getDrawable()) { sel->appendObjectIDArgument(o->getID()); TheInGameUI->selectDrawable(o->getDrawable()); }
				TheControlBar->markUIDirty();
				TheControlBar->update();
				std::ostringstream bar;
				GameWindow* hit = nullptr;
				const std::string want = c.arr.size() > 1 ? c.arr[1].s : std::string();
				for (int i = 0; i < MAX_COMMANDS_PER_SET; ++i)
				{
					GameWindow* bw = TheControlBar->m_commandWindows[i];
					if (!bw || bw->winIsHidden()) continue;
					const CommandButton* cb = static_cast<const CommandButton*>(GadgetButtonGetData(bw));
					if (!cb) continue;
					const bool on = (bw->winGetStatus() & WIN_STATUS_ENABLED) != 0;
					bar << (i + 1) << ':' << cb->getName().str() << ':' << (on ? '1' : '0') << ' ';
					if (!hit && on && !want.empty() && want == cb->getName().str()) hit = bw;
				}
				const int queueSlot = want.rfind("queue:", 0) == 0 ? std::atoi(want.c_str() + 6) : -1;
				if (queueSlot >= 0 && queueSlot < static_cast<int>(MAX_BUILD_QUEUE_BUTTONS))
				{
					GameWindow* q = TheControlBar->m_queueData[queueSlot].control;
					if (q && TheControlBar->m_queueData[queueSlot].type != PRODUCTION_INVALID) hit = q;
				}
				bool placed = false;
				if (want.rfind("build:", 0) == 0 && c.arr.size() > 3)
				{
					if (const ThingTemplate* t = TheThingFactory->findTemplate(AsciiString(want.c_str() + 6), FALSE))
					{
						Coord3D at; at.x = static_cast<Real>(c.arr[2].n); at.y = static_cast<Real>(c.arr[3].n); at.z = TheTerrainLogic->getGroundHeight(at.x, at.y);
						GameMessage* place = TheMessageStream->appendMessage(GameMessage::MSG_DOZER_CONSTRUCT);
						place->appendIntegerArgument(t->getTemplateID());
						place->appendLocationArgument(at);
						place->appendRealArgument(t->getPlacementViewAngle());
						placed = true;
					}
				}
				if (hit) TheControlBar->processCommandUI(hit, GBM_SELECTED);
				os << (first ? "" : ",") << "{\"bar\":" << jsonEscape(bar.str()) << ",\"pressed\":" << (hit || placed ? "true" : "false") << "}";
				first = false;
			}
			os << "]";
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}

		// {id, template, x, y, half?, step?, angle?} asks for every point around x,y whether the dozer may build there: one LegalBuildCode
		// digit per point. The preview of a client and the check of the server must give the same picture.
		if (cmd == "logic.placeMap")
		{
			Object* dozer = TheGameLogic->findObjectByID(static_cast<ObjectID>(args.i32("id", 0)));
			const ThingTemplate* t = TheThingFactory->findTemplate(AsciiString(args.str("template").c_str()), FALSE);
			if (!dozer || !t || !TheBuildAssistant) { enqueueReply(sock, buildReply(id, false, "", "id or template missing")); return; }
			const Real half = static_cast<Real>(args.num("half", 200.0)), step = std::max(5.0f, static_cast<Real>(args.num("step", 10.0)));
			const Real angle = static_cast<Real>(args.num("angle", t->getPlacementViewAngle()));
			std::ostringstream os;
			os << "[";
			for (Real dy = -half; dy <= half; dy += step)
			{
				os << (dy > -half ? ",\"" : "\"");
				for (Real dx = -half; dx <= half; dx += step)
				{
					Coord3D at; at.x = static_cast<Real>(args.num("x", 0.0)) + dx; at.y = static_cast<Real>(args.num("y", 0.0)) + dy; at.z = 0.0f;
					at.z = TheTerrainLogic->getGroundHeight(at.x, at.y);
					os << static_cast<int>(TheBuildAssistant->isLocationLegalToBuild(&at, t, angle, BuildAssistant::USE_QUICK_PATHFIND | BuildAssistant::TERRAIN_RESTRICTIONS |
						BuildAssistant::CLEAR_PATH | BuildAssistant::NO_OBJECT_OVERLAP | BuildAssistant::SHROUD_REVEALED | BuildAssistant::IGNORE_STEALTHED |
						BuildAssistant::FAIL_STEALTHED_WITHOUT_FEEDBACK, dozer, nullptr));
				}
				os << "\"";
			}
			os << "]";
			if (TheTerrainVisual) TheTerrainVisual->removeAllBibs();
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}

		if (cmd == "anim.trace")
		{
			g_animTrace.clear();
			g_animIds.clear();
			g_animSum.clear();
			g_animSumOn = args.flag("sum");
			if (const JVal* ids = args.get("ids")) if (ids->type == JVal::Array) for (const JVal& v : ids->arr) g_animIds.insert(static_cast<uint32_t>(v.n));
			enqueueReply(sock, buildReply(id, true, "{}"));
			return;
		}
		if (cmd == "fx.sum")
		{
			std::ostringstream os;
			os << "{\"list\":\"";
			for (const auto& e : g_qaEffects) os << e.first << "=" << e.second << " ";
			os << "\"}";
			g_qaEffects.clear();
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}
		if (cmd == "anim.sum")
		{
			std::ostringstream os;
			os << "[";
			bool first = true;
			for (const auto& e : g_animSum)
			{
				const AnimSum& s = e.second;
				os << (first ? "" : ",") << "{\"id\":" << e.first << ",\"frames\":" << s.frames << ",\"shots\":" << s.shots << ",\"fire\":[" << s.fire[0] << "," << s.fire[1] << "," << s.fire[2] << "," << s.fire[3] << "," << s.fire[4]
				   << "],\"slide\":" << s.slide << ",\"treadmill\":" << s.treadmill << ",\"anims\":\"";
				for (const auto& a : s.anims) os << (a.first.empty() ? "-" : a.first) << ":" << a.second.starts << ":" << static_cast<int>(a.second.ticks + 0.5f) << ":" << static_cast<int>(a.second.last + 0.5f) << " ";
				os << "\",\"flags\":\"";
				for (const auto& a : s.flags) os << ModelConditionFlags::getNameFromSingleBit(a.first) << "=" << static_cast<int>(a.second.ticks + 0.5f) << "/" << a.second.rises << " ";
				os << "\"}";
				first = false;
			}
			os << "]";
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}
		if (cmd == "anim.get")
		{
			std::ostringstream os;
			os << "[";
			for (size_t i = 0; i < g_animTrace.size(); ++i) os << (i ? "," : "") << g_animTrace[i];
			os << "]";
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}

		// ---- Shared / Client state queries ----
		if (cmd == "state.summary")
		{
			const Player* lp = ThePlayerList ? ThePlayerList->getLocalPlayer() : nullptr;
			const auto& applier = ClientSnapshotApplier::instance();
			const int logicHz = TheFramePacer ? static_cast<int>(TheFramePacer->getActualLogicTimeScaleFps()) : 0;
			const bool paused = TheGameLogic ? (TheGameLogic->isGamePaused() != FALSE) : false;
			const bool frozen = TheFramePacer ? (TheFramePacer->isTimeFrozen() || TheFramePacer->isGameHalted()) : false;
			const bool escOpen = TheInGameUI ? (TheInGameUI->isQuitMenuVisible() != FALSE) : false;
			const bool inGame = TheGameLogic ? (TheGameLogic->isInGame() != FALSE) : false;

			std::ostringstream os;
			os << "{\"inGame\":" << (inGame ? "true" : "false")
			   << ",\"headless\":" << ((TheGlobalData && TheGlobalData->m_headless) ? "true" : "false")
			   << ",\"clientFrame\":" << (TheGameClient ? static_cast<uint32_t>(TheGameClient->getFrame()) : 0u)
			   << ",\"renderFrame\":" << jsonNum(applier.renderFrame())
			   << ",\"logicHz\":" << logicHz
			   << ",\"delayTicks\":" << jsonNum(applier.lastDelayTicks())
			   << ",\"fps\":" << jsonNum(applier.lastFps())
			   << ",\"paused\":" << (paused ? "true" : "false")
			   << ",\"timeFrozen\":" << (frozen ? "true" : "false")
			   << ",\"escMenuOpen\":" << (escOpen ? "true" : "false")
			   << ",\"pendingPlace\":" << ((TheInGameUI && TheInGameUI->getPendingPlaceType()) ? jsonEscape(TheInGameUI->getPendingPlaceType()->getName().str()) : "null")
			   << ",\"localPlayerIndex\":" << (lp ? static_cast<int>(lp->getPlayerIndex()) : -1)
			   << ",\"side\":" << (lp ? jsonEscape(lp->getSide().str()) : "null")
			   << ",\"money\":" << ((lp && lp->getMoney()) ? static_cast<uint32_t>(lp->getMoney()->countMoney()) : 0u)
			   << ",\"powerProduced\":" << ((lp && lp->getEnergy()) ? static_cast<int>(lp->getEnergy()->getProduction()) : 0)
			   << ",\"powerConsumed\":" << ((lp && lp->getEnergy()) ? static_cast<int>(lp->getEnergy()->getConsumption()) : 0)
			   << ",\"rank\":" << (lp ? static_cast<int>(lp->getRankLevel()) : 0)
			   << ",\"skillPoints\":" << (lp ? static_cast<int>(lp->getSkillPoints()) : 0)
			   << ",\"sciencePurchasePoints\":" << (lp ? static_cast<int>(lp->getSciencePurchasePoints()) : 0)
			   << ",\"connected\":" << ((TheNetClient && TheNetClient->isConnected()) ? "true" : "false")
			   << ",\"handshakeAccepted\":" << ((TheNetClient && TheNetClient->isHandshakeAccepted()) ? "true" : "false")
			   << ",\"matchStarted\":" << ((TheNetClient && TheNetClient->isMatchStarted()) ? "true" : "false")
			   << ",\"mapLoaded\":" << ((TheNetClient && TheNetClient->isMapLoaded()) ? "true" : "false")
			   << ",\"assignedSlot\":" << (TheNetClient ? static_cast<int>(TheNetClient->assignedSlot()) : -1)
			   << ",\"realPlayerIndex\":" << (TheNetClient ? static_cast<int>(TheNetClient->realPlayerIndex()) : -1)
			   << ",\"snapsReceived\":" << (TheNetClient ? TheNetClient->snapsReceived() : 0u)
			   << ",\"hashChecks\":" << (TheNetClient ? TheNetClient->hashChecks() : 0u)
			   << ",\"hashMismatches\":" << (TheNetClient ? TheNetClient->hashMismatches() : 0u)
			   << ",\"resyncs\":" << (TheNetClient ? TheNetClient->resyncRequests() : 0u)
			   << ",\"decodeErrors\":" << (TheNetClient ? TheNetClient->decodeErrors() : 0u)
			   << ",\"sentCmds\":" << (TheNetClient ? TheNetClient->sentCmdCount() : 0u)
			   << ",\"rejects\":" << (TheNetClient ? TheNetClient->rejectCount() : 0u)
			   << ",\"netPausePhase\":" << (TheNetClient ? static_cast<int>(TheNetClient->pauseState().phase) : 0)
			   << ",\"netPauseBy\":" << (TheNetClient ? jsonEscape(TheNetClient->pauseState().byName) : "null")
			   << ",\"netPausesLeft\":" << (TheNetClient ? static_cast<int>(TheNetClient->pauseState().pausesLeft) : -1)
			   << ",\"netPauseNotice\":" << (TheNetClient ? static_cast<int>(TheNetClient->pauseState().notice) : 0)
			   << ",\"netMatchOutcome\":" << (TheNetClient ? static_cast<int>(TheNetClient->matchResult().outcome) : 0)
			   << ",\"proxyCount\":" << applier.proxyCount()
			   << ",\"players\":[";
			if (ThePlayerList)
			{
				bool fp = true;
				for (Int pi = 0; pi < ThePlayerList->getPlayerCount(); ++pi)
				{
					const Player* p = ThePlayerList->getNthPlayer(pi);
					if (!p || !p->isPlayableSide()) continue;
					if (!fp) os << ',';
					fp = false;
					os << "{\"index\":" << static_cast<int>(p->getPlayerIndex())
					   << ",\"side\":" << jsonEscape(p->getSide().str())
					   << ",\"money\":" << (p->getMoney() ? static_cast<uint32_t>(p->getMoney()->countMoney()) : 0u)
					   << ",\"powerProduced\":" << (p->getEnergy() ? static_cast<int>(p->getEnergy()->getProduction()) : 0)
					   << ",\"powerConsumed\":" << (p->getEnergy() ? static_cast<int>(p->getEnergy()->getConsumption()) : 0)
					   << ",\"rank\":" << static_cast<int>(p->getRankLevel())
					   << ",\"skillPoints\":" << static_cast<int>(p->getSkillPoints()) << "}";
				}
			}
			os << "]}";
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}
		if (cmd == "selection.get")
		{
			std::ostringstream os;
			os << "[";
			bool first = true;
			if (TheInGameUI)
			{
				if (const DrawableList* dl = TheInGameUI->getAllSelectedDrawables())
				{
					for (const Drawable* d : *dl)
					{
						if (!d) continue;
						const Object* obj = d->getObject();
						const ThingTemplate* t = obj ? obj->getTemplate() : d->getTemplate();
						if (!first) os << ',';
						first = false;
						os << "{\"id\":" << (obj ? static_cast<uint32_t>(obj->getID()) : 0u)
						   << ",\"drawableId\":" << static_cast<uint32_t>(d->getID())
						   << ",\"template\":" << jsonEscape(t ? t->getName().str() : "") << "}";
					}
				}
			}
			os << "]";
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}
		if (cmd == "objects.list")
		{
			enqueueReply(sock, buildReply(id, true, queryObjects(args)));
			return;
		}
		if (cmd == "commandBar.get")
		{
			std::ostringstream os;
			if (!TheControlBar)
			{
				enqueueReply(sock, buildReply(id, false, "", "TheControlBar is null"));
				return;
			}
			Object* ctxObj = (TheControlBar->m_currentSelectedDrawable)
				? TheControlBar->m_currentSelectedDrawable->getObject()
				: nullptr;
			GameWindow* cmdParent = TheControlBar->m_contextParent[CP_COMMAND];
			os << "{\"context\":" << jsonEscape(contextName(TheControlBar->m_currContext))
			   << ",\"contextObjectId\":" << (ctxObj ? static_cast<int64_t>(ctxObj->getID()) : -1)
			   << ",\"contextTemplate\":" << ((ctxObj && ctxObj->getTemplate()) ? jsonEscape(ctxObj->getTemplate()->getName().str()) : "null")
			   << ",\"uiDirty\":" << (TheControlBar->m_UIDirty ? "true" : "false")
			   << ",\"commandParentHidden\":" << ((!cmdParent || cmdParent->winIsHidden()) ? "true" : "false")
			   << ",\"buttons\":[";
			bool first = true;
			for (int i = 0; i < MAX_COMMANDS_PER_SET; ++i)
			{
				GameWindow* bw = TheControlBar->m_commandWindows[i];
				if (!bw) continue;
				const CommandButton* cb = static_cast<const CommandButton*>(GadgetButtonGetData(bw));
				if (!cb && bw->winIsHidden()) continue;
				Int sx = 0, sy = 0, sw = 0, sh = 0;
				bw->winGetScreenPosition(&sx, &sy);
				bw->winGetSize(&sw, &sh);
				const int cx = sx + sw / 2;
				const int cy = sy + sh / 2;
				const UnsignedInt st = bw->winGetStatus();
				const bool hidden = (bw->winIsHidden() != FALSE) || (!cmdParent || cmdParent->winIsHidden() != FALSE);
				const bool enabled = (st & WIN_STATUS_ENABLED) != 0;
				const HitInfo hi = runHitTest(cx, cy);
				const bool isHitTestable = !hidden && (hi.win == bw) && (hi.target == "ui");
				CommandAvailability avail = COMMAND_HIDDEN;
				if (cb && ctxObj)
					avail = TheControlBar->getCommandAvailability(cb, ctxObj, bw, nullptr, TRUE);

				if (!first) os << ',';
				first = false;
				os << "{\"index\":" << i
				   << ",\"window\":" << jsonEscape(windowName(bw))
				   << ",\"commandButton\":" << (cb ? jsonEscape(cb->getName().str()) : "null")
				   << ",\"rect\":{\"x\":" << sx << ",\"y\":" << sy << ",\"w\":" << sw << ",\"h\":" << sh << "}"
				   << ",\"center\":{\"x\":" << cx << ",\"y\":" << cy << "}"
				   << ",\"enabled\":" << (enabled ? "true" : "false")
				   << ",\"hidden\":" << (hidden ? "true" : "false")
				   << ",\"notReady\":" << ((st & WIN_STATUS_NOT_READY) != 0 ? "true" : "false")
				   << ",\"availability\":" << jsonEscape(availabilityName(avail))
				   << ",\"hitWindow\":" << (hi.win ? jsonEscape(hi.name) : "null")
				   << ",\"hitTarget\":" << jsonEscape(hi.target)
				   << ",\"isHitTestable\":" << (isHitTestable ? "true" : "false") << "}";
			}
			os << "]}";
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}
		if (cmd == "ui.hitTest")
		{
			const int x = args.i32("x", 0);
			const int y = args.i32("y", 0);
			const HitInfo hi = runHitTest(x, y);
			enqueueReply(sock, buildReply(id, true, formatHitInfo(hi, x, y)));
			return;
		}
		if (cmd == "ui.windows")
		{
			std::ostringstream os;
			os << "{\"quitMenuOpen\":" << ((TheInGameUI && TheInGameUI->isQuitMenuVisible()) ? "true" : "false")
			   << ",\"windows\":[";
			bool first = true;
			if (TheWindowManager && !TheWindowManager->isDummy())
			{
				for (GameWindow* w = TheWindowManager->winGetWindowList(); w != nullptr; w = w->winGetNext())
				{
					if (w->winIsHidden()) continue;
					Int sx = 0, sy = 0, sw = 0, sh = 0;
					w->winGetScreenPosition(&sx, &sy);
					w->winGetSize(&sw, &sh);
					if (!first) os << ',';
					first = false;
					os << "{\"name\":" << jsonEscape(windowName(w))
					   << ",\"flags\":" << static_cast<uint32_t>(w->winGetStatus())
					   << ",\"rect\":{\"x\":" << sx << ",\"y\":" << sy << ",\"w\":" << sw << ",\"h\":" << sh << "}}";
				}
			}
			os << "]}";
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}
		if (cmd == "messages.recent")
		{
			const uint64_t since = static_cast<uint64_t>(std::max<int64_t>(0, args.i64("since", 0)));
			const size_t limit = static_cast<size_t>(std::max<int64_t>(1, args.i64("limit", 128)));
			std::ostringstream os;
			os << "{\"emitted\":[";
			size_t n = 0;
			for (const auto& r : localMsgs)
			{
				if (r.index <= since) continue;
				if (n > 0) os << ',';
				os << "{\"index\":" << r.index << ",\"frame\":" << r.frame << ",\"wallMs\":" << r.wallMs
				   << ",\"msgType\":" << r.msgType << ",\"args\":" << jsonEscape(r.args) << "}";
				if (++n >= limit) break;
			}
			os << "],\"sent\":[";
			n = 0;
			for (const auto& r : sentCmds)
			{
				if (r.index <= since) continue;
				if (n > 0) os << ',';
				os << "{\"index\":" << r.index << ",\"frame\":" << r.frame << ",\"wallMs\":" << r.wallMs
				   << ",\"seq\":" << r.seq << ",\"msgType\":" << r.msgType << ",\"args\":" << jsonEscape(r.args) << "}";
				if (++n >= limit) break;
			}
			os << "]}";
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}
		if (cmd == "render.stats")
		{
			Display::RenderPresentStats rs{};
			if (TheDisplay) TheDisplay->getRenderPresentStats(rs);
			char d3dPath[MAX_PATH] = {};
			if (HMODULE hm = ::GetModuleHandleA("d3d8.dll"))
				::GetModuleFileNameA(hm, d3dPath, MAX_PATH);
			const std::string d3dStr(d3dPath);
			const std::string d3dUp = toUpper(d3dStr);
			const bool thirdParty = !d3dStr.empty() && d3dUp.find("\\WINDOWS\\") == std::string::npos;
			char coopHex[16];
			std::snprintf(coopHex, sizeof(coopHex), "0x%08lX", static_cast<unsigned long>(rs.lastCoopLevel));

			std::ostringstream os;
			os << "{\"presented\":" << static_cast<uint32_t>(rs.presentedFrames)
			   << ",\"lastPresentWallMs\":" << rs.lastPresentWallMs
			   << ",\"beginRenderFailures\":" << static_cast<uint32_t>(rs.beginRenderFailures)
			   << ",\"devicePresent\":" << (rs.devicePresent ? "true" : "false")
			   << ",\"deviceLost\":" << (rs.deviceLost ? "true" : "false")
			   << ",\"couldRender\":" << (rs.couldRender ? "true" : "false")
			   << ",\"coopLevel\":" << jsonEscape(coopHex)
			   << ",\"minimized\":" << (rs.minimized ? "true" : "false")
			   << ",\"width\":" << rs.width
			   << ",\"height\":" << rs.height
			   << ",\"d3d8Module\":" << (d3dStr.empty() ? "null" : jsonEscape(d3dStr))
			   << ",\"thirdPartyD3d8\":" << (thirdParty ? "true" : "false")
			   << ",\"timeScale\":" << TheFramePacer->getActualLogicTimeScaleOverFpsRatio()
			   << ",\"logicFps\":" << TheFramePacer->getActualLogicTimeScaleFps()
			   << ",\"updateFps\":" << TheFramePacer->getUpdateFps() << "}";
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}
		if (cmd == "eva.recent" || cmd == "text.recent")
		{
			const uint64_t since = static_cast<uint64_t>(std::max<int64_t>(0, args.i64("since", 0)));
			const size_t limit = static_cast<size_t>(std::max<int64_t>(1, args.i64("limit", 128)));
			const auto& ring = (cmd == "eva.recent") ? evas : texts;
			std::ostringstream os;
			os << "[";
			size_t n = 0;
			for (const auto& r : ring)
			{
				if (r.index <= since) continue;
				if (n > 0) os << ',';
				os << "{\"index\":" << r.index << ",\"frame\":" << r.frame << ",\"wallMs\":" << r.wallMs
				   << ",\"text\":" << jsonEscape(r.text) << "}";
				if (++n >= limit) break;
			}
			os << "]";
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}

		// ---- Input injection ----
		if (cmd == "mouse.move")
		{
			const int x = args.i32("x", 0);
			const int y = args.i32("y", 0);
			if (!injectMouse(WM_MOUSEMOVE, 0, x, y))
			{
				enqueueReply(sock, buildReply(id, false, "", "Win32Mouse unavailable (headless mode)"));
				return;
			}
			std::ostringstream os;
			os << "{\"x\":" << x << ",\"y\":" << y << "}";
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}
		if (cmd == "mouse.click")
		{
			const int x = args.i32("x", 0);
			const int y = args.i32("y", 0);
			const std::string button = args.str("button", "left");
			const int holdMs = args.i32("holdMs", 0);
			const bool moveFirst = args.flag("moveFirst", true);
			std::string err;
			if (!doMouseClick(x, y, button, holdMs, moveFirst, err))
			{
				enqueueReply(sock, buildReply(id, false, "", err.c_str()));
				return;
			}
			std::ostringstream os;
			os << "{\"x\":" << x << ",\"y\":" << y << ",\"button\":" << jsonEscape(button) << "}";
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}
		if (cmd == "mouse.drag")
		{
			const int x1 = args.i32("x1", 0), y1 = args.i32("y1", 0);
			const int x2 = args.i32("x2", 0), y2 = args.i32("y2", 0);
			const std::string button = args.str("button", "left");
			unsigned int downMsg = WM_LBUTTONDOWN, upMsg = WM_LBUTTONUP, wp = MK_LBUTTON;
			if (toUpper(button) == "RIGHT") { downMsg = WM_RBUTTONDOWN; upMsg = WM_RBUTTONUP; wp = MK_RBUTTON; }
			if (!injectMouse(WM_MOUSEMOVE, 0, x1, y1) || !injectMouse(downMsg, wp, x1, y1))
			{
				enqueueReply(sock, buildReply(id, false, "", "Win32Mouse unavailable (headless mode)"));
				return;
			}
			scheduleMouse(pumpCount + 1, 0, WM_MOUSEMOVE, wp, (x1 + x2) / 2, (y1 + y2) / 2);
			scheduleMouse(pumpCount + 2, 0, WM_MOUSEMOVE, wp, x2, y2);
			scheduleMouse(pumpCount + 2, 0, upMsg, 0, x2, y2);
			enqueueReply(sock, buildReply(id, true, "{\"dragging\":true}"));
			return;
		}
		if (cmd == "key.press")
		{
			if (!TheKeyboard)
			{
				enqueueReply(sock, buildReply(id, false, "", "TheKeyboard unavailable (headless mode)"));
				return;
			}
			const std::string spec = args.str("key");
			std::vector<std::string> parts;
			std::stringstream ss(spec);
			std::string tok;
			while (std::getline(ss, tok, '+')) parts.push_back(toUpper(trim(tok)));
			if (parts.empty())
			{
				enqueueReply(sock, buildReply(id, false, "", "empty key"));
				return;
			}
			std::vector<KeyDefType> mods;
			for (size_t i = 0; i + 1 < parts.size(); ++i)
			{
				if (parts[i] == "CTRL" || parts[i] == "CONTROL") mods.push_back(KEY_LCTRL);
				else if (parts[i] == "SHIFT") mods.push_back(KEY_LSHIFT);
				else if (parts[i] == "ALT") mods.push_back(KEY_LALT);
				else
				{
					enqueueReply(sock, buildReply(id, false, "", ("unknown modifier: " + parts[i]).c_str()));
					return;
				}
			}
			KeyDefType mainKey = KEY_NONE;
			if (!parseKeyDef(parts.back(), mainKey))
			{
				enqueueReply(sock, buildReply(id, false, "", ("unknown key: " + parts.back()).c_str()));
				return;
			}
			for (KeyDefType m : mods) TheKeyboard->enqueueTestKey(m, KEY_STATE_DOWN);
			TheKeyboard->enqueueTestKey(mainKey, KEY_STATE_DOWN);
			scheduleKey(pumpCount + 1, mainKey, KEY_STATE_UP);
			for (auto it = mods.rbegin(); it != mods.rend(); ++it) scheduleKey(pumpCount + 1, *it, KEY_STATE_UP);
			std::ostringstream os;
			os << "{\"key\":" << jsonEscape(spec) << ",\"code\":" << static_cast<int>(mainKey) << "}";
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}
		if (cmd == "ui.click")
		{
			if (!TheWindowManager || TheWindowManager->isDummy())
			{
				enqueueReply(sock, buildReply(id, false, "", "GameWindowManager unavailable (headless mode)"));
				return;
			}
			const std::string wantWin = args.str("window");
			const std::string wantCb = args.str("commandButton");
			GameWindow* target = nullptr;
			if (!wantCb.empty() && TheControlBar)
			{
				for (int i = 0; i < MAX_COMMANDS_PER_SET; ++i)
				{
					GameWindow* bw = TheControlBar->m_commandWindows[i];
					if (!bw || bw->winIsHidden()) continue;
					const CommandButton* cb = static_cast<const CommandButton*>(GadgetButtonGetData(bw));
					if (cb && iequals(cb->getName().str(), wantCb))
					{
						target = bw;
						break;
					}
				}
			}
			else if (!wantWin.empty())
			{
				target = TheWindowManager->winGetWindowFromId(nullptr, TheNameKeyGenerator->nameToKey(wantWin.c_str()));
				if (!target) target = findWindowByNameRecursive(TheWindowManager->winGetWindowList(), wantWin);
			}
			if (!target)
			{
				enqueueReply(sock, buildReply(id, false, "", "UI window/commandButton not found"));
				return;
			}
			Int sx = 0, sy = 0, sw = 0, sh = 0;
			target->winGetScreenPosition(&sx, &sy);
			target->winGetSize(&sw, &sh);
			const int cx = sx + sw / 2;
			const int cy = sy + sh / 2;
			const HitInfo hi = runHitTest(cx, cy);
			std::string err;
			if (!doMouseClick(cx, cy, args.str("button", "left"), args.i32("holdMs", 0), true, err))
			{
				enqueueReply(sock, buildReply(id, false, "", err.c_str()));
				return;
			}
			std::ostringstream os;
			os << "{\"window\":" << jsonEscape(windowName(target))
			   << ",\"x\":" << cx << ",\"y\":" << cy
			   << ",\"hitTest\":" << formatHitInfo(hi, cx, cy) << "}";
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}
		if (cmd == "camera.lookAt")
		{
			if (!TheTacticalView)
			{
				enqueueReply(sock, buildReply(id, false, "", "TheTacticalView is null"));
				return;
			}
			Coord3D pos{ 0.0f, 0.0f, 0.0f };
			if (args.has("objectId"))
			{
				const uint32_t oid = static_cast<uint32_t>(args.i64("objectId", 0));
				const Object* obj = TheGameLogic ? TheGameLogic->findObjectByID(static_cast<ObjectID>(oid)) : nullptr;
				if (!obj || !obj->getPosition())
				{
					enqueueReply(sock, buildReply(id, false, "", "objectId not found"));
					return;
				}
				pos = *obj->getPosition();
			}
			else
			{
				pos.x = static_cast<Real>(args.num("x", 0.0));
				pos.y = static_cast<Real>(args.num("y", 0.0));
				pos.z = static_cast<Real>(args.num("z", 0.0));
			}
			TheTacticalView->lookAt(&pos);
			std::ostringstream os;
			os << "{\"x\":" << jsonNum(pos.x) << ",\"y\":" << jsonNum(pos.y) << ",\"z\":" << jsonNum(pos.z) << "}";
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}
		if (cmd == "world.click")
		{
			if (!TheTacticalView)
			{
				enqueueReply(sock, buildReply(id, false, "", "TheTacticalView is null"));
				return;
			}
			Coord3D world{ 0.0f, 0.0f, 0.0f };
			if (args.has("objectId"))
			{
				const uint32_t oid = static_cast<uint32_t>(args.i64("objectId", 0));
				const Object* obj = TheGameLogic ? TheGameLogic->findObjectByID(static_cast<ObjectID>(oid)) : nullptr;
				if (!obj || !obj->getPosition())
				{
					enqueueReply(sock, buildReply(id, false, "", "objectId not found"));
					return;
				}
				world = *obj->getPosition();
			}
			else
			{
				world.x = static_cast<Real>(args.num("x", 0.0));
				world.y = static_cast<Real>(args.num("y", 0.0));
				world.z = static_cast<Real>(args.num("z", 0.0));
			}
			if (args.flag("lookAt", false))
				TheTacticalView->lookAt(&world);

			ICoord2D screen{ 0, 0 };
			const View::WorldToScreenReturn wts = TheTacticalView->worldToScreenTriReturn(&world, &screen);
			if (wts != View::WTS_INSIDE_FRUSTUM)
			{
				std::ostringstream os;
				os << "world point outside view frustum (screen=" << screen.x << "," << screen.y << ")";
				enqueueReply(sock, buildReply(id, false, "", os.str().c_str()));
				return;
			}
			const HitInfo hi = runHitTest(screen.x, screen.y);
			std::string err;
			if (!doMouseClick(screen.x, screen.y, args.str("button", "left"), args.i32("holdMs", 0), true, err))
			{
				enqueueReply(sock, buildReply(id, false, "", err.c_str()));
				return;
			}
			std::ostringstream os;
			os << "{\"world\":{\"x\":" << jsonNum(world.x) << ",\"y\":" << jsonNum(world.y) << ",\"z\":" << jsonNum(world.z) << "}"
			   << ",\"screen\":{\"x\":" << screen.x << ",\"y\":" << screen.y << "}"
			   << ",\"hitTest\":" << formatHitInfo(hi, screen.x, screen.y) << "}";
			enqueueReply(sock, buildReply(id, true, os.str()));
			return;
		}

		enqueueReply(sock, buildReply(id, false, "", ("unknown command: " + cmd).c_str()));
	}
};

TestApi& TestApi::instance()
{
	static TestApi s_inst;
	return s_inst;
}

TestApi::TestApi() : m_impl(std::make_unique<Impl>()) {}

TestApi::~TestApi()
{
	stop();
}

bool TestApi::start(int port, const char* token, bool serverMode, NetServerManager* serverMgr)
{
	stop();
	if (port < 1 || port > 65535)
		return false;

	WSADATA wsa{};
	if (::WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
		return false;
	m_impl->wsaStarted = true;

	SOCKET s = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (s == INVALID_SOCKET)
	{
		stop();
		return false;
	}

	int yes = 1;
	::setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&yes), sizeof(yes));

	sockaddr_in addr{};
	addr.sin_family = AF_INET;
	addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK); // Strictly 127.0.0.1 only!
	addr.sin_port = htons(static_cast<unsigned short>(port));
	if (::bind(s, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR ||
		::listen(s, 8) == SOCKET_ERROR)
	{
		::closesocket(s);
		stop();
		return false;
	}

	u_long nb = 1;
	::ioctlsocket(s, FIONBIO, &nb);

	m_impl->listenSock = s;
	m_impl->port = port;
	m_impl->token = token ? token : "";
	m_impl->serverMode = serverMode;
	m_impl->serverMgr = serverMgr;
	m_impl->pumpCount = 0;
	m_active = true;

	std::printf("[TestApi] Listening on 127.0.0.1:%d (mode=%s, token=%s, %s)\n",
		port, serverMode ? "server" : "client", m_impl->token.empty() ? "none" : "set", kTestApiBuildMarker);
	std::fflush(stdout);
	return true;
}

void TestApi::stop()
{
	if (!m_impl)
		return;
	m_active = false;
	for (auto& c : m_impl->clients)
	{
		if (c.sock != INVALID_SOCKET)
			::closesocket(c.sock);
	}
	m_impl->clients.clear();
	m_impl->scheduled.clear();
	m_impl->waits.clear();
	if (m_impl->listenSock != INVALID_SOCKET)
	{
		::closesocket(m_impl->listenSock);
		m_impl->listenSock = INVALID_SOCKET;
	}
	m_impl->serverMgr = nullptr;
	if (m_impl->wsaStarted)
	{
		::WSACleanup();
		m_impl->wsaStarted = false;
	}
}

void TestApi::pump(uint32_t serverOverruns)
{
	if (!m_active || !m_impl)
		return;

	Impl& d = *m_impl;
	++d.pumpCount;
	wsTraceTick();
	if (TheGlobalData->m_connectAddr.isEmpty()) auditTick();
	animTraceTick();
	matchLogTick();
	d.lastServerOverruns = serverOverruns;
	const uint64_t now = nowWallMs();

	// 1. Accept any incoming loopback clients.
	for (;;)
	{
		SOCKET cs = ::accept(d.listenSock, nullptr, nullptr);
		if (cs == INVALID_SOCKET)
			break;
		u_long nb = 1;
		::ioctlsocket(cs, FIONBIO, &nb);
		int nodelay = 1;
		::setsockopt(cs, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&nodelay), sizeof(nodelay));
		Impl::ClientConn cc;
		cc.sock = cs;
		d.clients.push_back(std::move(cc));
	}

	// 2. Drain scheduled multi-frame input events due on this pump.
	for (auto it = d.scheduled.begin(); it != d.scheduled.end(); )
	{
		if (d.pumpCount >= it->duePump && now >= it->dueWallMs)
		{
			if (it->kind == Impl::ScheduledAction::Mouse)
				d.injectMouse(it->mouseMsg, it->mouseWParam, it->mx, it->my);
			else if (it->kind == Impl::ScheduledAction::Key && TheKeyboard)
				TheKeyboard->enqueueTestKey(it->key, it->keyState);
			it = d.scheduled.erase(it);
		}
		else
		{
			++it;
		}
	}

	// 3. Evaluate pending waits (wait.frames / wait.until / capture.png).
	for (auto it = d.waits.begin(); it != d.waits.end(); )
	{
		bool done = false;
		if (it->kind == Impl::PendingWait::Frames)
		{
			if (d.pumpCount >= it->targetPump)
			{
				d.enqueueReply(it->sock, buildReply(it->id, true, "{\"waited\":true}"));
				done = true;
			}
		}
		else if (it->kind == Impl::PendingWait::Until)
		{
			std::string perr;
			if (d.evalPredicate(it->expr, perr))
			{
				d.enqueueReply(it->sock, buildReply(it->id, true, "{\"matched\":true}"));
				done = true;
			}
			else if (!perr.empty())
			{
				d.enqueueReply(it->sock, buildReply(it->id, false, "", perr.c_str()));
				done = true;
			}
		}
		else if (it->kind == Impl::PendingWait::Screenshot)
		{
			auto after = listPngFiles(it->scanDir);
			std::string created;
			for (const auto& f : after)
			{
				if (it->beforeFiles.find(f) == it->beforeFiles.end())
				{
					created = f;
					break;
				}
			}
			if (!created.empty())
			{
				std::string finalPath = created;
				if (!it->wantPath.empty() && ::CopyFileA(created.c_str(), it->wantPath.c_str(), FALSE))
					finalPath = it->wantPath;
				std::ostringstream os;
				os << "{\"path\":" << jsonEscape(finalPath) << ",\"sourcePath\":" << jsonEscape(created) << "}";
				d.enqueueReply(it->sock, buildReply(it->id, true, os.str()));
				done = true;
			}
		}

		if (!done && now >= it->deadlineMs)
		{
			d.enqueueReply(it->sock, buildReply(it->id, false, "", "wait timed out"));
			done = true;
		}

		if (done)
			it = d.waits.erase(it);
		else
			++it;
	}

	// 4. Read and dispatch NDJSON lines from clients.
	char buf[4096];
	for (auto& c : d.clients)
	{
		if (c.dead) continue;
		for (;;)
		{
			const int got = ::recv(c.sock, buf, sizeof(buf), 0);
			if (got > 0)
			{
				c.inBuf.append(buf, static_cast<size_t>(got));
				if (c.inBuf.size() > 1024u * 1024u)
				{
					c.dead = true;
					break;
				}
			}
			else if (got == 0)
			{
				c.dead = true;
				break;
			}
			else
			{
				if (::WSAGetLastError() != WSAEWOULDBLOCK)
					c.dead = true;
				break;
			}
		}
		size_t nl;
		while (!c.dead && (nl = c.inBuf.find('\n')) != std::string::npos)
		{
			std::string line = c.inBuf.substr(0, nl);
			c.inBuf.erase(0, nl + 1);
			if (!trim(line).empty())
				d.handleRequest(c.sock, line);
		}
	}

	// 5. Flush outgoing buffers and reap closed sockets.
	for (auto it = d.clients.begin(); it != d.clients.end(); )
	{
		while (!it->dead && !it->outBuf.empty())
		{
			const int sent = ::send(it->sock, it->outBuf.data(), static_cast<int>(it->outBuf.size()), 0);
			if (sent > 0)
			{
				it->outBuf.erase(0, static_cast<size_t>(sent));
			}
			else
			{
				if (::WSAGetLastError() != WSAEWOULDBLOCK)
					it->dead = true;
				break;
			}
		}
		if (it->dead)
		{
			const SOCKET deadSock = it->sock;
			::closesocket(deadSock);
			d.waits.erase(std::remove_if(d.waits.begin(), d.waits.end(),
				[deadSock](const Impl::PendingWait& pw) { return pw.sock == deadSock; }), d.waits.end());
			it = d.clients.erase(it);
		}
		else
		{
			++it;
		}
	}
}

void TestApi::recordLocalMessage(uint32_t frame, uint16_t msgType, const std::string& argsSummary)
{
	if (!m_active || !m_impl) return;
	if (m_impl->localMsgs.size() >= Impl::MAX_RING) m_impl->localMsgs.pop_front();
	m_impl->localMsgs.push_back({ m_impl->nextLocalMsgIdx++, frame, nowWallMs(), 0u, msgType, argsSummary });
}

void TestApi::recordSentCmd(uint32_t frame, uint32_t seq, uint16_t msgType, const std::string& argsSummary)
{
	if (!m_active || !m_impl) return;
	if (m_impl->sentCmds.size() >= Impl::MAX_RING) m_impl->sentCmds.pop_front();
	m_impl->sentCmds.push_back({ m_impl->nextSentCmdIdx++, frame, nowWallMs(), seq, msgType, argsSummary });
}

void TestApi::recordEva(uint32_t frame, const char* name)
{
	if (!m_active || !m_impl || !name || !name[0]) return;
	if (m_impl->evas.size() >= Impl::MAX_RING) m_impl->evas.pop_front();
	m_impl->evas.push_back({ m_impl->nextEvaIdx++, frame, nowWallMs(), name });
}

void TestApi::recordText(uint32_t frame, const char* text)
{
	if (!m_active || !m_impl || !text || !text[0]) return;
	if (m_impl->texts.size() >= Impl::MAX_RING) m_impl->texts.pop_front();
	m_impl->texts.push_back({ m_impl->nextTextIdx++, frame, nowWallMs(), text });
}

void TestApi::recordServerCmd(uint32_t frame, int player, uint16_t msgType, uint32_t seq, bool accepted, const char* code, const char* reason)
{
	if (!m_active || !m_impl) return;
	if (m_impl->serverCmds.size() >= Impl::MAX_RING) m_impl->serverCmds.pop_front();
	m_impl->serverCmds.push_back({
		m_impl->nextServerCmdIdx++, frame, nowWallMs(), player, msgType, seq, accepted,
		code ? code : "", reason ? reason : ""
	});
}

} // namespace Net

namespace Net { void qaCountEffect(const char* prefix, const char* name) { if (g_qaEffects.size() < 5000u) ++g_qaEffects[std::string(prefix) + name]; } }

#endif // RTS_HAS_NETCODE && RTS_TEST_API
