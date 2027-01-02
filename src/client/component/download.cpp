#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "download.hpp"
#include "party.hpp"
#include "scheduler.hpp"
#include "ui_scripting.hpp"

#include "utils/hash.hpp"

#include <utils/concurrency.hpp>
#include <utils/http.hpp>
#include <utils/io.hpp>
#include <utils/string.hpp>
#include <utils/thread.hpp>

namespace download
{
	namespace
	{
		const auto popup_name = "ModDownloadPopup";
		const auto popup_retries = 50;

		struct globals_t
		{
			int job;
			bool active;
			bool is_error;
			std::string text;
			double fraction;
		};

		std::atomic_bool kill_downloads{};
		utils::concurrency::container<globals_t> globals;

		globals_t get_state()
		{
			return globals.access<globals_t>([](const globals_t& state)
			{
				return state;
			});
		}

		void open_popup()
		{
			if (game::environment::is_dedi())
			{
				return;
			}

			scheduler::schedule([tries = 0]() mutable
			{
				if (!get_state().active || ++tries > popup_retries)
				{
					return scheduler::cond_end;
				}

				if (!*game::luaVM || !game::Com_FrontEnd_IsInFrontEnd())
				{
					return scheduler::cond_continue;
				}

				if (!game::LUI_IsMenuOpenAndVisible(0, popup_name))
				{
					game::LUI_OpenMenu(0, popup_name, 1, 1, 0);
				}

				return scheduler::cond_end;
			}, scheduler::pipeline::main, 100ms);
		}

		void set_text(const int job, const std::string& text)
		{
			globals.access([&](globals_t& state)
			{
				if (state.job == job)
				{
					state.text = text;
					state.fraction = -1.0;
				}
			});
		}

		int start_job(const std::string& text, const bool is_error)
		{
			const auto job = globals.access<int>([&](globals_t& state)
			{
				state = { state.job + 1, true, is_error, text, -1.0 };
				return state.job;
			});

			open_popup();
			return job;
		}

		std::string get_url(const std::string& base, const std::string& name)
		{
			auto url = base;
			while (url.ends_with('/'))
			{
				url.pop_back();
			}

			return url + "/" + utils::string::replace(name, " ", "%20");
		}

		bool is_web_url(const std::string& url)
		{
			const auto lower = utils::string::to_lower(url);
			return lower.starts_with("http://") || lower.starts_with("https://");
		}

		void check_free_space(const std::string& file, const std::uint64_t size)
		{
			std::error_code error{};
			const auto space = std::filesystem::space(std::filesystem::path(file).parent_path(), error);
			if (!error && space.available < size)
			{
				throw std::runtime_error(utils::string::va("Download failed: %s needs %llu MB of free disk space.",
					file.data(), size / 1024 / 1024));
			}
		}

		void download_file(const int job, const std::string& base, const file_t& file)
		{
			const auto url = get_url(base, file.name);
			const auto temporary_file = file.name + ".part";

			set_text(job, utils::string::va("Downloading %s", file.name.data()));
			game::Com_Printf(0, "Downloading %s\n", url.data());

			utils::io::create_directory(std::filesystem::path(file.name).parent_path().string());

			utils::hash::file_hash hash{};
			utils::http::download_result result{};
			auto has_written = true;

			{
				std::ofstream stream(temporary_file, std::ios::binary | std::ios::trunc);
				if (!stream.is_open())
				{
					throw std::runtime_error(utils::string::va("Download failed: Could not write %s.", temporary_file.data()));
				}

				result = utils::http::download(url, [&](const char* data, const size_t size, const std::uint64_t received, const std::uint64_t total)
				{
					if (received == size)
					{
						check_free_space(file.name, total);
					}

					set_progress(job, received, total);
					hash.update(data, size);
					stream.write(data, static_cast<std::streamsize>(size));
					has_written = stream.good();
					return has_written && !is_aborted(job);
				});
			}

			if (is_aborted(job))
			{
				throw std::runtime_error("Download stopped.");
			}

			if (!has_written)
			{
				throw std::runtime_error(utils::string::va("Download failed: Could not write %s.", temporary_file.data()));
			}

			if (result.error)
			{
				throw std::runtime_error(utils::string::va("Download failed: No connection to %s (%lu).", url.data(), result.error));
			}

			if (!result.succeeded())
			{
				throw std::runtime_error(utils::string::va("Download failed: %s returned code %lu.", url.data(), result.status));
			}

			if (hash.get() != file.hash)
			{
				throw std::runtime_error(utils::string::va("Download failed: %s is not the file that the server uses.", file.name.data()));
			}

			if (!MoveFileExA(temporary_file.data(), file.name.data(), MOVEFILE_REPLACE_EXISTING))
			{
				throw std::runtime_error(utils::string::va("Download failed: Could not replace %s (%lu).", file.name.data(), GetLastError()));
			}
		}

		void download_files(const int job, const game::netadr_t& target, const std::string& base, const std::vector<file_t>& files)
		{
			for (const auto& file : files)
			{
				try
				{
					download_file(job, base, file);
				}
				catch (const std::exception& e)
				{
					utils::io::remove_file(file.name + ".part");
					fail(job, e.what());
					return;
				}
			}

			game::Com_Printf(0, "Download complete\n");

			scheduler::once([job, target]()
			{
				if (is_aborted(job))
				{
					return;
				}

				finish(job);
				party::refresh_maps();
				party::connect(target);
			}, scheduler::pipeline::main);
		}

		int lua_get_status(const uintptr_t state)
		{
			const auto status = get_state();
			game::hks::lua_pushboolean(state, status.active);
			game::hks::lua_pushboolean(state, status.is_error);
			game::lua_pushstring(state, status.text.data());
			game::hks::lua_pushnumber(state, status.fraction);
			return 4;
		}

		int lua_abort(uintptr_t)
		{
			stop_download();
			return 0;
		}
	}

	int begin(const std::string& text)
	{
		return start_job(text, false);
	}

	void set_progress(const int job, const std::uint64_t progress, const std::uint64_t total)
	{
		globals.access([&](globals_t& state)
		{
			if (state.job == job)
			{
				state.fraction = total ? static_cast<double>(progress) / static_cast<double>(total) : -1.0;
			}
		});
	}

	void finish(const int job)
	{
		globals.access([&](globals_t& state)
		{
			if (state.job == job)
			{
				state = { job + 1 };
			}
		});
	}

	void fail(const int job, const std::string& error)
	{
		if (!is_aborted(job))
		{
			show_error(error);
		}
	}

	void show_error(const std::string& error)
	{
		game::Com_Printf(0, "%s\n", error.data());
		start_job(error, true);
	}

	bool is_aborted(const int job)
	{
		return kill_downloads || get_state().job != job;
	}

	void start_download(const game::netadr_t& target, const utils::info_string& info, const std::vector<file_t>& files)
	{
		const auto base = info.get("sv_wwwBaseUrl");
		if (base.empty())
		{
			show_error(utils::string::va("This server needs %s. The server has no downloads (sv_wwwBaseUrl is not set).", files.front().name.data()));
			return;
		}

		if (!is_web_url(base))
		{
			show_error("Download failed: The download address of the server is not valid.");
			return;
		}

		const auto job = begin("Starting download");
		utils::thread::create_named_thread("Download", download_files, job, target, base, files).detach();
	}

	void stop_download()
	{
		finish(get_state().job);
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			ui_scripting::add_function("download", "getstatus", lua_get_status);
			ui_scripting::add_function("download", "abort", lua_abort);
		}

		void pre_destroy() override
		{
			kill_downloads = true;
		}
	};
}

REGISTER_COMPONENT(download::component)
