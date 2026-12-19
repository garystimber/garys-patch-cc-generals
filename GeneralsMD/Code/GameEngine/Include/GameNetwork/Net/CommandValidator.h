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
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**	
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#pragma once

// TheSuperHackers @feature S2-05 Server-side CommandValidator v1.

#include "GameNetwork/Net/NetProtocol.h"

#include <string>
#include <unordered_map>

namespace Net
{

struct ValidationResult
{
	bool         accepted = false;
	RejectReason reasonCode = RejectReason::None;
	std::string  reason;
	UserCmd      sanitizedCmd;
};

class CommandValidator
{
public:
	static constexpr double RATE_LIMIT_CMDS_PER_SEC = 60.0;
	static constexpr double RATE_LIMIT_BURST        = 120.0;
	static constexpr float  MAP_EXTENT_MARGIN       = 64.0f;
	static constexpr size_t MAX_BEACON_TEXT_CHARS   = 64;

	CommandValidator() = default;

	void reset();

	// Validate an incoming UserCmd for an authenticated playerIndex at monotonic timestamp nowSec.
	ValidationResult validate(int playerIndex, const UserCmd& cmd, double nowSec);

private:
	struct TokenBucket
	{
		double tokens = RATE_LIMIT_BURST;
		double lastUpdateSec = 0.0;
		bool   initialized = false;
	};

	bool consumeRateToken(int playerIndex, double nowSec);

	std::unordered_map<int, TokenBucket> m_buckets;
};

} // namespace Net
