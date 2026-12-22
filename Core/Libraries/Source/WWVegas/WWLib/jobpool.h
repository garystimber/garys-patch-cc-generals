/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

// TheSuperHackers @performance 2026-12-22 A small persistent thread pool for splitting one loop over the CPU cores.
//
// The calling thread takes part in the work and returns when every item is done, so callers stay sequential code.
// Work functions must only write to memory of their own items. They must not touch the D3D device, reference counts,
// or lazily filled caches. Call it from the main thread only. Set ZH_THREADS=1 to run everything on the main thread.

namespace JobPool
{
	// Handles the items [begin, end).
	typedef void (*WorkFunc)(void *context, int begin, int end);

	// Threads that share the work, the calling thread included. Never less than 1.
	int Get_Thread_Count();

	// Splits count items into pieces of up to grain items.
	void Parallel_For(int count, int grain, WorkFunc work, void *context);
}
