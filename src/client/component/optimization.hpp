#pragma once

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace optimization
{
	struct worker_pool_t
	{
		struct parallel_batch_t
		{
			std::atomic<std::size_t> next{ 0 };
			std::size_t remaining = 0;
			std::size_t count = 0;
			void (*invoke)(void*, std::size_t) = nullptr;
			void* ctx = nullptr;
			std::mutex done_mutex;
			std::condition_variable done_cv;
		};

		std::mutex mutex;
		std::condition_variable cv;
		std::deque<std::function<void()>> tasks;
		std::size_t worker_count = 0;
		bool started = false;
		int thread_priority = THREAD_PRIORITY_NORMAL;
		std::size_t max_threads = 12;

		void ensure_started();
		void enqueue(std::function<void()> job);
		void dispatch_parallel(std::size_t count, void* ctx, void (*invoke)(void*, std::size_t));

		template <typename Fn>
		void parallel_for(const std::size_t count, Fn&& fn)
		{
			auto thunk = [](void* ctx, const std::size_t idx)
			{
				(*static_cast<std::remove_reference_t<Fn>*>(ctx))(idx);
			};
			dispatch_parallel(count, &fn, thunk);
		}
	};

	void begin_zone_load(const char* zone_name);
	void end_zone_load(const char* zone_name);
	std::uint64_t elapsed_ms_since_start();
	unsigned long filter_create_file_w_flags(const wchar_t* name, unsigned long access, unsigned long flags);
	void track_file_open(void* handle, const wchar_t* name, unsigned long access, unsigned long flags);
	bool should_skip_intro();
}
