#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "auth.hpp"
#include "console.hpp"

#include <utils/hook.hpp>
#include <utils/io.hpp>

#include <share.h>

namespace logger
{
	namespace
	{
		utils::hook::detour com_print_message_hook;

		// The game prints many lines per frame, so the game thread only queues them and a
		// writer thread puts them on disk (flushing from the game thread stalled frames)
		std::mutex queue_mutex;
		std::condition_variable queue_signal;
		std::string pending;
		bool stopping = false;

		FILE* log_handle = nullptr;
		std::thread writer_thread;

		void write_log(const char* msg)
		{
			{
				std::lock_guard<std::mutex> lock(queue_mutex);
				pending.append(msg);
			}

			queue_signal.notify_one();
		}

		void writer_loop()
		{
			std::string batch;

			while (true)
			{
				{
					std::unique_lock<std::mutex> lock(queue_mutex);
					queue_signal.wait_for(lock, 1s, [] { return stopping || !pending.empty(); });

					batch.swap(pending);
					if (stopping && batch.empty())
					{
						return;
					}
				}

				if (!batch.empty())
				{
					fwrite(batch.data(), 1, batch.size(), log_handle);
					fflush(log_handle);
					console::print_engine_output(batch);
					batch.clear();
				}
			}
		}

		void com_print_message_stub(const int channel, const char* msg, const int type)
		{
			if (msg && *msg && log_handle)
			{
				write_log(msg);
			}

			com_print_message_hook.invoke<void>(channel, msg, type);
		}
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			utils::io::create_directory("iw8-mod/logs");
			// a second game instance gets its own log (console_mp-2.log, ...)
			const auto log_file = "iw8-mod/logs/console_mp" + auth::get_player_suffix() + ".log";
			log_handle = _fsopen(log_file.data(), "w", _SH_DENYWR);
			if (!log_handle)
			{
				return;
			}

			writer_thread = std::thread(writer_loop);

			// Record everything the game prints (Com_Printf and friends)
			com_print_message_hook.create(0x1412B0660, com_print_message_stub);
		}

		void pre_destroy() override
		{
			if (!writer_thread.joinable())
			{
				return;
			}

			{
				std::lock_guard<std::mutex> lock(queue_mutex);
				stopping = true;
			}

			queue_signal.notify_one();
			writer_thread.join();

			fclose(log_handle);
			log_handle = nullptr;
		}
	};
}

REGISTER_COMPONENT(logger::component)
