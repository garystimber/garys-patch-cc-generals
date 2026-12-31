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

#pragma once

#include "GameNetwork/Net/SnapshotCodec.h"

class CommandButton;
class Object;

namespace Net
{

// Server: what game logic decided about the object. forOwner: also what only its owner may know.
void readControlState(const Object* obj, bool forOwner, NetControl& out);

// Client: put it on the proxy without running game logic. old: what the proxy shows now, null for a new one.
// Returns true when the command bar has to be filled again.
bool showControlState(Object* obj, const NetControl& c, const NetControl* old, bool own);

// Client: 0 = nothing to say, 1 = the object cannot do it now, 2 = switched on.
int controlButtonState(const Object* obj, const NetControl& c, const CommandButton* button);
bool controlParkingFull(const Object* obj, const NetControl& c);

} // namespace Net
