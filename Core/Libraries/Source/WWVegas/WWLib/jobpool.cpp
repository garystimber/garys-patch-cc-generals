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

#include "jobpool.h"

#if defined(_MSC_VER) && _MSC_VER < 1300

int JobPool::Get_Thread_Count() { return 1; }

void JobPool::Parallel_For(int count, int grain, WorkFunc work, void *context)
{
	if (count > 0)
		work(context, 0, count);
}

#else

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdlib>
#include <mutex>
#include <system_error>
#include <thread>

namespace
{

// More threads than this gain nothing for the loops of a frame, they only add wake-up cost.
constexpr int MAX_THREADS = 8;

struct Job
{
	JobPool::WorkFunc work;
	void *context;
	int count;
	int grain;
	std::atomic<int> next;

	void run()
	{
		for (;;)
		{
			const int begin = next.fetch_add(grain, std::memory_order_relaxed);
			if (begin >= count)
				return;
			work(context, begin, std::min(begin + grain, count));
		}
	}
};

class Pool
{
public:
	Pool()
	{
		// Half of the logical processors: the physical cores on most machines. The graphics driver has threads too.
		int threads = static_cast<int>(std::thread::hardware_concurrency()) / 2;
		if (const char *setting = std::getenv("ZH_THREADS"))
			threads = std::atoi(setting);
		threads = std::clamp(threads, 1, MAX_THREADS);

		for (int i = 1; i < threads; ++i)
		{
			try
			{
				std::thread(&Pool::workerLoop, this).detach();
				++m_workers;
			}
			catch (const std::system_error &)
			{
				break; // Go on with the threads we got.
			}
		}
	}

	int threadCount() const { return m_workers + 1; }

	void run(int count, int grain, JobPool::WorkFunc work, void *context)
	{
		Job job;
		job.work = work;
		job.context = context;
		job.count = count;
		job.grain = grain;
		job.next.store(0, std::memory_order_relaxed);

		{
			std::lock_guard<std::mutex> lock(m_mutex);
			m_job = &job;
			++m_generation;
		}
		const int pieces = (count - 1) / grain + 1;
		if (pieces - 1 >= m_workers)
			m_wake.notify_all();
		else
			for (int i = 1; i < pieces; ++i)
				m_wake.notify_one();

		job.run();

		// Workers that wake up from here on find no job. Wait for those that are still busy with a piece.
		std::unique_lock<std::mutex> lock(m_mutex);
		m_job = nullptr;
		m_done.wait(lock, [this] { return m_busy == 0; });
	}

private:
	void workerLoop()
	{
		unsigned seen = 0;
		std::unique_lock<std::mutex> lock(m_mutex);
		for (;;)
		{
			m_wake.wait(lock, [&] { return m_job != nullptr && m_generation != seen; });
			seen = m_generation;
			Job *job = m_job;
			++m_busy;
			lock.unlock();
			job->run();
			lock.lock();
			if (--m_busy == 0)
				m_done.notify_one();
		}
	}

	std::mutex m_mutex;
	std::condition_variable m_wake;
	std::condition_variable m_done;
	Job *m_job = nullptr;
	unsigned m_generation = 0;
	int m_busy = 0;
	int m_workers = 0;
};

Pool &pool()
{
	// Never destroyed: its threads wait until the process ends.
	static Pool *instance = new Pool;
	return *instance;
}

} // namespace

int JobPool::Get_Thread_Count()
{
	return pool().threadCount();
}

void JobPool::Parallel_For(int count, int grain, WorkFunc work, void *context)
{
	if (count <= 0)
		return;
	grain = std::max(grain, 1);
	if (count <= grain || pool().threadCount() == 1)
	{
		work(context, 0, count);
		return;
	}
	pool().run(count, grain, work, context);
}

#endif
