/*
	warning: this code is NOT pretty at all, and i am sorry
	on a HDD where my IW8 is located at, loading goes from 53+ seconds -> 11 seconds, with
	boot times alone significally faster from boot -> main menu. every optimization here
	has been tested on server & client for stability
*/

#include <std_include.hpp>
#include "loader/component_loader.hpp"
#include "optimization.hpp"

#include "console.hpp"
#include "dvars.hpp"
#include "scheduler.hpp"
#include "game/game.hpp"

#include <utils/hook.hpp>
#include <utils/properties.hpp>

#include <algorithm>
#include <atomic>
#include <bcrypt.h>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <immintrin.h>
#include <intrin.h>
#include <malloc.h>
#include <memory>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

#pragma comment(lib, "bcrypt.lib")

#ifndef BCRYPT_HASH_REUSABLE_FLAG
#define BCRYPT_HASH_REUSABLE_FLAG 0x00000020
#endif

namespace optimization
{
	namespace
	{
		using opt_clock = std::chrono::steady_clock;

		constexpr std::size_t auth_state_offset = 0x8E980;
		constexpr std::size_t auth_inflate_active_offset = 0x00;
		constexpr std::size_t auth_hash_table_index_offset = 0x59B4;
		constexpr std::size_t auth_block_hash_index_offset = 0x59B8;
		constexpr std::size_t auth_accum_offset = 0x59BC;
		constexpr std::size_t auth_in_offset = 0x59C0;
		constexpr std::size_t auth_stream_offset = 0x99C0;
		constexpr std::size_t auth_master_copy_offset = 0x44;
		constexpr std::size_t auth_master_copy_size = 0x1970;
		constexpr std::size_t auth_block_table_offset = 0x19B4;
		constexpr std::size_t auth_chunk_size = 0x4000;
		constexpr std::uint32_t auth_chunks_per_table = 0x201;

		constexpr std::size_t inflator_cur_uncomp_offset = 0x00000;
		constexpr std::size_t inflator_pending_data_offset = 0x10000;
		constexpr std::size_t inflator_uncomp_left_offset = 0x8E8B8;
		constexpr std::size_t inflator_cur_uncomp_size_offset = 0x8E8C0;
		constexpr std::size_t inflator_cur_uncomp_ptr_offset = 0x8E8C4;
		constexpr std::size_t inflator_pending_size_offset = 0x8E8C8;
		constexpr std::size_t inflator_pending_pad_offset = 0x8E8CC;
		constexpr std::size_t inflator_decompress_fn_offset = 0x8E8D0;
		constexpr std::size_t inflator_hdr_comp_size_offset = 0x8E8D8;
		constexpr std::size_t inflator_hdr_uncomp_size_offset = 0x8E8DC;
		constexpr std::size_t inflator_hdr_seed_offset = 0x8E8E0;
		constexpr std::size_t inflator_next_in_offset = 0x8E8E8;
		constexpr std::size_t inflator_avail_in_offset = 0x8E8F0;
		constexpr std::size_t inflator_total_in_offset = 0x8E8F8;
		constexpr std::size_t inflator_next_out_offset = 0x8E900;
		constexpr std::size_t inflator_avail_out_offset = 0x8E908;
		constexpr std::size_t inflator_total_out_offset = 0x8E910;
		constexpr std::size_t inflator_compressor_offset = 0x8E918;
		constexpr std::size_t inflator_decrypt_key_offset = 0x8E920;

		constexpr std::size_t loader_inflator_offset = 0x00;
		constexpr std::size_t loader_buffers_offset = 0x08;
		constexpr std::size_t loader_buffer_count_offset = 0xA8;
		constexpr std::size_t loader_cur_buf_idx_offset = 0xAC;
		constexpr std::size_t loader_next_read_offset = 0xB8;
		constexpr std::size_t loader_total_uncomp_offset = 0xC0;
		constexpr std::size_t loader_total_comp_offset = 0xC8;
		constexpr std::size_t loader_file_size_offset = 0xD0;
		constexpr std::size_t loader_need_setup_offset = 0xE0;

		constexpr std::size_t oodle_scratch_size = 0x6C0B8;
		constexpr std::size_t max_iwc_batch_blocks = 64;
		constexpr std::size_t max_iwc_comp_block = 0x12800;
		constexpr std::size_t max_iwc_uncomp_block = 0x10000;
		constexpr std::size_t iwc_comp_stage_size = max_iwc_batch_blocks * max_iwc_comp_block;
		constexpr std::size_t iwc_min_parallel_read = 0x20000;

		constexpr std::uintptr_t addr_stream_decompressor_step = 0x1413AA780;
		constexpr std::uintptr_t addr_lz4_decompress = 0x141F8B5F0;

		constexpr std::uint32_t prefetch_magic = 0x32465049;
		constexpr std::uint64_t prefetch_batch_bytes = 256ULL << 20;
		constexpr std::uint64_t prefetch_merge_gap = 1ULL << 20;
		constexpr std::uint64_t prefetch_budget_bytes = 2ULL << 30;
		constexpr DWORD prefetch_chunk_bytes = 4U << 20;
		constexpr std::size_t prefetch_max_ranges = 1U << 20;
		constexpr std::uint64_t prefetch_min_free_ram = 4ULL << 30;

		constexpr std::uint32_t zone_cache_magic = 0x31435A49;
		constexpr std::uint32_t zone_cache_version = 1;
		constexpr std::uint32_t zone_cache_block_size = 256U << 10;
		constexpr std::uint32_t zone_cache_batch_blocks = 32;
		constexpr std::size_t zone_cache_chunk_size = 4U << 20;
		constexpr std::uint64_t zone_cache_min_size = 2ULL << 20;
		constexpr std::uint64_t zone_cache_max_disk_bytes = 4096ULL << 20;
		constexpr std::uint64_t zone_cache_max_queue_bytes = 1600ULL << 20;

		constexpr std::uint32_t xpak_cache_magic = 0x31435058;
		constexpr std::uint32_t xpak_cache_version = 1;
		constexpr std::uint32_t xpak_cache_max_read = 0x100000U;
		constexpr std::uint64_t xpak_cache_max_disk_bytes = 512ULL << 20;
		constexpr std::uint64_t xpak_cache_max_queue_bytes = 256ULL << 20;

		constexpr std::uintptr_t addr_bd_nat_discovery_cfg_ctor = 0x14217E480;
		constexpr std::uintptr_t addr_aftermath_init_1 = 0x1418BB160;
		constexpr std::uintptr_t addr_aftermath_init_2 = 0x1418BB3E0;

		constexpr std::uintptr_t addr_check_first_snapshot_min_delay = 0x1410C8F10;
		constexpr std::uintptr_t addr_stream_load_sync_is_complete = 0x1413AE270;
		constexpr std::uintptr_t addr_stream_register_dvars = 0x1413AC200;
		constexpr std::uintptr_t addr_stream_loader_queue_read = 0x1413B7710;
		constexpr std::uintptr_t addr_stream_loader_read_complete = 0x1413B7870;
		constexpr std::uintptr_t addr_stream_loader_dummy_cb = 0x1413AD630;
		constexpr std::uintptr_t addr_xpak_get_name = 0x14159ED70;
		constexpr std::uintptr_t addr_preload_archive_data = 0x1411B2B70;

		constexpr std::uintptr_t addr_dvar_stream_file_buffers = 0x14E2F9130;
		constexpr std::uintptr_t addr_dvar_stream_inflight_images_kb = 0x14E2F9140;
		constexpr std::uintptr_t addr_dvar_stream_inflight_meshes_kb = 0x14E2F9148;
		constexpr std::uintptr_t addr_dvar_stream_inflight_generics_kb = 0x14E2F9150;
		constexpr std::uintptr_t addr_dvar_stream_max_pak_gap_kb = 0x14E2F9158;
		constexpr std::uintptr_t addr_dvar_stream_primer_reads = 0x14E2F9170;
		constexpr std::uintptr_t addr_dvar_stream_primer_reads_load = 0x14E2F9178;

		using lz4_decompress_fn = int(*)(const void* src, void* dst, int dst_size);
		using stream_decompressor_step_fn = int(*)(std::uint8_t* ctx);
		using xpak_get_name_fn = const char*(*)(std::uint32_t xpak_idx);
		using stream_cb_op_fn = void(*)(void* dst, const void* src, int op);

		opt_clock::time_point process_start_time{};

		game::dvar_t* db_verify_zone_hashes = nullptr;
		game::dvar_t* db_verify_xpak_hashes = nullptr;
		game::dvar_t* opt_profile_loads = nullptr;
		game::dvar_t* opt_disable_frontend_scene = nullptr;
		game::dvar_t* opt_skip_intro = nullptr;
		game::dvar_t* opt_parallel_decompress = nullptr;
		game::dvar_t* opt_parallel_stream_decompress = nullptr;
		game::dvar_t* opt_buffered_casc_io = nullptr;
		game::dvar_t* opt_hdd_prefetch = nullptr;
		game::dvar_t* opt_zone_cache = nullptr;
		game::dvar_t* opt_fast_net_init = nullptr;
		game::dvar_t* opt_fast_map_load = nullptr;
		game::dvar_t* opt_xpak_cache = nullptr;

		utils::hook::detour db_sha256_hook;
		utils::hook::detour xpak_verify_pakfile_hook;
		utils::hook::detour db_auth_load_verify_chunk_hook;
		utils::hook::detour db_auth_load_inflate_hook;
		utils::hook::detour db_read_data_auth_cmp_hook;
		utils::hook::detour stream_decompressor_step_hook;
		utils::hook::detour cmd_exec_from_fastfile_hook;
		utils::hook::detour alwaysloaded_update_hook;
		utils::hook::detour alwaysloaded_timed_out_hook;
		utils::hook::detour load_archive_data_hook;
		utils::hook::detour preload_archive_data_hook;
		utils::hook::detour db_read_xfile_hook;
		utils::hook::detour bd_nat_discovery_cfg_ctor_hook;
		utils::hook::detour check_first_snapshot_min_delay_hook;
		utils::hook::detour stream_load_sync_is_complete_hook;
		utils::hook::detour stream_register_dvars_hook;
		utils::hook::detour stream_loader_queue_read_hook;
		utils::hook::detour stream_loader_read_complete_hook;

		std::atomic<std::uint64_t> alwaysloaded_last_update{ 0 };
		std::atomic<std::uint64_t> alwaysloaded_last_check{ 0 };
		std::atomic<std::uint64_t> alwaysloaded_wait_start{ 0 };
		std::atomic<std::uint32_t> alwaysloaded_reports{ 0 };

		std::atomic<bool> sha_ni_checked{ false };
		std::atomic<bool> sha_ni_available{ false };

		worker_pool_t& decompress_pool = *new worker_pool_t();

		struct zone_cache_reader_t;
		struct zone_cache_recorder_t;
		thread_local zone_cache_reader_t* tls_zc_reader = nullptr;
		thread_local zone_cache_recorder_t* tls_zc_recorder = nullptr;

		struct stream_slice_t
		{
			std::uint8_t* next_in;
			std::uint64_t avail_in;
			std::uint64_t total_in;
		};

		struct out_slice_t
		{
			std::uint8_t* next_out;
			std::uint64_t avail_out;
			std::uint64_t total_out;
			std::uint32_t compressor;
		};

		struct oodle_scratch_t
		{
			void* ptr = nullptr;
			std::size_t size = 0;

			void* ensure(const std::size_t needed)
			{
				if (needed > size)
				{
					if (ptr)
					{
						_aligned_free(ptr);
					}
					ptr = _aligned_malloc(needed, 64);
					size = ptr ? needed : 0;
				}
				return ptr;
			}

			~oodle_scratch_t()
			{
				if (ptr)
				{
					_aligned_free(ptr);
				}
			}
		};

		thread_local oodle_scratch_t tls_oodle_scratch;

		inline bool is_dvar_disabled(const game::dvar_t* dvar)
		{
			return dvar == nullptr || !dvar->current.enabled;
		}

		inline bool is_dvar_enabled(const game::dvar_t* dvar, const bool default_value)
		{
			return dvar != nullptr ? dvar->current.enabled : default_value;
		}

		inline std::int64_t now_ms()
		{
			return std::chrono::duration_cast<std::chrono::milliseconds>(opt_clock::now().time_since_epoch()).count();
		}

		std::wstring lower_copy(std::wstring text)
		{
			for (auto& character : text)
			{
				if (character >= L'A' && character <= L'Z')
				{
					character = static_cast<wchar_t>(character + 32);
				}
			}
			return text;
		}

		struct read_range_t
		{
			std::uint32_t file_id = 0;
			std::uint64_t offset = 0;
			std::uint64_t length = 0;
		};

		struct hdd_prefetch_t
		{
			std::shared_mutex lock;
			std::unordered_map<HANDLE, std::uint32_t> handles;
			std::unordered_map<std::wstring, std::uint32_t> file_ids;
			std::vector<std::wstring> files;
			std::vector<read_range_t> ranges;
			std::atomic<std::size_t> tracked_handles{ 0 };
			std::atomic<bool> recording{ false };
			std::atomic<bool> started{ false };
			std::wstring game_root;
			std::filesystem::path trace_path;

			void init()
			{
				if (started.exchange(true, std::memory_order_acq_rel))
				{
					return;
				}

				wchar_t exe_path[MAX_PATH]{};
				const auto len = GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
				auto* slash = (len && len < MAX_PATH) ? wcsrchr(exe_path, L'\\') : nullptr;
				if (!slash)
				{
					return;
				}

				slash[1] = 0;
				game_root = lower_copy(exe_path);
				trace_path = utils::properties::get_appdata_path() / "hdd_prefetch.bin";

				std::thread([this]() { replay_loop(); }).detach();
				recording.store(true, std::memory_order_release);
				std::thread([this]() { recorder_loop(); }).detach();
			}

			bool get_relative_path(const wchar_t* path, std::wstring& relative) const
			{
				if (!path || game_root.empty())
				{
					return false;
				}

				wchar_t full[1024]{};
				const auto length = GetFullPathNameW(path, static_cast<DWORD>(std::size(full)), full, nullptr);
				if (!length || length >= std::size(full))
				{
					return false;
				}

				auto lower = lower_copy(full);
				if (lower.rfind(L"\\\\?\\", 0) == 0)
				{
					lower.erase(0, 4);
				}

				if (lower.size() <= game_root.size() || lower.compare(0, game_root.size(), game_root) != 0)
				{
					return false;
				}

				relative = lower.substr(game_root.size());
				return relative.rfind(L"data\\data\\", 0) == 0 ||
					relative.ends_with(L".psob") ||
					relative.ends_with(L".sabs");
			}

			void on_open(HANDLE handle, const wchar_t* name, const DWORD access)
			{
				if (handle == INVALID_HANDLE_VALUE || !recording.load(std::memory_order_relaxed))
				{
					return;
				}

				if (!(access & (GENERIC_READ | GENERIC_ALL | FILE_READ_DATA)))
				{
					return;
				}

				const auto err = GetLastError();
				std::wstring relative;
				if (get_relative_path(name, relative))
				{
					std::unique_lock _(lock);
					const auto [it, inserted] = file_ids.try_emplace(relative, static_cast<std::uint32_t>(files.size()));
					if (inserted)
					{
						files.push_back(relative);
					}
					if (handles.insert_or_assign(handle, it->second).second)
					{
						tracked_handles.fetch_add(1, std::memory_order_relaxed);
					}
				}
				SetLastError(err);
			}

			void on_close(HANDLE handle)
			{
				if (!tracked_handles.load(std::memory_order_relaxed))
				{
					return;
				}

				std::unique_lock _(lock);
				if (handles.erase(handle) > 0)
				{
					tracked_handles.fetch_sub(1, std::memory_order_relaxed);
				}
			}

			void on_read(HANDLE handle, const std::uint64_t offset, const std::uint64_t length)
			{
				if (!length || !recording.load(std::memory_order_relaxed) || !tracked_handles.load(std::memory_order_relaxed))
				{
					return;
				}

				std::uint32_t file_id = 0;
				{
					std::shared_lock _(lock);
					const auto it = handles.find(handle);
					if (it == handles.end())
					{
						return;
					}
					file_id = it->second;
				}

				std::unique_lock _(lock);
				if (!ranges.empty() && ranges.back().file_id == file_id &&
					ranges.back().offset + ranges.back().length == offset)
				{
					ranges.back().length += length;
				}
				else if (ranges.size() < prefetch_max_ranges)
				{
					ranges.push_back({ file_id, offset, length });
				}
			}

			void save_trace()
			{
				std::vector<std::wstring> files_copy;
				std::vector<read_range_t> ranges_copy;
				{
					std::shared_lock _(lock);
					if (ranges.empty())
					{
						return;
					}
					files_copy = files;
					ranges_copy = ranges;
				}

				std::error_code ec{};
				std::filesystem::create_directories(trace_path.parent_path(), ec);
				const auto tmp = trace_path.wstring() + L".tmp";

				HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
				if (h == INVALID_HANDLE_VALUE)
				{
					return;
				}

				auto write_all = [&](const void* data, const std::size_t bytes) -> bool
				{
					DWORD written = 0;
					return WriteFile(h, data, static_cast<DWORD>(bytes), &written, nullptr) && written == bytes;
				};

				const std::uint32_t magic = prefetch_magic;
				const auto file_count = static_cast<std::uint32_t>(files_copy.size());
				const auto range_count = static_cast<std::uint32_t>(ranges_copy.size());
				bool ok = write_all(&magic, sizeof(magic)) &&
					write_all(&file_count, sizeof(file_count)) &&
					write_all(&range_count, sizeof(range_count));

				for (const auto& f : files_copy)
				{
					if (!ok)
					{
						break;
					}
					const auto len = static_cast<std::uint16_t>(std::min<std::size_t>(f.size(), 512));
					ok = write_all(&len, sizeof(len)) && write_all(f.data(), len * sizeof(wchar_t));
				}

				if (ok)
				{
					ok = write_all(ranges_copy.data(), ranges_copy.size() * sizeof(read_range_t));
				}

				CloseHandle(h);
				if (ok)
				{
					MoveFileExW(tmp.c_str(), trace_path.c_str(), MOVEFILE_REPLACE_EXISTING);
				}
				else
				{
					DeleteFileW(tmp.c_str());
				}
			}

			void recorder_loop()
			{
				DWORD prev = 0;
				for (const DWORD sec : { 20U, 40U, 60U })
				{
					Sleep((sec - prev) * 1000);
					prev = sec;
					save_trace();
				}
				recording.store(false, std::memory_order_release);
			}

			struct replay_file_t
			{
				std::wstring path;
				HANDLE handle = INVALID_HANDLE_VALUE;
				std::uint64_t size = 0;
			};

			static std::uint64_t read_batch(std::vector<replay_file_t>& rfiles, std::vector<read_range_t>& batch, void* buffer)
			{
				std::sort(batch.begin(), batch.end(), [](const read_range_t& a, const read_range_t& b)
				{
					return a.file_id != b.file_id ? a.file_id < b.file_id : a.offset < b.offset;
				});

				std::uint64_t done = 0;
				for (std::size_t i = 0; i < batch.size();)
				{
					const auto fid = batch[i].file_id;
					auto begin = batch[i].offset;
					auto end = begin + batch[i].length;
					for (++i; i < batch.size() && batch[i].file_id == fid && batch[i].offset <= end + prefetch_merge_gap; ++i)
					{
						end = std::max(end, batch[i].offset + batch[i].length);
					}

					auto& rf = rfiles[fid];
					if (rf.handle == INVALID_HANDLE_VALUE)
					{
						if (rf.path.empty())
						{
							continue;
						}
						rf.handle = CreateFileW(rf.path.c_str(), GENERIC_READ,
							FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
							OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
						LARGE_INTEGER sz{};
						if (rf.handle == INVALID_HANDLE_VALUE || !GetFileSizeEx(rf.handle, &sz))
						{
							rf.path.clear();
							continue;
						}
						rf.size = static_cast<std::uint64_t>(sz.QuadPart);
					}

					begin &= ~0xFFFFULL;
					end = std::min(end, rf.size);
					while (begin < end)
					{
						OVERLAPPED ov{};
						ov.Offset = static_cast<DWORD>(begin);
						ov.OffsetHigh = static_cast<DWORD>(begin >> 32);
						DWORD got = 0;
						const auto want = static_cast<DWORD>(std::min<std::uint64_t>(prefetch_chunk_bytes, end - begin));
						if (!ReadFile(rf.handle, buffer, want, &got, &ov) || !got)
						{
							break;
						}
						begin += got;
						done += got;
					}

					if (i == batch.size() || batch[i].file_id != fid)
					{
						CloseHandle(rf.handle);
						rf.handle = INVALID_HANDLE_VALUE;
					}
				}
				return done;
			}

			void replay_loop()
			{
				SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN);

				HANDLE h = CreateFileW(trace_path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
					OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
				if (h == INVALID_HANDLE_VALUE)
				{
					return;
				}

				LARGE_INTEGER li{};
				if (!GetFileSizeEx(h, &li) || li.QuadPart < 12 || li.QuadPart > 64 * 1024 * 1024)
				{
					CloseHandle(h);
					return;
				}

				std::vector<std::uint8_t> buf(static_cast<std::size_t>(li.QuadPart));
				DWORD read_bytes = 0;
				const bool ok = ReadFile(h, buf.data(), static_cast<DWORD>(buf.size()), &read_bytes, nullptr) &&
					read_bytes == buf.size();
				CloseHandle(h);
				if (!ok)
				{
					return;
				}

				std::size_t pos = 0;
				auto read_val = [&](auto& out) -> bool
				{
					if (pos + sizeof(out) > buf.size())
					{
						return false;
					}
					std::memcpy(&out, buf.data() + pos, sizeof(out));
					pos += sizeof(out);
					return true;
				};

				std::uint32_t magic = 0;
				std::uint32_t file_count = 0;
				std::uint32_t range_count = 0;
				if (!read_val(magic) || magic != prefetch_magic || !read_val(file_count) || !read_val(range_count) ||
					file_count > 4096 || range_count > prefetch_max_ranges)
				{
					return;
				}

				std::vector<replay_file_t> rfiles(file_count);
				for (std::uint32_t i = 0; i < file_count; ++i)
				{
					std::uint16_t len = 0;
					if (!read_val(len) || pos + len * sizeof(wchar_t) > buf.size())
					{
						return;
					}
					std::wstring rel(reinterpret_cast<const wchar_t*>(buf.data() + pos), len);
					pos += len * sizeof(wchar_t);
					if (rel.rfind(L"data\\data\\", 0) == 0 || rel.ends_with(L".psob") || rel.ends_with(L".sabs"))
					{
						rfiles[i].path = game_root + rel;
					}
				}

				const std::size_t ranges_bytes = range_count * sizeof(read_range_t);
				if (pos + ranges_bytes > buf.size())
				{
					return;
				}

				std::vector<read_range_t> trace_ranges(range_count);
				std::memcpy(trace_ranges.data(), buf.data() + pos, ranges_bytes);

				void* scratch = VirtualAlloc(nullptr, prefetch_chunk_bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
				if (scratch)
				{
					std::vector<read_range_t> batch;
					batch.reserve(1024);
					std::uint64_t batch_bytes = 0;
					std::uint64_t done = 0;

					for (std::size_t i = 0; i <= trace_ranges.size() && done < prefetch_budget_bytes; ++i)
					{
						if (i < trace_ranges.size() && trace_ranges[i].file_id < rfiles.size())
						{
							batch.push_back(trace_ranges[i]);
							batch_bytes += trace_ranges[i].length;
						}

						if (batch_bytes < prefetch_batch_bytes && i < trace_ranges.size())
						{
							continue;
						}

						MEMORYSTATUSEX mem{ sizeof(mem) };
						if (GlobalMemoryStatusEx(&mem) && mem.ullAvailPhys < prefetch_min_free_ram)
						{
							break;
						}

						done += read_batch(rfiles, batch, scratch);
						batch.clear();
						batch_bytes = 0;
					}

					VirtualFree(scratch, 0, MEM_RELEASE);
				}

				for (auto& rf : rfiles)
				{
					if (rf.handle != INVALID_HANDLE_VALUE)
					{
						CloseHandle(rf.handle);
					}
				}
			}
		};

		hdd_prefetch_t& prefetcher = *new hdd_prefetch_t();

		BOOL WINAPI read_file_stub(HANDLE file, LPVOID buffer, DWORD size, LPDWORD bytes_read, LPOVERLAPPED overlapped)
		{
			if (!tls_zc_reader && prefetcher.recording.load(std::memory_order_relaxed) && prefetcher.tracked_handles.load(std::memory_order_relaxed))
			{
				LARGE_INTEGER pos{};
				bool known = true;
				if (overlapped)
				{
					pos.LowPart = overlapped->Offset;
					pos.HighPart = static_cast<LONG>(overlapped->OffsetHigh);
				}
				else
				{
					known = SetFilePointerEx(file, LARGE_INTEGER{}, &pos, FILE_CURRENT) != FALSE;
				}

				const auto res = ReadFile(file, buffer, size, bytes_read, overlapped);
				const auto err = GetLastError();
				if (known && (res || err == ERROR_IO_PENDING))
				{
					prefetcher.on_read(file, static_cast<std::uint64_t>(pos.QuadPart), size);
				}
				SetLastError(err);
				return res;
			}

			return ReadFile(file, buffer, size, bytes_read, overlapped);
		}

		BOOL WINAPI read_file_ex_stub(HANDLE file, LPVOID buffer, DWORD size, LPOVERLAPPED overlapped, LPOVERLAPPED_COMPLETION_ROUTINE completion)
		{
			if (overlapped && prefetcher.recording.load(std::memory_order_relaxed))
			{
				const auto offset = (static_cast<std::uint64_t>(overlapped->OffsetHigh) << 32) | overlapped->Offset;
				prefetcher.on_read(file, offset, size);
			}

			return ReadFileEx(file, buffer, size, overlapped, completion);
		}

		BOOL WINAPI close_handle_stub(HANDLE handle)
		{
			prefetcher.on_close(handle);
			return CloseHandle(handle);
		}

		void sha256_compress_ni(std::uint32_t state[8], const std::uint8_t* data, std::size_t blocks)
		{
			static const __m128i shuf_mask = _mm_set_epi64x(0x0C0D0E0F08090A0BULL, 0x0405060700010203ULL);

			__m128i tmp = _mm_loadu_si128(reinterpret_cast<const __m128i*>(&state[0]));
			__m128i state1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(&state[4]));
			tmp = _mm_shuffle_epi32(tmp, 0xB1);
			state1 = _mm_shuffle_epi32(state1, 0x1B);
			__m128i state0 = _mm_alignr_epi8(tmp, state1, 8);
			state1 = _mm_blend_epi16(state1, tmp, 0xF0);

			for (std::size_t b = 0; b < blocks; ++b, data += 64)
			{
				const __m128i abef_save = state0;
				const __m128i cdgh_save = state1;

				__m128i msg0 = _mm_shuffle_epi8(_mm_loadu_si128(reinterpret_cast<const __m128i*>(data + 0)), shuf_mask);
				__m128i msg = _mm_add_epi32(msg0, _mm_set_epi64x(0xE9B5DBA5B5C0FBCFULL, 0x71374491428A2F98ULL));
				state1 = _mm_sha256rnds2_epu32(state1, state0, msg);
				msg = _mm_shuffle_epi32(msg, 0x0E);
				state0 = _mm_sha256rnds2_epu32(state0, state1, msg);

				__m128i msg1 = _mm_shuffle_epi8(_mm_loadu_si128(reinterpret_cast<const __m128i*>(data + 16)), shuf_mask);
				msg = _mm_add_epi32(msg1, _mm_set_epi64x(0xAB1C5ED5923F82A4ULL, 0x59F111F13956C25BULL));
				state1 = _mm_sha256rnds2_epu32(state1, state0, msg);
				msg = _mm_shuffle_epi32(msg, 0x0E);
				state0 = _mm_sha256rnds2_epu32(state0, state1, msg);
				msg0 = _mm_sha256msg1_epu32(msg0, msg1);

				__m128i msg2 = _mm_shuffle_epi8(_mm_loadu_si128(reinterpret_cast<const __m128i*>(data + 32)), shuf_mask);
				msg = _mm_add_epi32(msg2, _mm_set_epi64x(0x550C7DC3243185BEULL, 0x12835B01D807AA98ULL));
				state1 = _mm_sha256rnds2_epu32(state1, state0, msg);
				msg = _mm_shuffle_epi32(msg, 0x0E);
				state0 = _mm_sha256rnds2_epu32(state0, state1, msg);
				msg1 = _mm_sha256msg1_epu32(msg1, msg2);

				__m128i msg3 = _mm_shuffle_epi8(_mm_loadu_si128(reinterpret_cast<const __m128i*>(data + 48)), shuf_mask);
				msg = _mm_add_epi32(msg3, _mm_set_epi64x(0xC19BF1749BDC06A7ULL, 0x80DEB1FE72BE5D74ULL));
				state1 = _mm_sha256rnds2_epu32(state1, state0, msg);
				__m128i tmp2 = _mm_alignr_epi8(msg3, msg2, 4);
				msg0 = _mm_add_epi32(msg0, tmp2);
				msg0 = _mm_sha256msg2_epu32(msg0, msg3);
				msg = _mm_shuffle_epi32(msg, 0x0E);
				state0 = _mm_sha256rnds2_epu32(state0, state1, msg);
				msg2 = _mm_sha256msg1_epu32(msg2, msg3);

				msg = _mm_add_epi32(msg0, _mm_set_epi64x(0x240CA1CC0FC19DC6ULL, 0xEFBE4786E49B69C1ULL));
				state1 = _mm_sha256rnds2_epu32(state1, state0, msg);
				tmp2 = _mm_alignr_epi8(msg0, msg3, 4);
				msg1 = _mm_add_epi32(msg1, tmp2);
				msg1 = _mm_sha256msg2_epu32(msg1, msg0);
				msg = _mm_shuffle_epi32(msg, 0x0E);
				state0 = _mm_sha256rnds2_epu32(state0, state1, msg);
				msg3 = _mm_sha256msg1_epu32(msg3, msg0);

				msg = _mm_add_epi32(msg1, _mm_set_epi64x(0x76F988DA5CB0A9DCULL, 0x4A7484AA2DE92C6FULL));
				state1 = _mm_sha256rnds2_epu32(state1, state0, msg);
				tmp2 = _mm_alignr_epi8(msg1, msg0, 4);
				msg2 = _mm_add_epi32(msg2, tmp2);
				msg2 = _mm_sha256msg2_epu32(msg2, msg1);
				msg = _mm_shuffle_epi32(msg, 0x0E);
				state0 = _mm_sha256rnds2_epu32(state0, state1, msg);
				msg0 = _mm_sha256msg1_epu32(msg0, msg1);

				msg = _mm_add_epi32(msg2, _mm_set_epi64x(0xBF597FC7B00327C8ULL, 0xA831C66D983E5152ULL));
				state1 = _mm_sha256rnds2_epu32(state1, state0, msg);
				tmp2 = _mm_alignr_epi8(msg2, msg1, 4);
				msg3 = _mm_add_epi32(msg3, tmp2);
				msg3 = _mm_sha256msg2_epu32(msg3, msg2);
				msg = _mm_shuffle_epi32(msg, 0x0E);
				state0 = _mm_sha256rnds2_epu32(state0, state1, msg);
				msg1 = _mm_sha256msg1_epu32(msg1, msg2);

				msg = _mm_add_epi32(msg3, _mm_set_epi64x(0x1429296706CA6351ULL, 0xD5A79147C6E00BF3ULL));
				state1 = _mm_sha256rnds2_epu32(state1, state0, msg);
				tmp2 = _mm_alignr_epi8(msg3, msg2, 4);
				msg0 = _mm_add_epi32(msg0, tmp2);
				msg0 = _mm_sha256msg2_epu32(msg0, msg3);
				msg = _mm_shuffle_epi32(msg, 0x0E);
				state0 = _mm_sha256rnds2_epu32(state0, state1, msg);
				msg2 = _mm_sha256msg1_epu32(msg2, msg3);

				msg = _mm_add_epi32(msg0, _mm_set_epi64x(0x53380D134D2C6DFCULL, 0x2E1B213827B70A85ULL));
				state1 = _mm_sha256rnds2_epu32(state1, state0, msg);
				tmp2 = _mm_alignr_epi8(msg0, msg3, 4);
				msg1 = _mm_add_epi32(msg1, tmp2);
				msg1 = _mm_sha256msg2_epu32(msg1, msg0);
				msg = _mm_shuffle_epi32(msg, 0x0E);
				state0 = _mm_sha256rnds2_epu32(state0, state1, msg);
				msg3 = _mm_sha256msg1_epu32(msg3, msg0);

				msg = _mm_add_epi32(msg1, _mm_set_epi64x(0x92722C8581C2C92EULL, 0x766A0ABB650A7354ULL));
				state1 = _mm_sha256rnds2_epu32(state1, state0, msg);
				tmp2 = _mm_alignr_epi8(msg1, msg0, 4);
				msg2 = _mm_add_epi32(msg2, tmp2);
				msg2 = _mm_sha256msg2_epu32(msg2, msg1);
				msg = _mm_shuffle_epi32(msg, 0x0E);
				state0 = _mm_sha256rnds2_epu32(state0, state1, msg);
				msg0 = _mm_sha256msg1_epu32(msg0, msg1);

				msg = _mm_add_epi32(msg2, _mm_set_epi64x(0xC76C51A3C24B8B70ULL, 0xA81A664BA2BFE8A1ULL));
				state1 = _mm_sha256rnds2_epu32(state1, state0, msg);
				tmp2 = _mm_alignr_epi8(msg2, msg1, 4);
				msg3 = _mm_add_epi32(msg3, tmp2);
				msg3 = _mm_sha256msg2_epu32(msg3, msg2);
				msg = _mm_shuffle_epi32(msg, 0x0E);
				state0 = _mm_sha256rnds2_epu32(state0, state1, msg);
				msg1 = _mm_sha256msg1_epu32(msg1, msg2);

				msg = _mm_add_epi32(msg3, _mm_set_epi64x(0x106AA070F40E3585ULL, 0xD6990624D192E819ULL));
				state1 = _mm_sha256rnds2_epu32(state1, state0, msg);
				tmp2 = _mm_alignr_epi8(msg3, msg2, 4);
				msg0 = _mm_add_epi32(msg0, tmp2);
				msg0 = _mm_sha256msg2_epu32(msg0, msg3);
				msg = _mm_shuffle_epi32(msg, 0x0E);
				state0 = _mm_sha256rnds2_epu32(state0, state1, msg);
				msg2 = _mm_sha256msg1_epu32(msg2, msg3);

				msg = _mm_add_epi32(msg0, _mm_set_epi64x(0x34B0BCB52748774CULL, 0x1E376C0819A4C116ULL));
				state1 = _mm_sha256rnds2_epu32(state1, state0, msg);
				tmp2 = _mm_alignr_epi8(msg0, msg3, 4);
				msg1 = _mm_add_epi32(msg1, tmp2);
				msg1 = _mm_sha256msg2_epu32(msg1, msg0);
				msg = _mm_shuffle_epi32(msg, 0x0E);
				state0 = _mm_sha256rnds2_epu32(state0, state1, msg);
				msg3 = _mm_sha256msg1_epu32(msg3, msg0);

				msg = _mm_add_epi32(msg1, _mm_set_epi64x(0x682E6FF35B9CCA4FULL, 0x4ED8AA4A391C0CB3ULL));
				state1 = _mm_sha256rnds2_epu32(state1, state0, msg);
				tmp2 = _mm_alignr_epi8(msg1, msg0, 4);
				msg2 = _mm_add_epi32(msg2, tmp2);
				msg2 = _mm_sha256msg2_epu32(msg2, msg1);
				msg = _mm_shuffle_epi32(msg, 0x0E);
				state0 = _mm_sha256rnds2_epu32(state0, state1, msg);

				msg = _mm_add_epi32(msg2, _mm_set_epi64x(0x8CC7020884C87814ULL, 0x78A5636F748F82EEULL));
				state1 = _mm_sha256rnds2_epu32(state1, state0, msg);
				tmp2 = _mm_alignr_epi8(msg2, msg1, 4);
				msg3 = _mm_add_epi32(msg3, tmp2);
				msg3 = _mm_sha256msg2_epu32(msg3, msg2);
				msg = _mm_shuffle_epi32(msg, 0x0E);
				state0 = _mm_sha256rnds2_epu32(state0, state1, msg);

				msg = _mm_add_epi32(msg3, _mm_set_epi64x(0xC67178F2BEF9A3F7ULL, 0xA4506CEB90BEFFFAULL));
				state1 = _mm_sha256rnds2_epu32(state1, state0, msg);
				msg = _mm_shuffle_epi32(msg, 0x0E);
				state0 = _mm_sha256rnds2_epu32(state0, state1, msg);

				state0 = _mm_add_epi32(state0, abef_save);
				state1 = _mm_add_epi32(state1, cdgh_save);
			}

			tmp = _mm_shuffle_epi32(state0, 0x1B);
			state1 = _mm_shuffle_epi32(state1, 0xB1);
			state0 = _mm_blend_epi16(tmp, state1, 0xF0);
			state1 = _mm_alignr_epi8(state1, tmp, 8);
			_mm_storeu_si128(reinterpret_cast<__m128i*>(&state[0]), state0);
			_mm_storeu_si128(reinterpret_cast<__m128i*>(&state[4]), state1);
		}

		void compute_sha256_ni(const std::uint8_t* data, const std::size_t size, std::uint8_t out[32])
		{
			std::uint32_t state[8]{
				0x6A09E667U, 0xBB67AE85U, 0x3C6EF372U, 0xA54FF53AU,
				0x510E527FU, 0x9B05688CU, 0x1F83D9ABU, 0x5BE0CD19U
			};

			const auto full_blocks = size / 64;
			if (full_blocks > 0)
			{
				sha256_compress_ni(state, data, full_blocks);
			}

			const auto rem = size % 64;
			alignas(16) std::uint8_t tail[128]{};
			if (rem > 0)
			{
				std::memcpy(tail, data + full_blocks * 64, rem);
			}
			tail[rem] = 0x80;

			const std::size_t pad_blocks = rem >= 56 ? 2 : 1;
			const std::uint64_t bit_len = static_cast<std::uint64_t>(size) * 8ULL;
			const std::size_t len_off = pad_blocks * 64 - 8;
			for (int i = 0; i < 8; ++i)
			{
				tail[len_off + i] = static_cast<std::uint8_t>(bit_len >> (56 - i * 8));
			}

			sha256_compress_ni(state, tail, pad_blocks);

			for (int i = 0; i < 8; ++i)
			{
				const auto v = _byteswap_ulong(state[i]);
				std::memcpy(out + i * 4, &v, 4);
			}
		}

		bool has_sha_ni()
		{
			if (sha_ni_checked.load(std::memory_order_acquire))
			{
				return sha_ni_available.load(std::memory_order_relaxed);
			}

			bool ok = false;
			int info[4]{};
			__cpuid(info, 0);
			if (info[0] >= 7)
			{
				__cpuidex(info, 7, 0);
				if ((info[1] & (1 << 29)) != 0)
				{
					static constexpr std::uint8_t empty_sha256[32]{
						0xE3, 0xB0, 0xC4, 0x42, 0x98, 0xFC, 0x1C, 0x14,
						0x9A, 0xFB, 0xF4, 0xC8, 0x99, 0x6F, 0xB9, 0x24,
						0x27, 0xAE, 0x41, 0xE4, 0x64, 0x9B, 0x93, 0x4C,
						0xA4, 0x95, 0x99, 0x1B, 0x78, 0x52, 0xB8, 0x55
					};
					std::uint8_t digest[32]{};
					compute_sha256_ni(nullptr, 0, digest);
					ok = std::memcmp(digest, empty_sha256, sizeof(digest)) == 0;
				}
			}

			sha_ni_available.store(ok, std::memory_order_relaxed);
			sha_ni_checked.store(true, std::memory_order_release);
			return ok;
		}

		BCRYPT_ALG_HANDLE get_sha256_algorithm()
		{
			static const auto algorithm = []() -> BCRYPT_ALG_HANDLE
			{
				BCRYPT_ALG_HANDLE handle{};
				return BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&handle, BCRYPT_SHA256_ALGORITHM, nullptr, 0))
					? handle
					: nullptr;
			}();
			return algorithm;
		}

		bool compute_sha256_cng(const std::uint8_t* data, const std::size_t size, std::uint8_t out[32])
		{
			const auto alg = get_sha256_algorithm();
			if (!alg)
			{
				return false;
			}

			struct tls_hash_t
			{
				BCRYPT_HASH_HANDLE handle = nullptr;
				bool tried = false;

				~tls_hash_t()
				{
					if (handle)
					{
						BCryptDestroyHash(handle);
					}
				}
			};

			thread_local tls_hash_t tls_hash;
			if (!tls_hash.tried)
			{
				tls_hash.tried = true;
				BCRYPT_HASH_HANDLE handle = nullptr;
				if (BCRYPT_SUCCESS(BCryptCreateHash(alg, &handle, nullptr, 0, nullptr, 0, BCRYPT_HASH_REUSABLE_FLAG)))
				{
					tls_hash.handle = handle;
				}
			}

			if (tls_hash.handle &&
				BCRYPT_SUCCESS(BCryptHashData(tls_hash.handle, const_cast<PUCHAR>(data), static_cast<ULONG>(size), 0)) &&
				BCRYPT_SUCCESS(BCryptFinishHash(tls_hash.handle, out, 32, 0)))
			{
				return true;
			}

			return BCRYPT_SUCCESS(BCryptHash(alg, nullptr, 0, const_cast<PUCHAR>(data), static_cast<ULONG>(size), out, 32));
		}

		void db_sha256_stub(const std::uint8_t* data, const std::uint32_t size, std::uint8_t out[32])
		{
			if (has_sha_ni())
			{
				compute_sha256_ni(data, size, out);
				return;
			}

			if (!compute_sha256_cng(data, size, out))
			{
				db_sha256_hook.invoke<void>(data, size, out);
			}
		}

		bool xpak_verify_pakfile_stub(const char* name, const void* header)
		{
			if (is_dvar_disabled(db_verify_xpak_hashes))
			{
				return true;
			}

			return xpak_verify_pakfile_hook.invoke<bool>(name, header);
		}

		bool db_auth_load_verify_chunk_stub(void* auth_state, const std::uint8_t* chunk, bool* is_hash_table)
		{
			if (is_dvar_disabled(db_verify_zone_hashes))
			{
				auto* auth = static_cast<std::uint8_t*>(auth_state);
				auto* hash_table_index = reinterpret_cast<std::uint32_t*>(auth + auth_hash_table_index_offset);
				auto* block_hash_index = reinterpret_cast<std::uint32_t*>(auth + auth_block_hash_index_offset);

				if (*hash_table_index == 0)
				{
					*is_hash_table = true;
					std::memcpy(auth + auth_master_copy_offset, chunk, auth_master_copy_size);
					*reinterpret_cast<std::uint64_t*>(auth + auth_hash_table_index_offset) = 1;
					return true;
				}

				if (*block_hash_index == 0)
				{
					*is_hash_table = true;
					std::memcpy(auth + auth_block_table_offset, chunk, auth_chunk_size);
					*block_hash_index = 1;
					return true;
				}

				*is_hash_table = false;
				if (++(*block_hash_index) == auth_chunks_per_table)
				{
					++(*hash_table_index);
					*block_hash_index = 0;
				}
				return true;
			}

			return db_auth_load_verify_chunk_hook.invoke<bool>(auth_state, chunk, is_hash_table);
		}

		int db_auth_load_inflate_stub(std::uint8_t* inflator)
		{
			auto* auth = inflator + auth_state_offset;
			const auto inflate_active = *reinterpret_cast<std::uint32_t*>(auth + auth_inflate_active_offset);
			if (!inflate_active)
			{
				return game::DB_Inflate_Internal(inflator) ? 0 : 1;
			}

			if (!is_dvar_disabled(db_verify_zone_hashes))
			{
				return db_auth_load_inflate_hook.invoke<int>(inflator);
			}

			auto* accum = reinterpret_cast<std::uint32_t*>(auth + auth_accum_offset);
			auto* hash_table_index = reinterpret_cast<std::uint32_t*>(auth + auth_hash_table_index_offset);
			auto* block_hash_index = reinterpret_cast<std::uint32_t*>(auth + auth_block_hash_index_offset);
			auto* auth_in = reinterpret_cast<stream_slice_t*>(auth + auth_stream_offset);
			auto* auth_out = reinterpret_cast<out_slice_t*>(auth + auth_stream_offset + sizeof(stream_slice_t));
			auto* inf_in = reinterpret_cast<stream_slice_t*>(inflator + inflator_next_in_offset);
			auto* inf_out = reinterpret_cast<out_slice_t*>(inflator + inflator_next_out_offset);

			if (*accum == 0 && auth_in->avail_in == 0 && *hash_table_index != 0 && *block_hash_index >= 1 && inf_in->avail_in >= auth_chunk_size)
			{
				const auto chunks_in_stage = static_cast<std::uint64_t>(inf_in->avail_in / auth_chunk_size);
				const auto chunks_in_table = static_cast<std::uint64_t>(auth_chunks_per_table - *block_hash_index);
				const auto batch_chunks = std::min(chunks_in_stage, chunks_in_table);
				if (batch_chunks > 0)
				{
					const auto batch_bytes = batch_chunks * auth_chunk_size;
					auto* base = inf_in->next_in;

					inf_in->next_in += batch_bytes;
					inf_in->avail_in -= batch_bytes;
					inf_in->total_in += batch_bytes;

					*block_hash_index += static_cast<std::uint32_t>(batch_chunks);
					if (*block_hash_index == auth_chunks_per_table)
					{
						++(*hash_table_index);
						*block_hash_index = 0;
					}

					*auth_out = *inf_out;
					const auto saved_in = *inf_in;

					inf_in->next_in = base;
					inf_in->avail_in = batch_bytes;
					inf_in->total_in = auth_in->total_in;

					const auto ok = game::DB_Inflate_Internal(inflator);

					*auth_in = *inf_in;
					*auth_out = *inf_out;
					*inf_in = saved_in;

					if (!ok)
					{
						*accum = 0;
						return 1;
					}

					if (auth_in->avail_in > 0)
					{
						*accum = static_cast<std::uint32_t>(auth_chunk_size);
					}
					else
					{
						auth_in->next_in = nullptr;
						*accum = 0;
					}

					if (inf_out->avail_out == 0)
					{
						return 0;
					}
				}
			}

			return db_auth_load_inflate_hook.invoke<int>(inflator);
		}

		bool loader_has_avail_in(const std::uint8_t* inflator)
		{
			const auto avail_in = *reinterpret_cast<const std::uint64_t*>(inflator + inflator_avail_in_offset);
			if (avail_in != 0)
			{
				return true;
			}

			const auto inflate_active = *reinterpret_cast<const std::uint32_t*>(inflator + auth_state_offset + auth_inflate_active_offset);
			if (inflate_active != 0)
			{
				const auto auth_avail_in = *reinterpret_cast<const std::uint64_t*>(inflator + auth_state_offset + auth_stream_offset + 8);
				if (auth_avail_in != 0)
				{
					return true;
				}
			}

			return false;
		}

		bool loader_ensure_input_buffer(std::uint8_t* loader)
		{
			auto* inflator = *reinterpret_cast<std::uint8_t**>(loader + loader_inflator_offset);
			if (loader_has_avail_in(inflator))
			{
				return true;
			}

			const auto file_size = *reinterpret_cast<std::uint64_t*>(loader + loader_file_size_offset);
			const auto total_comp = *reinterpret_cast<std::uint64_t*>(loader + loader_total_comp_offset);
			if (total_comp >= file_size)
			{
				return false;
			}

			const auto buf_count = *reinterpret_cast<std::uint32_t*>(loader + loader_buffer_count_offset);
			auto* cur_idx = reinterpret_cast<std::uint32_t*>(loader + loader_cur_buf_idx_offset);
			auto** buffers = reinterpret_cast<std::uint8_t**>(loader + loader_buffers_offset);

			auto* prev_buf = buffers[*cur_idx];
			*reinterpret_cast<std::uint32_t*>(prev_buf + 0x18) = 0;

			const auto next_idx = (*cur_idx + 1) % buf_count;
			*cur_idx = next_idx;
			game::DB_AsyncIWFileLoad_SetupDecompressor(buffers[next_idx], loader, inflator + inflator_next_in_offset);

			const auto next_read = *reinterpret_cast<std::uint64_t*>(loader + loader_next_read_offset);
			if (next_read < file_size)
			{
				const auto ahead_idx = (next_idx + 1) % buf_count;
				if (*reinterpret_cast<std::uint32_t*>(buffers[ahead_idx] + 0x18) == 0)
				{
					game::DB_AsyncIWFileLoad_BatchRead(loader);
				}
			}

			return loader_has_avail_in(inflator);
		}

		bool pull_verified_stream_bytes(std::uint8_t* loader, std::uint8_t* dst, std::size_t need)
		{
			auto* inflator = *reinterpret_cast<std::uint8_t**>(loader + loader_inflator_offset);
			auto* inf_in = reinterpret_cast<stream_slice_t*>(inflator + inflator_next_in_offset);
			auto* auth = inflator + auth_state_offset;
			const auto inflate_active = *reinterpret_cast<std::uint32_t*>(auth + auth_inflate_active_offset);

			while (need > 0)
			{
				if (!inflate_active)
				{
					if (inf_in->avail_in == 0 && !loader_ensure_input_buffer(loader))
					{
						return false;
					}

					const auto take = std::min<std::size_t>(need, static_cast<std::size_t>(inf_in->avail_in));
					std::memcpy(dst, inf_in->next_in, take);
					inf_in->next_in += take;
					inf_in->avail_in -= take;
					inf_in->total_in += take;
					dst += take;
					need -= take;
					continue;
				}

				auto* auth_in = reinterpret_cast<stream_slice_t*>(auth + auth_stream_offset);
				auto* accum = reinterpret_cast<std::uint32_t*>(auth + auth_accum_offset);
				auto* hash_table_index = reinterpret_cast<std::uint32_t*>(auth + auth_hash_table_index_offset);
				auto* block_hash_index = reinterpret_cast<std::uint32_t*>(auth + auth_block_hash_index_offset);

				while (auth_in->avail_in == 0)
				{
					if (*accum == 0 && *hash_table_index != 0 && *block_hash_index >= 1 &&
						inf_in->avail_in >= auth_chunk_size && is_dvar_disabled(db_verify_zone_hashes))
					{
						const auto chunks_in_stage = static_cast<std::uint64_t>(inf_in->avail_in / auth_chunk_size);
						const auto chunks_in_table = static_cast<std::uint64_t>(auth_chunks_per_table - *block_hash_index);
						const auto batch_chunks = std::min(chunks_in_stage, chunks_in_table);
						if (batch_chunks > 0)
						{
							const auto batch_bytes = batch_chunks * auth_chunk_size;
							auto* base = inf_in->next_in;

							inf_in->next_in += batch_bytes;
							inf_in->avail_in -= batch_bytes;
							inf_in->total_in += batch_bytes;

							*block_hash_index += static_cast<std::uint32_t>(batch_chunks);
							if (*block_hash_index == auth_chunks_per_table)
							{
								++(*hash_table_index);
								*block_hash_index = 0;
							}

							auth_in->next_in = base;
							auth_in->avail_in = batch_bytes;
							*accum = static_cast<std::uint32_t>(auth_chunk_size);
							break;
						}
					}

					if (*accum < auth_chunk_size)
					{
						if (inf_in->avail_in == 0 && !loader_ensure_input_buffer(loader))
						{
							return false;
						}

						const auto take = std::min<std::size_t>(auth_chunk_size - *accum, static_cast<std::size_t>(inf_in->avail_in));
						std::memcpy(auth + auth_in_offset + *accum, inf_in->next_in, take);
						inf_in->next_in += take;
						inf_in->avail_in -= take;
						inf_in->total_in += take;
						*accum += static_cast<std::uint32_t>(take);
						if (*accum < auth_chunk_size)
						{
							continue;
						}
					}

					bool is_hash_table = false;
					if (!db_auth_load_verify_chunk_stub(auth, auth + auth_in_offset, &is_hash_table))
					{
						*accum = 0;
						return false;
					}

					if (is_hash_table)
					{
						*accum = 0;
						continue;
					}

					auth_in->next_in = auth + auth_in_offset;
					auth_in->avail_in = auth_chunk_size;
				}

				const auto take = std::min<std::size_t>(need, static_cast<std::size_t>(auth_in->avail_in));
				std::memcpy(dst, auth_in->next_in, take);
				auth_in->next_in += take;
				auth_in->avail_in -= take;
				auth_in->total_in += take;
				if (auth_in->avail_in == 0)
				{
					auth_in->next_in = nullptr;
					*accum = 0;
				}
				dst += take;
				need -= take;
			}

			return true;
		}

		struct iwc_block_desc_t
		{
			std::uint32_t comp_offset;
			std::uint32_t comp_size;
			std::uint32_t uncomp_size;
			std::uint64_t out_offset;
		};

		void db_read_data_auth_cmp_stub(std::uint8_t* loader, std::uint8_t* out, const std::uint64_t size)
		{
			if (!is_dvar_enabled(opt_parallel_decompress, true) || size < iwc_min_parallel_read)
			{
				db_read_data_auth_cmp_hook.invoke<void>(loader, out, size);
				return;
			}

			auto* inflator = *reinterpret_cast<std::uint8_t**>(loader + loader_inflator_offset);
			auto* need_setup = reinterpret_cast<std::uint8_t*>(loader + loader_need_setup_offset);
			if (*need_setup != 0)
			{
				const auto cur_idx = *reinterpret_cast<std::uint32_t*>(loader + loader_cur_buf_idx_offset);
				auto** buffers = reinterpret_cast<std::uint8_t**>(loader + loader_buffers_offset);
				game::DB_AsyncIWFileLoad_SetupDecompressor(buffers[cur_idx], loader, inflator + inflator_next_in_offset);
				*need_setup = 0;
			}

			const auto compressor = *reinterpret_cast<std::uint32_t*>(inflator + inflator_compressor_offset);
			const auto decrypt_key = *reinterpret_cast<void**>(inflator + inflator_decrypt_key_offset);
			const auto decompress_fn = *reinterpret_cast<void**>(inflator + inflator_decompress_fn_offset);
			const auto pending_size = *reinterpret_cast<std::uint32_t*>(inflator + inflator_pending_size_offset);
			const auto hdr_comp = *reinterpret_cast<std::uint32_t*>(inflator + inflator_hdr_comp_size_offset);
			const auto cur_uncomp_size = *reinterpret_cast<std::uint32_t*>(inflator + inflator_cur_uncomp_size_offset);
			const auto cur_uncomp_ptr = *reinterpret_cast<std::uint32_t*>(inflator + inflator_cur_uncomp_ptr_offset);
			auto* uncomp_left = reinterpret_cast<std::uint64_t*>(inflator + inflator_uncomp_left_offset);

			const bool is_oodle = (decompress_fn == game::DB_Block_DecompressOodle.get());
			const bool is_lz4 = (decompress_fn == game::DB_Block_DecompressLZ4.get());

			if (compressor != 2 || decrypt_key != nullptr || (!is_oodle && !is_lz4) ||
				pending_size != 0 || hdr_comp != 0 || cur_uncomp_ptr < cur_uncomp_size || *uncomp_left == 0)
			{
				db_read_data_auth_cmp_hook.invoke<void>(loader, out, size);
				return;
			}

			static thread_local std::vector<std::uint8_t> comp_stage;
			if (comp_stage.size() < iwc_comp_stage_size)
			{
				comp_stage.resize(iwc_comp_stage_size);
			}

			auto* out_cursor = out;
			auto remaining = size;
			iwc_block_desc_t batch[max_iwc_batch_blocks]{};

			while (remaining >= max_iwc_uncomp_block && *uncomp_left > 0)
			{
				std::size_t batch_count = 0;
				std::size_t stage_off = 0;
				std::uint64_t batch_uncomp = 0;
				auto sim_left = *uncomp_left;
				bool pull_ok = true;

				while (batch_count < max_iwc_batch_blocks && sim_left > 0 && batch_uncomp + max_iwc_uncomp_block <= remaining)
				{
					std::uint32_t hdr[3]{};
					if (!pull_verified_stream_bytes(loader, reinterpret_cast<std::uint8_t*>(hdr), sizeof(hdr)))
					{
						pull_ok = false;
						break;
					}

					const auto comp_size = hdr[0];
					const auto uncomp_size = hdr[1];
					const auto padded = (comp_size + 3U) & ~3U;

					if (comp_size == 0 || padded > max_iwc_comp_block || uncomp_size == 0 || uncomp_size > max_iwc_uncomp_block ||
						uncomp_size > sim_left || batch_uncomp + uncomp_size > remaining ||
						stage_off + padded > iwc_comp_stage_size)
					{
						std::memcpy(inflator + inflator_pending_data_offset, hdr, sizeof(hdr));
						*reinterpret_cast<std::uint32_t*>(inflator + inflator_pending_size_offset) = sizeof(hdr);
						*reinterpret_cast<std::uint32_t*>(inflator + inflator_hdr_comp_size_offset) = 0;
						*reinterpret_cast<std::uint32_t*>(inflator + inflator_hdr_uncomp_size_offset) = 0;
						*reinterpret_cast<std::uint32_t*>(inflator + inflator_hdr_seed_offset) = 0;
						break;
					}

					if (!pull_verified_stream_bytes(loader, comp_stage.data() + stage_off, padded))
					{
						pull_ok = false;
						break;
					}

					batch[batch_count++] = {
						static_cast<std::uint32_t>(stage_off),
						comp_size,
						uncomp_size,
						batch_uncomp
					};

					stage_off += padded;
					batch_uncomp += uncomp_size;
					sim_left -= uncomp_size;
				}

				if (batch_count == 0)
				{
					break;
				}

				const auto oodle_fn = *game::OodleLZ_Decompress_ptr.get();
				const auto lz4_fn = reinterpret_cast<lz4_decompress_fn>(addr_lz4_decompress);
				std::atomic<bool> failed{ false };

				const auto* stage = comp_stage.data();
				decompress_pool.parallel_for(batch_count, [&](const std::size_t idx)
				{
					const auto& b = batch[idx];
					const auto* src = stage + b.comp_offset;
					auto* dst = out_cursor + b.out_offset;

					if (is_oodle)
					{
						void* scratch = tls_oodle_scratch.ensure(oodle_scratch_size);
						const auto res = oodle_fn(src, static_cast<std::int64_t>(b.comp_size),
							dst, static_cast<std::int64_t>(b.uncomp_size),
							1, 0, 0, nullptr, 0, nullptr, nullptr,
							scratch, static_cast<std::int64_t>(oodle_scratch_size), 3);
						if (res == 0)
						{
							failed.store(true, std::memory_order_relaxed);
						}
					}
					else
					{
						if (lz4_fn(src, dst, static_cast<int>(b.uncomp_size)) < 0)
						{
							failed.store(true, std::memory_order_relaxed);
						}
					}
				});

				if (failed.load(std::memory_order_relaxed))
				{
					break;
				}

				out_cursor += batch_uncomp;
				remaining -= batch_uncomp;
				*uncomp_left -= batch_uncomp;
				*reinterpret_cast<std::uint64_t*>(inflator + inflator_total_out_offset) += batch_uncomp;
				*reinterpret_cast<std::uint64_t*>(loader + loader_total_uncomp_offset) += batch_uncomp;

				if (!pull_ok || *reinterpret_cast<std::uint32_t*>(inflator + inflator_pending_size_offset) != 0)
				{
					break;
				}
			}

			if (remaining > 0)
			{
				db_read_data_auth_cmp_hook.invoke<void>(loader, out_cursor, remaining);
			}
		}

		struct stream_block_job_t
		{
			const std::uint8_t* src;
			std::uint8_t* dst;
			std::uint32_t comp_size;
			std::uint32_t uncomp_size;
			std::uint8_t type;
		};

		int stream_decompressor_step_stub(std::uint8_t* ctx)
		{
			if (!is_dvar_enabled(opt_parallel_stream_decompress, true))
			{
				return stream_decompressor_step_hook.invoke<int>(ctx);
			}

			const auto cur_in_offset = *reinterpret_cast<std::uint32_t*>(ctx + 0xC0);
			const auto block_index = *reinterpret_cast<std::uint32_t*>(ctx + 0xBC);
			if (cur_in_offset == 0 || block_index != 0)
			{
				return stream_decompressor_step_hook.invoke<int>(ctx);
			}

			auto* input_base = *reinterpret_cast<std::uint8_t**>(ctx + 0x70);
			const auto input_start = *reinterpret_cast<std::uint32_t*>(ctx + 0xAC);
			const auto input_size = *reinterpret_cast<std::uint32_t*>(ctx + 0xB0);
			auto* output_base = *reinterpret_cast<std::uint8_t**>(ctx + 0xA0);
			const auto output_size = *reinterpret_cast<std::uint32_t*>(ctx + 0xA8);
			const auto scratch_size = *reinterpret_cast<std::uint32_t*>(ctx + 0x98);

			if (!input_base || !output_base || cur_in_offset + 0x80 > input_size)
			{
				return stream_decompressor_step_hook.invoke<int>(ctx);
			}

			const auto* hdr = input_base + input_start + cur_in_offset;
			const auto count = *reinterpret_cast<const std::uint32_t*>(hdr);
			auto out_off = *reinterpret_cast<const std::uint32_t*>(hdr + 4);

			if (count < 2 || count > 30 || out_off > output_size)
			{
				return stream_decompressor_step_hook.invoke<int>(ctx);
			}

			auto in_off = cur_in_offset + 0x80U;
			std::uint32_t rem_out = output_size - out_off;
			stream_block_job_t jobs[30]{};
			std::size_t work_count = 0;

			for (std::uint32_t i = 0; i < count; ++i)
			{
				const auto entry = *reinterpret_cast<const std::uint32_t*>(hdr + 8 + i * 4);
				const auto comp_size = entry & 0xFFFFFFU;
				const auto type = static_cast<std::uint8_t>(entry >> 24);
				const auto padded = (comp_size + 3U) & ~3U;

				if (in_off + padded > input_size)
				{
					return stream_decompressor_step_hook.invoke<int>(ctx);
				}

				if (type == 0xCF)
				{
					in_off += padded;
					continue;
				}

				std::uint32_t uncomp_size = 0;
				if (type == 0)
				{
					uncomp_size = comp_size;
				}
				else if (type == 4 || type == 5 || type == 6 || type == 7)
				{
					uncomp_size = std::min<std::uint32_t>(0x3FFE0U, rem_out);
				}
				else
				{
					return stream_decompressor_step_hook.invoke<int>(ctx);
				}

				if (uncomp_size > rem_out)
				{
					return stream_decompressor_step_hook.invoke<int>(ctx);
				}

				jobs[work_count++] = {
					input_base + input_start + in_off,
					output_base + out_off,
					comp_size,
					uncomp_size,
					type
				};

				in_off += padded;
				out_off += uncomp_size;
				rem_out -= uncomp_size;
			}

			if (work_count < 2)
			{
				return stream_decompressor_step_hook.invoke<int>(ctx);
			}

			const auto oodle_fn = *game::OodleLZ_Decompress_ptr.get();
			const auto lz4_fn = reinterpret_cast<lz4_decompress_fn>(addr_lz4_decompress);
			const auto use_scratch_size = std::max<std::size_t>(oodle_scratch_size, scratch_size);
			std::atomic<bool> failed{ false };

			decompress_pool.parallel_for(work_count, [&](const std::size_t idx)
			{
				const auto& job = jobs[idx];
				if (job.type == 0)
				{
					std::memcpy(job.dst, job.src, job.comp_size);
				}
				else if (job.type == 6 || job.type == 7)
				{
					void* scratch = tls_oodle_scratch.ensure(use_scratch_size);
					const auto res = oodle_fn(job.src, static_cast<std::int64_t>(job.comp_size),
						job.dst, static_cast<std::int64_t>(job.uncomp_size),
						1, 0, 0, nullptr, 0, nullptr, nullptr,
						scratch, static_cast<std::int64_t>(use_scratch_size), 3);
					if (res != static_cast<std::int64_t>(job.uncomp_size))
					{
						failed.store(true, std::memory_order_relaxed);
					}
				}
				else
				{
					if (lz4_fn(job.src, job.dst, static_cast<int>(job.uncomp_size)) < 0)
					{
						failed.store(true, std::memory_order_relaxed);
					}
				}
			});

			if (failed.load(std::memory_order_relaxed))
			{
				return stream_decompressor_step_hook.invoke<int>(ctx);
			}

			auto next_in = (in_off + 0x7FU) & ~0x7FU;
			auto next_out = out_off;
			*reinterpret_cast<std::uint32_t*>(ctx + 0xB8) = cur_in_offset;
			*reinterpret_cast<std::uint32_t*>(ctx + 0xBC) = 0;

			auto* items_left = reinterpret_cast<std::int32_t*>(ctx + 0x80);
			if (next_in >= input_size)
			{
				--(*items_left);
				next_in = 0;
				next_out = 0;
			}

			*reinterpret_cast<std::uint32_t*>(ctx + 0xC0) = next_in;
			*reinterpret_cast<std::uint32_t*>(ctx + 0xC4) = next_out;
			return *items_left == 0 ? 1 : 0;
		}

		bool cmd_exec_from_fastfile_stub(const int local_client, const int controller, const char* name, const bool flag)
		{
			if (name && std::strncmp(name, "devgui_", 7) == 0)
			{
				return false;
			}

			return cmd_exec_from_fastfile_hook.invoke<bool>(local_client, controller, name, flag);
		}

		void alwaysloaded_update_stub()
		{
			alwaysloaded_last_update.store(GetTickCount64(), std::memory_order_release);
			alwaysloaded_update_hook.invoke<void>();
		}

		bool alwaysloaded_timed_out_stub()
		{
			const auto now = GetTickCount64();
			const auto prev_check = alwaysloaded_last_check.exchange(now, std::memory_order_acq_rel);
			if (now - prev_check > 100)
			{
				alwaysloaded_wait_start.store(now, std::memory_order_release);
			}

			if (alwaysloaded_timed_out_hook.invoke<bool>())
			{
				return true;
			}

			if (game::Stream_AlwaysLoaded_IsLoading())
			{
				return false;
			}

			const auto wait_start = alwaysloaded_wait_start.load(std::memory_order_acquire);
			const auto last_update = alwaysloaded_last_update.load(std::memory_order_acquire);
			const auto idle_since = last_update > wait_start ? last_update : wait_start;
			if (now - idle_since < 500)
			{
				return false;
			}

			if (alwaysloaded_reports.fetch_add(1, std::memory_order_relaxed) < 16)
			{
				console::info("[opt] alwaysloaded wait ended after %llu ms (no screen update for %llu ms)\n",
					now - wait_start, now - idle_since);
			}

			return true;
		}

		thread_local std::int64_t zone_load_start_ms = 0;
		thread_local int zone_load_prev_priority = THREAD_PRIORITY_NORMAL;

		void apply_boot_dvar_overrides()
		{
			dvars::override::register_bool("r_preloadShadersFrontend", false, game::DVAR_FLAG_NONE);
			dvars::override::register_bool("r_preloadShadersFrontendAllow", false, game::DVAR_FLAG_NONE);
			dvars::override::register_bool("r_preloadShadersFrontendShared", false, game::DVAR_FLAG_NONE);
			dvars::override::register_bool("r_preloadShadersFrontendSkip", true, game::DVAR_FLAG_NONE);
			dvars::override::register_bool("r_preloadShadersResetPSOStoreBetweenGameModes", false, game::DVAR_FLAG_NONE);
			dvars::override::register_int("r_preloadShadersWorkersOverride", 6, 1, 6, game::DVAR_FLAG_NONE);
			dvars::override::register_bool("nvidia_highlights_enabled", false, game::DVAR_FLAG_NONE);
			dvars::override::register_int("stream_syncMP_maxTimeSeconds", 0, 0, 300, game::DVAR_FLAG_NONE);
			dvars::override::register_int("stream_syncMPTRWorld_maxTimeSeconds", 0, 0, 300, game::DVAR_FLAG_NONE);
			dvars::override::register_int("stream_syncMPTRWorld_trPortion_maxTimeSeconds", 0, 0, 300, game::DVAR_FLAG_NONE);
			dvars::override::register_bool("net_upnp_enabled", false, game::DVAR_FLAG_NONE);
			dvars::override::register_bool("dlog_enabled", false, game::DVAR_FLAG_NONE);
			dvars::override::register_bool("online_analytics_streamer_enabled", false, game::DVAR_FLAG_NONE);
			dvars::override::register_float("fileStream_mbPerSec", 10000.0f, 0.0f, 10000.0f, game::DVAR_FLAG_NONE);

			if (is_dvar_enabled(opt_disable_frontend_scene, true))
			{
				dvars::override::register_bool("frontEndSceneEnabled", false, game::DVAR_FLAG_NONE);
			}
		}

		bool is_casc_data_path(const wchar_t* name)
		{
			if (!name)
			{
				return false;
			}

			std::wstring lower = lower_copy(name);
			return lower.find(L"\\data\\") != std::wstring::npos ||
				lower.find(L"/data/") != std::wstring::npos;
		}

		std::uint32_t lz4_compress_block(const std::uint8_t* src, const std::uint32_t src_size, std::uint8_t* dst, const std::uint32_t dst_cap)
		{
			if (src_size < 16 || dst_cap < 8)
			{
				return 0;
			}

			std::uint32_t table[4096]{};
			const auto* ip = src;
			const auto* anchor = src;
			const auto* src_end = src + src_size;
			const auto* mf_limit = src_end - 12;
			const auto* match_limit = src_end - 5;
			auto* op = dst;
			auto* dst_end = dst + dst_cap;

			auto hash4 = [](const std::uint32_t v) -> std::uint32_t
			{
				return (v * 2654435761U) >> 20;
			};

			auto read32 = [](const std::uint8_t* p) -> std::uint32_t
			{
				std::uint32_t v = 0;
				std::memcpy(&v, p, sizeof(v));
				return v;
			};

			auto write16 = [](std::uint8_t* p, const std::uint16_t v)
			{
				std::memcpy(p, &v, sizeof(v));
			};

			++ip;
			while (ip < mf_limit)
			{
				const auto cur = read32(ip);
				const auto h = hash4(cur);
				const auto ref_idx = table[h];
				const auto cur_idx = static_cast<std::uint32_t>(ip - src);
				table[h] = cur_idx;

				if (ref_idx == 0 || cur_idx - ref_idx > 65535U || read32(src + ref_idx) != cur)
				{
					++ip;
					continue;
				}

				const auto* match = src + ref_idx;
				const auto lit_len = static_cast<std::uint32_t>(ip - anchor);
				if (op + 1 + lit_len + (lit_len / 255) + 4 >= dst_end)
				{
					return 0;
				}

				auto* token = op++;
				if (lit_len >= 15)
				{
					*token = 0xF0;
					auto rem = lit_len - 15;
					while (rem >= 255)
					{
						*op++ = 255;
						rem -= 255;
					}
					*op++ = static_cast<std::uint8_t>(rem);
				}
				else
				{
					*token = static_cast<std::uint8_t>(lit_len << 4);
				}

				if (lit_len > 0)
				{
					std::memcpy(op, anchor, lit_len);
					op += lit_len;
				}

				write16(op, static_cast<std::uint16_t>(ip - match));
				op += 2;

				const auto* m_end = ip + 4;
				const auto* m_ref = match + 4;
				while (m_end < match_limit && *m_end == *m_ref)
				{
					++m_end;
					++m_ref;
				}

				const auto match_len = static_cast<std::uint32_t>(m_end - ip - 4);
				if (match_len >= 15)
				{
					*token |= 0x0F;
					auto rem = match_len - 15;
					while (rem >= 255)
					{
						*op++ = 255;
						rem -= 255;
						if (op >= dst_end)
						{
							return 0;
						}
					}
					*op++ = static_cast<std::uint8_t>(rem);
				}
				else
				{
					*token |= static_cast<std::uint8_t>(match_len);
				}

				ip = m_end;
				anchor = ip;
			}

			const auto last_lits = static_cast<std::uint32_t>(src_end - anchor);
			if (op + 1 + last_lits + (last_lits / 255) >= dst_end)
			{
				return 0;
			}

			if (last_lits >= 15)
			{
				*op++ = 0xF0;
				auto rem = last_lits - 15;
				while (rem >= 255)
				{
					*op++ = 255;
					rem -= 255;
				}
				*op++ = static_cast<std::uint8_t>(rem);
			}
			else
			{
				*op++ = static_cast<std::uint8_t>(last_lits << 4);
			}

			if (last_lits > 0)
			{
				std::memcpy(op, anchor, last_lits);
				op += last_lits;
			}

			return static_cast<std::uint32_t>(op - dst);
		}

		bool lz4_self_test()
		{
			static std::atomic<int> result{ -1 };
			const auto cached = result.load(std::memory_order_acquire);
			if (cached >= 0)
			{
				return cached == 1;
			}

			constexpr std::uint32_t test_size = 65536;
			std::vector<std::uint8_t> raw(test_size);
			std::vector<std::uint8_t> comp(test_size);
			std::vector<std::uint8_t> dec(test_size);

			std::uint32_t rng = 0x13579BDFU;
			for (std::uint32_t i = 0; i < test_size; ++i)
			{
				if ((i & 0x3FFU) < 0x280U)
				{
					raw[i] = static_cast<std::uint8_t>((i & 0x1FU) ^ 0x5AU);
				}
				else
				{
					rng = rng * 1664525U + 1013904223U;
					raw[i] = static_cast<std::uint8_t>(rng >> 24);
				}
			}

			const auto comp_size = lz4_compress_block(raw.data(), test_size, comp.data(), test_size - 1);
			bool ok = false;
			if (comp_size > 0 && comp_size < test_size)
			{
				const auto lz4_fn = reinterpret_cast<lz4_decompress_fn>(addr_lz4_decompress);
				ok = lz4_fn(comp.data(), dec.data(), static_cast<int>(test_size)) >= 0 &&
					std::memcmp(raw.data(), dec.data(), test_size) == 0;
			}

			result.store(ok ? 1 : 0, std::memory_order_release);
			return ok;
		}

		std::uint64_t fnv1a_update(std::uint64_t hash, const void* data, const std::size_t size)
		{
			const auto* bytes = static_cast<const std::uint8_t*>(data);
			for (std::size_t i = 0; i < size; ++i)
			{
				hash ^= bytes[i];
				hash *= 1099511628211ULL;
			}
			return hash;
		}

		std::uint64_t compute_zone_fingerprint(const std::uint8_t* tempdata, const char* zone_name)
		{
			std::uint64_t h = 14695981039346656037ULL;
			const auto name_len = zone_name ? std::strlen(zone_name) : 0;
			h = fnv1a_update(h, zone_name, name_len);

			const auto total_size = *reinterpret_cast<const std::uint64_t*>(tempdata + 0x130);
			const auto patch_count = *reinterpret_cast<const std::uint32_t*>(tempdata + 0x538);
			h = fnv1a_update(h, &total_size, sizeof(total_size));
			h = fnv1a_update(h, &patch_count, sizeof(patch_count));

			const auto* ff_loader = *reinterpret_cast<const std::uint8_t* const*>(tempdata + 0x5C8);
			if (ff_loader)
			{
				const auto ff_size = *reinterpret_cast<const std::uint64_t*>(ff_loader + loader_file_size_offset);
				h = fnv1a_update(h, &ff_size, sizeof(ff_size));
				const auto* inflator = *reinterpret_cast<const std::uint8_t* const*>(ff_loader + loader_inflator_offset);
				if (inflator)
				{
					h = fnv1a_update(h, inflator + 0x8E9F0, 256);
				}
			}

			const auto safe_patches = std::min<std::uint32_t>(patch_count, 32);
			for (std::uint32_t i = 0; i < safe_patches; ++i)
			{
				const auto* p_loader = *reinterpret_cast<const std::uint8_t* const*>(tempdata + 0x5F0 + i * 8);
				if (p_loader)
				{
					const auto p_size = *reinterpret_cast<const std::uint64_t*>(p_loader + loader_file_size_offset);
					h = fnv1a_update(h, &p_size, sizeof(p_size));
				}
				const auto* p_name = reinterpret_cast<const char*>(tempdata + 0x198 + i * 0x1D0);
				h = fnv1a_update(h, p_name, strnlen(p_name, 128));
			}

			return h;
		}

		struct iw8zc_header_t
		{
			std::uint32_t magic;
			std::uint32_t version;
			std::uint64_t fingerprint;
			std::uint64_t total_bytes;
			std::uint32_t block_size;
			std::uint32_t block_count;
		};

		struct iw8zc_block_desc_t
		{
			std::uint64_t offset;
			std::uint32_t comp_size;
			std::uint32_t raw_size;
		};

		struct zone_cache_reader_t
		{
			struct batch_slot_t
			{
				std::vector<std::uint8_t> raw;
				std::size_t raw_size = 0;
				std::size_t raw_pos = 0;
				bool valid = false;
			};

			HANDLE file = INVALID_HANDLE_VALUE;
			std::vector<iw8zc_block_desc_t> blocks;
			std::uint64_t total_bytes = 0;
			std::uint64_t delivered_bytes = 0;
			std::uint32_t next_block = 0;
			bool failed = false;

			batch_slot_t slots[2]{};
			int active_slot = 0;

			std::mutex prefetch_mutex;
			std::condition_variable prefetch_cv;
			std::thread prefetch_thread;
			bool prefetch_requested = false;
			bool prefetch_done = true;
			bool stop_prefetch = false;
			int prefetch_target_slot = 1;

			bool load_batch_into(const int slot_idx)
			{
				auto& slot = slots[slot_idx];
				slot.valid = false;
				slot.raw_size = 0;
				slot.raw_pos = 0;

				if (next_block >= blocks.size() || failed)
				{
					return false;
				}

				const auto start_blk = next_block;
				const auto count = std::min<std::uint32_t>(zone_cache_batch_blocks,
					static_cast<std::uint32_t>(blocks.size() - start_blk));
				next_block += count;

				const auto first_off = blocks[start_blk].offset;
				const auto& last_blk = blocks[start_blk + count - 1];
				const auto comp_span = static_cast<std::size_t>((last_blk.offset + last_blk.comp_size) - first_off);

				std::size_t total_raw = 0;
				std::vector<std::size_t> raw_offsets(count);
				for (std::uint32_t i = 0; i < count; ++i)
				{
					raw_offsets[i] = total_raw;
					total_raw += blocks[start_blk + i].raw_size;
				}

				std::vector<std::uint8_t> comp_buf(comp_span);
				LARGE_INTEGER seek_pos{};
				seek_pos.QuadPart = static_cast<LONGLONG>(first_off);
				if (!SetFilePointerEx(file, seek_pos, nullptr, FILE_BEGIN))
				{
					failed = true;
					return false;
				}

				std::size_t got_total = 0;
				while (got_total < comp_span)
				{
					DWORD got = 0;
					const auto want = static_cast<DWORD>(std::min<std::size_t>(comp_span - got_total, 16U << 20));
					if (!ReadFile(file, comp_buf.data() + got_total, want, &got, nullptr) || !got)
					{
						failed = true;
						return false;
					}
					got_total += got;
				}

				if (slot.raw.size() < total_raw)
				{
					slot.raw.resize(total_raw);
				}

				const auto lz4_fn = reinterpret_cast<lz4_decompress_fn>(addr_lz4_decompress);
				std::atomic<bool> ok{ true };
				decompress_pool.parallel_for(count, [&](const std::size_t i)
				{
					const auto& bd = blocks[start_blk + i];
					const auto* src = comp_buf.data() + static_cast<std::size_t>(bd.offset - first_off);
					auto* dst = slot.raw.data() + raw_offsets[i];
					if (bd.comp_size == bd.raw_size)
					{
						std::memcpy(dst, src, bd.raw_size);
					}
					else if (lz4_fn(src, dst, static_cast<int>(bd.raw_size)) < 0)
					{
						ok.store(false, std::memory_order_relaxed);
					}
				});

				if (!ok.load(std::memory_order_relaxed))
				{
					failed = true;
					return false;
				}

				slot.raw_size = total_raw;
				slot.valid = true;
				return true;
			}

			void start_prefetch_worker()
			{
				if (prefetch_thread.joinable())
				{
					return;
				}

				prefetch_thread = std::thread([this]()
				{
					while (true)
					{
						int target = 1;
						{
							std::unique_lock lock(prefetch_mutex);
							prefetch_cv.wait(lock, [this] { return stop_prefetch || prefetch_requested; });
							if (stop_prefetch)
							{
								return;
							}
							target = prefetch_target_slot;
							prefetch_requested = false;
						}

						load_batch_into(target);

						{
							std::lock_guard lock(prefetch_mutex);
							prefetch_done = true;
						}
						prefetch_cv.notify_all();
					}
				});
			}

			void schedule_next_prefetch()
			{
				if (next_block >= blocks.size() || failed)
				{
					return;
				}

				start_prefetch_worker();
				{
					std::lock_guard lock(prefetch_mutex);
					prefetch_target_slot = active_slot ^ 1;
					prefetch_done = false;
					prefetch_requested = true;
				}
				prefetch_cv.notify_one();
			}

			void wait_prefetch()
			{
				if (!prefetch_thread.joinable())
				{
					return;
				}
				std::unique_lock lock(prefetch_mutex);
				prefetch_cv.wait(lock, [this] { return prefetch_done; });
			}

			bool read(void* dst, const std::size_t size)
			{
				auto* out = static_cast<std::uint8_t*>(dst);
				std::size_t remaining = size;
				while (remaining > 0)
				{
					auto& cur = slots[active_slot];
					if (cur.valid && cur.raw_pos < cur.raw_size)
					{
						const auto take = std::min(remaining, cur.raw_size - cur.raw_pos);
						std::memcpy(out, cur.raw.data() + cur.raw_pos, take);
						cur.raw_pos += take;
						out += take;
						remaining -= take;
						delivered_bytes += take;
						continue;
					}

					wait_prefetch();
					const int other = active_slot ^ 1;
					if (slots[other].valid && slots[other].raw_pos < slots[other].raw_size)
					{
						active_slot = other;
						schedule_next_prefetch();
						continue;
					}

					if (!load_batch_into(active_slot))
					{
						return false;
					}
					schedule_next_prefetch();
				}

				return true;
			}

			void close()
			{
				if (prefetch_thread.joinable())
				{
					{
						std::lock_guard lock(prefetch_mutex);
						stop_prefetch = true;
					}
					prefetch_cv.notify_all();
					prefetch_thread.join();
				}
				if (file != INVALID_HANDLE_VALUE)
				{
					CloseHandle(file);
					file = INVALID_HANDLE_VALUE;
				}
			}

			~zone_cache_reader_t()
			{
				close();
			}
		};

		struct zone_cache_recorder_t
		{
			std::string zone_name;
			std::uint64_t fingerprint = 0;
			std::uint64_t expected_size = 0;
			std::uint64_t recorded_bytes = 0;
			std::vector<std::vector<std::uint8_t>> chunks;
			bool aborted = false;

			void append(const void* data, const std::size_t size)
			{
				if (aborted || !size)
				{
					return;
				}

				if (recorded_bytes + size > expected_size)
				{
					aborted = true;
					chunks.clear();
					return;
				}

				const auto* src = static_cast<const std::uint8_t*>(data);
				std::size_t rem = size;
				while (rem > 0)
				{
					if (chunks.empty() || chunks.back().size() == zone_cache_chunk_size)
					{
						chunks.emplace_back();
						chunks.back().reserve(zone_cache_chunk_size);
					}
					const auto space = zone_cache_chunk_size - chunks.back().size();
					const auto take = std::min(rem, space);
					chunks.back().insert(chunks.back().end(), src, src + take);
					src += take;
					rem -= take;
				}
				recorded_bytes += size;
			}
		};

		struct zone_cache_t
		{
			std::filesystem::path dir;
			std::mutex map_mutex;
			std::unordered_map<const void*, std::unique_ptr<zone_cache_reader_t>> active_readers;
			std::unordered_map<const void*, std::unique_ptr<zone_cache_recorder_t>> active_recorders;

			std::mutex queue_mutex;
			std::condition_variable queue_cv;
			std::deque<zone_cache_recorder_t> write_queue;
			std::uint64_t queued_bytes = 0;
			bool writer_started = false;

			void init()
			{
				dir = utils::properties::get_appdata_path() / "zone_cache";
				std::error_code ec{};
				std::filesystem::create_directories(dir, ec);
			}

			std::filesystem::path path_for_zone(const char* zone_name) const
			{
				std::string safe(zone_name ? zone_name : "");
				for (auto& c : safe)
				{
					if (!(isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-'))
					{
						c = '_';
					}
				}
				return dir / (safe + ".iw8zc");
			}

			void enforce_lru_cap() const
			{
				struct entry_t
				{
					std::filesystem::path path;
					std::uint64_t size;
					std::filesystem::file_time_type time;
				};

				std::error_code ec{};
				std::vector<entry_t> entries;
				std::uint64_t total = 0;
				for (const auto& it : std::filesystem::directory_iterator(dir, ec))
				{
					if (!it.is_regular_file(ec) || it.path().extension() != ".iw8zc")
					{
						continue;
					}
					const auto sz = it.file_size(ec);
					const auto wt = it.last_write_time(ec);
					entries.push_back({ it.path(), sz, wt });
					total += sz;
				}

				if (total <= zone_cache_max_disk_bytes)
				{
					return;
				}

				std::sort(entries.begin(), entries.end(), [](const entry_t& a, const entry_t& b)
				{
					return a.time < b.time;
				});

				for (const auto& e : entries)
				{
					if (total <= zone_cache_max_disk_bytes)
					{
						break;
					}
					if (std::filesystem::remove(e.path, ec))
					{
						total -= e.size;
					}
				}
			}

			void ensure_writer_started()
			{
				std::lock_guard lock(queue_mutex);
				if (writer_started)
				{
					return;
				}
				writer_started = true;
				std::thread([this]()
				{
					SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
					while (true)
					{
						zone_cache_recorder_t job;
						{
							std::unique_lock qlock(queue_mutex);
							queue_cv.wait(qlock, [this] { return !write_queue.empty(); });
							job = std::move(write_queue.front());
							write_queue.pop_front();
							queued_bytes -= job.recorded_bytes;
						}
						write_job(job);
					}
				}).detach();
			}

			void write_job(const zone_cache_recorder_t& job)
			{
				if (job.aborted || job.recorded_bytes < zone_cache_min_size || job.chunks.empty())
				{
					return;
				}

				const auto block_count = static_cast<std::uint32_t>(
					(job.recorded_bytes + zone_cache_block_size - 1) / zone_cache_block_size);
				std::vector<std::vector<std::uint8_t>> comp_blocks(block_count);
				std::vector<iw8zc_block_desc_t> descs(block_count);

				auto copy_slice = [&](const std::uint64_t offset, const std::uint32_t len, std::uint8_t* dst)
				{
					std::uint64_t pos = offset;
					std::uint32_t rem = len;
					std::uint32_t out_off = 0;
					while (rem > 0)
					{
						const auto ci = static_cast<std::size_t>(pos / zone_cache_chunk_size);
						const auto co = static_cast<std::size_t>(pos % zone_cache_chunk_size);
						const auto& ch_vec = job.chunks[ci];
						const auto take = static_cast<std::uint32_t>(std::min<std::size_t>(rem, ch_vec.size() - co));
						std::memcpy(dst + out_off, ch_vec.data() + co, take);
						pos += take;
						out_off += take;
						rem -= take;
					}
				};

				decompress_pool.parallel_for(block_count, [&](const std::size_t i)
				{
					const auto off = static_cast<std::uint64_t>(i) * zone_cache_block_size;
					const auto raw_size = static_cast<std::uint32_t>(
						std::min<std::uint64_t>(zone_cache_block_size, job.recorded_bytes - off));
					std::vector<std::uint8_t> raw(raw_size);
					copy_slice(off, raw_size, raw.data());

					std::vector<std::uint8_t> comp(raw_size);
					const auto comp_size = lz4_compress_block(raw.data(), raw_size, comp.data(), raw_size - 1);
					if (comp_size > 0 && comp_size < raw_size)
					{
						comp.resize(comp_size);
						comp_blocks[i] = std::move(comp);
						descs[i] = { 0, comp_size, raw_size };
					}
					else
					{
						comp_blocks[i] = std::move(raw);
						descs[i] = { 0, raw_size, raw_size };
					}
				});

				const auto header_size = sizeof(iw8zc_header_t) + block_count * sizeof(iw8zc_block_desc_t);
				std::uint64_t cur_off = header_size;
				for (std::uint32_t i = 0; i < block_count; ++i)
				{
					descs[i].offset = cur_off;
					cur_off += descs[i].comp_size;
				}

				const auto target_path = path_for_zone(job.zone_name.c_str());
				const auto tmp_path = target_path.wstring() + L".tmp";
				HANDLE h = CreateFileW(tmp_path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
				if (h == INVALID_HANDLE_VALUE)
				{
					return;
				}

				auto write_all = [&](const void* data, const std::size_t bytes) -> bool
				{
					const auto* p = static_cast<const std::uint8_t*>(data);
					std::size_t rem = bytes;
					while (rem > 0)
					{
						DWORD wrote = 0;
						const auto want = static_cast<DWORD>(std::min<std::size_t>(rem, 16U << 20));
						if (!WriteFile(h, p, want, &wrote, nullptr) || !wrote)
						{
							return false;
						}
						p += wrote;
						rem -= wrote;
					}
					return true;
				};

				iw8zc_header_t hdr{
					zone_cache_magic,
					zone_cache_version,
					job.fingerprint,
					job.recorded_bytes,
					zone_cache_block_size,
					block_count
				};

				bool ok = write_all(&hdr, sizeof(hdr)) && write_all(descs.data(), descs.size() * sizeof(iw8zc_block_desc_t));
				for (std::uint32_t i = 0; ok && i < block_count; ++i)
				{
					ok = write_all(comp_blocks[i].data(), comp_blocks[i].size());
				}

				CloseHandle(h);
				if (ok)
				{
					MoveFileExW(tmp_path.c_str(), target_path.c_str(), MOVEFILE_REPLACE_EXISTING);
					enforce_lru_cap();
				}
				else
				{
					DeleteFileW(tmp_path.c_str());
				}
			}

			void enqueue_save(zone_cache_recorder_t&& rec)
			{
				if (rec.aborted || rec.recorded_bytes < zone_cache_min_size || rec.recorded_bytes != rec.expected_size)
				{
					return;
				}

				ensure_writer_started();
				{
					std::lock_guard lock(queue_mutex);
					if (queued_bytes + rec.recorded_bytes > zone_cache_max_queue_bytes)
					{
						return;
					}
					queued_bytes += rec.recorded_bytes;
					write_queue.push_back(std::move(rec));
				}
				queue_cv.notify_one();
			}

			std::unique_ptr<zone_cache_reader_t> try_open_reader(const char* zone_name, const std::uint64_t fp, const std::uint64_t expected_size)
			{
				const auto path = path_for_zone(zone_name);
				HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
					nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
				if (h == INVALID_HANDLE_VALUE)
				{
					return nullptr;
				}

				iw8zc_header_t hdr{};
				DWORD got = 0;
				if (!ReadFile(h, &hdr, sizeof(hdr), &got, nullptr) || got != sizeof(hdr) ||
					hdr.magic != zone_cache_magic || hdr.version != zone_cache_version ||
					hdr.fingerprint != fp || hdr.total_bytes != expected_size ||
					hdr.block_size != zone_cache_block_size || hdr.block_count == 0 || hdr.block_count > 65536)
				{
					CloseHandle(h);
					return nullptr;
				}

				std::vector<iw8zc_block_desc_t> blocks(hdr.block_count);
				const auto desc_bytes = static_cast<DWORD>(blocks.size() * sizeof(iw8zc_block_desc_t));
				if (!ReadFile(h, blocks.data(), desc_bytes, &got, nullptr) || got != desc_bytes)
				{
					CloseHandle(h);
					return nullptr;
				}

				auto reader = std::make_unique<zone_cache_reader_t>();
				reader->file = h;
				reader->blocks = std::move(blocks);
				reader->total_bytes = hdr.total_bytes;
				if (!reader->load_batch_into(0))
				{
					return nullptr;
				}
				reader->schedule_next_prefetch();
				return reader;
			}
		};

		zone_cache_t& zone_cache = *new zone_cache_t();

		void db_read_xfile_stub(void* ptr, const std::size_t size)
		{
			if (tls_zc_reader)
			{
				game::DB_LoadTimes_OnFileRead(size);
				if (tls_zc_reader->read(ptr, size))
				{
					game::LoadBar_ReadResident(size);
					return;
				}
				tls_zc_reader = nullptr;
			}

			db_read_xfile_hook.invoke<void>(ptr, size);

			if (tls_zc_recorder)
			{
				tls_zc_recorder->append(ptr, size);
			}
		}

		int run_archive_with_zone_cache(utils::hook::detour& hook, void* zone_mem, void* asset_list, const char* zone_name, const bool resuming)
		{
			if (!is_dvar_enabled(opt_zone_cache, true) || !zone_mem || !zone_name || !lz4_self_test())
			{
				return hook.invoke<int>(zone_mem, asset_list, zone_name, resuming);
			}

			const auto* tempdata = *reinterpret_cast<const std::uint8_t* const*>(static_cast<const std::uint8_t*>(zone_mem) + 0x60);
			if (!tempdata)
			{
				return hook.invoke<int>(zone_mem, asset_list, zone_name, resuming);
			}

			const auto total_size = *reinterpret_cast<const std::uint64_t*>(tempdata + 0x130);
			if (total_size < zone_cache_min_size)
			{
				return hook.invoke<int>(zone_mem, asset_list, zone_name, resuming);
			}

			const auto fp = compute_zone_fingerprint(tempdata, zone_name);
			zone_cache_reader_t* reader_ptr = nullptr;
			zone_cache_recorder_t* recorder_ptr = nullptr;

			if (resuming)
			{
				std::lock_guard lock(zone_cache.map_mutex);
				if (const auto it = zone_cache.active_readers.find(tempdata); it != zone_cache.active_readers.end())
				{
					reader_ptr = it->second.get();
				}
				else if (const auto rit = zone_cache.active_recorders.find(tempdata); rit != zone_cache.active_recorders.end())
				{
					recorder_ptr = rit->second.get();
				}
			}
			else
			{
				auto reader = zone_cache.try_open_reader(zone_name, fp, total_size);
				if (reader)
				{
					reader_ptr = reader.get();
					std::lock_guard lock(zone_cache.map_mutex);
					zone_cache.active_readers[tempdata] = std::move(reader);
				}
				else
				{
					auto rec = std::make_unique<zone_cache_recorder_t>();
					rec->zone_name = zone_name;
					rec->fingerprint = fp;
					rec->expected_size = total_size;
					recorder_ptr = rec.get();
					std::lock_guard lock(zone_cache.map_mutex);
					zone_cache.active_recorders[tempdata] = std::move(rec);
				}
			}

			auto* prev_reader = tls_zc_reader;
			auto* prev_recorder = tls_zc_recorder;
			tls_zc_reader = reader_ptr;
			tls_zc_recorder = recorder_ptr;

			const auto res = hook.invoke<int>(zone_mem, asset_list, zone_name, resuming);

			tls_zc_reader = prev_reader;
			tls_zc_recorder = prev_recorder;

			if (reader_ptr && res != 1)
			{
				std::lock_guard lock(zone_cache.map_mutex);
				zone_cache.active_readers.erase(tempdata);
			}

			if (recorder_ptr && res != 1)
			{
				std::unique_ptr<zone_cache_recorder_t> finished;
				{
					std::lock_guard lock(zone_cache.map_mutex);
					const auto it = zone_cache.active_recorders.find(tempdata);
					if (it != zone_cache.active_recorders.end())
					{
						finished = std::move(it->second);
						zone_cache.active_recorders.erase(it);
					}
				}
				if (finished && res == 0)
				{
					zone_cache.enqueue_save(std::move(*finished));
				}
			}

			return res;
		}

		int load_archive_data_stub(void* zone_mem, void* asset_list, const char* zone_name, const bool resuming)
		{
			return run_archive_with_zone_cache(load_archive_data_hook, zone_mem, asset_list, zone_name, resuming);
		}

		int preload_archive_data_stub(void* zone_mem, void* asset_list, const char* zone_name, const bool resuming)
		{
			return run_archive_with_zone_cache(preload_archive_data_hook, zone_mem, asset_list, zone_name, resuming);
		}

		void* bd_nat_discovery_cfg_ctor_stub(std::uint8_t* cfg)
		{
			auto* res = bd_nat_discovery_cfg_ctor_hook.invoke<void*>(cfg);
			if (is_dvar_enabled(opt_fast_net_init, true) && cfg)
			{
				*reinterpret_cast<float*>(cfg + 0x00) = 0.05f;
				*reinterpret_cast<float*>(cfg + 0x04) = 0.5f;
				*reinterpret_cast<float*>(cfg + 0x08) = 0.25f;
				*reinterpret_cast<std::uint32_t*>(cfg + 0x14) = 1;
				*reinterpret_cast<std::uint32_t*>(cfg + 0x1C) = 50;
			}
			return res;
		}

		bool check_first_snapshot_min_delay_stub(const bool force)
		{
			if (is_dvar_enabled(opt_fast_map_load, true))
			{
				return true;
			}

			return check_first_snapshot_min_delay_hook.invoke<bool>(force);
		}

		int stream_load_sync_is_complete_stub(const float target_quality, const int unk_edx, const int max_time_sec,
			const int tr_max_time_sec, float* out_pct)
		{
			if (is_dvar_enabled(opt_fast_map_load, true) && max_time_sec == 0)
			{
				if (out_pct)
				{
					*out_pct = 100.0f;
				}
				return 2;
			}

			return stream_load_sync_is_complete_hook.invoke<int>(target_quality, unk_edx, max_time_sec, tr_max_time_sec, out_pct);
		}

		void set_raw_dvar_int(const std::uintptr_t ptr_addr, const int val)
		{
			auto* d = *reinterpret_cast<game::dvar_t**>(ptr_addr);
			if (d)
			{
				game::Dvar_SetInt(d, val);
			}
		}

		void stream_register_dvars_stub()
		{
			stream_register_dvars_hook.invoke<void>();

			set_raw_dvar_int(addr_dvar_stream_file_buffers, 32);
			set_raw_dvar_int(addr_dvar_stream_inflight_images_kb, 65536);
			set_raw_dvar_int(addr_dvar_stream_inflight_meshes_kb, 65536);
			set_raw_dvar_int(addr_dvar_stream_inflight_generics_kb, 16384);
			set_raw_dvar_int(addr_dvar_stream_max_pak_gap_kb, 1024);
			set_raw_dvar_int(addr_dvar_stream_primer_reads, 16);
			set_raw_dvar_int(addr_dvar_stream_primer_reads_load, 16);
		}

		struct xpak_key_t
		{
			std::uint64_t name_hash = 0;
			std::uint64_t file_offset = 0;
			std::uint32_t read_size = 0;

			bool operator==(const xpak_key_t& other) const
			{
				return name_hash == other.name_hash &&
					file_offset == other.file_offset &&
					read_size == other.read_size;
			}
		};

		struct xpak_key_hash_t
		{
			std::size_t operator()(const xpak_key_t& k) const noexcept
			{
				std::size_t h = static_cast<std::size_t>(k.name_hash);
				h ^= static_cast<std::size_t>(k.file_offset) + 0x9E3779B97F4A7C15ULL + (h << 6) + (h >> 2);
				h ^= static_cast<std::size_t>(k.read_size) + 0x9E3779B97F4A7C15ULL + (h << 6) + (h >> 2);
				return h;
			}
		};

		struct xpak_idx_header_t
		{
			std::uint32_t magic;
			std::uint32_t version;
		};

		struct xpak_idx_entry_t
		{
			std::uint64_t name_hash;
			std::uint64_t file_offset;
			std::uint64_t data_offset;
			std::uint32_t read_size;
			std::uint32_t reserved;
		};

		struct xpak_write_job_t
		{
			xpak_key_t key;
			std::vector<std::uint8_t> data;
		};

		struct xpak_cache_t
		{
			std::filesystem::path dir;
			std::filesystem::path bin_path;
			std::filesystem::path idx_path;

			std::shared_mutex index_lock;
			std::unordered_map<xpak_key_t, std::uint64_t, xpak_key_hash_t> index;
			std::uint64_t bin_write_offset = 0;
			bool initialized = false;
			bool idx_has_header = false;

			std::mutex pending_mutex;
			std::unordered_map<const void*, xpak_key_t> pending_reads;

			std::mutex queue_mutex;
			std::condition_variable queue_cv;
			std::deque<xpak_write_job_t> write_queue;
			std::uint64_t queued_bytes = 0;
			bool writer_started = false;

			worker_pool_t io_pool{};

			void init()
			{
				dir = utils::properties::get_appdata_path() / "xpak_cache";
				std::error_code ec{};
				std::filesystem::create_directories(dir, ec);
				bin_path = dir / "xpak_cache.bin";
				idx_path = dir / "xpak_cache.idx";

				io_pool.max_threads = 4;
				io_pool.thread_priority = THREAD_PRIORITY_ABOVE_NORMAL;

				std::uint64_t bin_size = 0;
				HANDLE hbin = CreateFileW(bin_path.c_str(), GENERIC_READ,
					FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
					OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
				if (hbin != INVALID_HANDLE_VALUE)
				{
					LARGE_INTEGER li{};
					if (GetFileSizeEx(hbin, &li) && li.QuadPart > 0)
					{
						bin_size = static_cast<std::uint64_t>(li.QuadPart);
					}
					CloseHandle(hbin);
				}

				std::unique_lock lock(index_lock);
				bin_write_offset = bin_size;

				HANDLE hidx = CreateFileW(idx_path.c_str(), GENERIC_READ,
					FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
					OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
				if (hidx != INVALID_HANDLE_VALUE)
				{
					xpak_idx_header_t hdr{};
					DWORD got = 0;
					if (ReadFile(hidx, &hdr, sizeof(hdr), &got, nullptr) && got == sizeof(hdr) &&
						hdr.magic == xpak_cache_magic && hdr.version == xpak_cache_version)
					{
						idx_has_header = true;
						xpak_idx_entry_t batch[256]{};
						while (ReadFile(hidx, batch, sizeof(batch), &got, nullptr) && got >= sizeof(xpak_idx_entry_t))
						{
							const auto count = got / sizeof(xpak_idx_entry_t);
							for (std::size_t i = 0; i < count; ++i)
							{
								const auto& e = batch[i];
								if (e.read_size > 0 && e.read_size <= xpak_cache_max_read &&
									e.data_offset + e.read_size <= bin_size)
								{
									index[{ e.name_hash, e.file_offset, e.read_size }] = e.data_offset;
								}
							}
						}
					}
					CloseHandle(hidx);
				}

				initialized = true;
			}

			bool try_lookup(const xpak_key_t& key, std::uint64_t& out_offset)
			{
				if (!initialized)
				{
					return false;
				}

				std::shared_lock lock(index_lock);
				const auto it = index.find(key);
				if (it == index.end())
				{
					return false;
				}
				out_offset = it->second;
				return true;
			}

			void ensure_writer_started()
			{
				std::lock_guard lock(queue_mutex);
				if (writer_started)
				{
					return;
				}
				writer_started = true;
				std::thread([this]()
				{
					SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
					writer_loop();
				}).detach();
			}

			void writer_loop()
			{
				HANDLE hbin = CreateFileW(bin_path.c_str(), GENERIC_WRITE,
					FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
					OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
				HANDLE hidx = CreateFileW(idx_path.c_str(), GENERIC_WRITE,
					FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
					OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);

				if (hbin == INVALID_HANDLE_VALUE || hidx == INVALID_HANDLE_VALUE)
				{
					if (hbin != INVALID_HANDLE_VALUE) CloseHandle(hbin);
					if (hidx != INVALID_HANDLE_VALUE) CloseHandle(hidx);
					return;
				}

				LARGE_INTEGER end_pos{};
				end_pos.QuadPart = static_cast<LONGLONG>(bin_write_offset);
				SetFilePointerEx(hbin, end_pos, nullptr, FILE_BEGIN);

				if (!idx_has_header)
				{
					LARGE_INTEGER zero{};
					SetFilePointerEx(hidx, zero, nullptr, FILE_BEGIN);
					SetEndOfFile(hidx);
					xpak_idx_header_t hdr{ xpak_cache_magic, xpak_cache_version };
					DWORD wrote = 0;
					if (WriteFile(hidx, &hdr, sizeof(hdr), &wrote, nullptr) && wrote == sizeof(hdr))
					{
						idx_has_header = true;
					}
				}
				else
				{
					LARGE_INTEGER zero{};
					SetFilePointerEx(hidx, zero, nullptr, FILE_END);
				}

				while (true)
				{
					xpak_write_job_t job;
					{
						std::unique_lock qlock(queue_mutex);
						queue_cv.wait(qlock, [this] { return !write_queue.empty(); });
						job = std::move(write_queue.front());
						write_queue.pop_front();
						queued_bytes -= job.data.size();
					}

					{
						std::shared_lock lock(index_lock);
						if (index.find(job.key) != index.end())
						{
							continue;
						}
						if (bin_write_offset + job.data.size() > xpak_cache_max_disk_bytes)
						{
							continue;
						}
					}

					const std::uint64_t data_offset = bin_write_offset;
					DWORD wrote = 0;
					if (!WriteFile(hbin, job.data.data(), static_cast<DWORD>(job.data.size()), &wrote, nullptr) ||
						wrote != job.data.size())
					{
						continue;
					}

					xpak_idx_entry_t entry{
						job.key.name_hash,
						job.key.file_offset,
						data_offset,
						job.key.read_size,
						0
					};
					if (!WriteFile(hidx, &entry, sizeof(entry), &wrote, nullptr) || wrote != sizeof(entry))
					{
						continue;
					}

					std::unique_lock lock(index_lock);
					bin_write_offset = data_offset + job.data.size();
					index[job.key] = data_offset;
				}
			}

			void enqueue_write(const xpak_key_t& key, const std::uint8_t* data, const std::uint32_t size)
			{
				if (!initialized || !data || size == 0 || size > xpak_cache_max_read)
				{
					return;
				}

				{
					std::shared_lock lock(index_lock);
					if (bin_write_offset + size > xpak_cache_max_disk_bytes || index.find(key) != index.end())
					{
						return;
					}
				}

				ensure_writer_started();
				{
					std::lock_guard lock(queue_mutex);
					if (queued_bytes + size > xpak_cache_max_queue_bytes)
					{
						return;
					}
					xpak_write_job_t job;
					job.key = key;
					job.data.assign(data, data + size);
					queued_bytes += size;
					write_queue.push_back(std::move(job));
				}
				queue_cv.notify_one();
			}

			bool read_from_cache(const std::uint64_t data_offset, std::uint8_t* dst, const std::uint32_t size)
			{
				struct tls_bin_handle_t
				{
					HANDLE h = INVALID_HANDLE_VALUE;
					~tls_bin_handle_t()
					{
						if (h != INVALID_HANDLE_VALUE)
						{
							CloseHandle(h);
						}
					}
				};

				thread_local tls_bin_handle_t tls_handle{};
				if (tls_handle.h == INVALID_HANDLE_VALUE)
				{
					tls_handle.h = CreateFileW(bin_path.c_str(), GENERIC_READ,
						FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
						OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
					if (tls_handle.h == INVALID_HANDLE_VALUE)
					{
						return false;
					}
				}

				std::uint32_t got_total = 0;
				while (got_total < size)
				{
					OVERLAPPED ov{};
					const auto off = data_offset + got_total;
					ov.Offset = static_cast<DWORD>(off);
					ov.OffsetHigh = static_cast<DWORD>(off >> 32);
					DWORD got = 0;
					if (!ReadFile(tls_handle.h, dst + got_total, size - got_total, &got, &ov) || !got)
					{
						return false;
					}
					got_total += got;
				}

				return true;
			}
		};

		xpak_cache_t& xpak_cache = *new xpak_cache_t();

		bool stream_loader_queue_read_stub(std::uint8_t* loader, const std::uint32_t slot_idx,
			const std::uint32_t xpak_idx, const std::uint64_t file_offset, const std::uint64_t read_size,
			std::uint8_t* cb_obj)
		{
			if (!is_dvar_enabled(opt_xpak_cache, true) || !loader || !cb_obj ||
				read_size == 0 || read_size > xpak_cache_max_read)
			{
				return stream_loader_queue_read_hook.invoke<bool>(loader, slot_idx, xpak_idx, file_offset, read_size, cb_obj);
			}

			const auto get_name = reinterpret_cast<xpak_get_name_fn>(addr_xpak_get_name);
			const char* xpak_name = get_name(xpak_idx);
			if (!xpak_name || !xpak_name[0] || std::strcmp(xpak_name, "XPAK NOT LOADED") == 0)
			{
				return stream_loader_queue_read_hook.invoke<bool>(loader, slot_idx, xpak_idx, file_offset, read_size, cb_obj);
			}

			auto* slot = *reinterpret_cast<std::uint8_t**>(loader + 0x08) + static_cast<std::size_t>(slot_idx) * 0x40;
			if (*reinterpret_cast<std::int32_t*>(slot + 0x30) != -1 ||
				read_size > *reinterpret_cast<std::uint64_t*>(loader + 0x10))
			{
				return false;
			}

			const auto name_hash = fnv1a_update(14695981039346656037ULL, xpak_name, std::strlen(xpak_name));
			const xpak_key_t key{ name_hash, file_offset, static_cast<std::uint32_t>(read_size) };

			std::uint64_t data_offset = 0;
			if (xpak_cache.try_lookup(key, data_offset))
			{
				*reinterpret_cast<void**>(slot + 0x00) = reinterpret_cast<void*>(addr_stream_loader_dummy_cb);
				if (auto old_op = *reinterpret_cast<stream_cb_op_fn*>(slot + 0x08))
				{
					old_op(slot + 0x10, nullptr, 0);
				}
				*reinterpret_cast<void**>(slot + 0x08) = nullptr;
				if (auto new_op = *reinterpret_cast<stream_cb_op_fn*>(cb_obj + 0x08))
				{
					new_op(slot + 0x10, cb_obj + 0x10, 1);
				}
				*reinterpret_cast<void**>(slot + 0x00) = *reinterpret_cast<void**>(cb_obj + 0x00);
				*reinterpret_cast<void**>(slot + 0x08) = *reinterpret_cast<void**>(cb_obj + 0x08);
				*reinterpret_cast<std::int32_t*>(slot + 0x30) = 0x7FFFFFFE;

				auto* dst_buf = *reinterpret_cast<std::uint8_t**>(slot + 0x38);
				const auto req_size = static_cast<std::uint32_t>(read_size);
				xpak_cache.io_pool.enqueue([data_offset, dst_buf, req_size, slot]()
				{
					if (dst_buf && xpak_cache.read_from_cache(data_offset, dst_buf, req_size))
					{
						stream_loader_read_complete_hook.invoke<void>(0, 8, static_cast<std::uint64_t>(req_size), slot);
					}
					else
					{
						stream_loader_read_complete_hook.invoke<void>(0, 0, 0ULL, slot);
					}
				});

				return true;
			}

			{
				std::lock_guard lock(xpak_cache.pending_mutex);
				xpak_cache.pending_reads[slot] = key;
			}

			const bool ok = stream_loader_queue_read_hook.invoke<bool>(loader, slot_idx, xpak_idx, file_offset, read_size, cb_obj);
			if (!ok)
			{
				std::lock_guard lock(xpak_cache.pending_mutex);
				xpak_cache.pending_reads.erase(slot);
			}
			return ok;
		}

		void stream_loader_read_complete_stub(const int req_id, const int status,
			const std::uint64_t bytes_read, std::uint8_t* slot)
		{
			xpak_key_t key{};
			bool found = false;
			{
				std::lock_guard lock(xpak_cache.pending_mutex);
				const auto it = xpak_cache.pending_reads.find(slot);
				if (it != xpak_cache.pending_reads.end())
				{
					key = it->second;
					found = true;
					xpak_cache.pending_reads.erase(it);
				}
			}

			if (found && status == 8 && bytes_read == key.read_size)
			{
				const auto* dst_buf = *reinterpret_cast<const std::uint8_t* const*>(slot + 0x38);
				if (dst_buf)
				{
					xpak_cache.enqueue_write(key, dst_buf, static_cast<std::uint32_t>(bytes_read));
				}
			}

			stream_loader_read_complete_hook.invoke<void>(req_id, status, bytes_read, slot);
		}
	}

	void worker_pool_t::ensure_started()
	{
		std::lock_guard _(mutex);
		if (started)
		{
			return;
		}

		const auto hw = std::thread::hardware_concurrency();
		const auto base = hw > 1 ? hw - 1 : 2;
		const auto count = std::clamp<std::size_t>(base, 2, max_threads);
		worker_count = count;
		const int prio = thread_priority;
		for (std::size_t i = 0; i < count; ++i)
		{
			std::thread([this, prio]()
			{
				if (prio != THREAD_PRIORITY_NORMAL)
				{
					SetThreadPriority(GetCurrentThread(), prio);
				}

				while (true)
				{
					std::function<void()> job;
					{
						std::unique_lock lock(mutex);
						cv.wait(lock, [this] { return !tasks.empty(); });
						job = std::move(tasks.front());
						tasks.pop_front();
					}
					job();
				}
			}).detach();
		}
		started = true;
	}

	void worker_pool_t::enqueue(std::function<void()> job)
	{
		ensure_started();
		{
			std::lock_guard _(mutex);
			tasks.push_back(std::move(job));
		}
		cv.notify_one();
	}

	void worker_pool_t::dispatch_parallel(const std::size_t count, void* ctx, void (*invoke)(void*, std::size_t))
	{
		if (count <= 1)
		{
			if (count == 1)
			{
				invoke(ctx, 0);
			}
			return;
		}

		ensure_started();

		const std::size_t num_helpers = std::min(worker_count, count - 1);
		parallel_batch_t batch{};
		batch.count = count;
		batch.invoke = invoke;
		batch.ctx = ctx;
		batch.remaining = num_helpers + 1;

		auto run_worker = [&batch]()
		{
			while (true)
			{
				const auto idx = batch.next.fetch_add(1, std::memory_order_relaxed);
				if (idx >= batch.count)
				{
					break;
				}
				batch.invoke(batch.ctx, idx);
			}

			std::lock_guard lock(batch.done_mutex);
			if (--batch.remaining == 0)
			{
				batch.done_cv.notify_one();
			}
		};

		{
			std::lock_guard _(mutex);
			for (std::size_t w = 0; w < num_helpers; ++w)
			{
				tasks.push_front(run_worker);
			}
		}
		cv.notify_all();

		while (true)
		{
			const auto idx = batch.next.fetch_add(1, std::memory_order_relaxed);
			if (idx >= batch.count)
			{
				break;
			}
			batch.invoke(batch.ctx, idx);
		}

		std::unique_lock lock(batch.done_mutex);
		if (--batch.remaining > 0)
		{
			batch.done_cv.wait(lock, [&batch] { return batch.remaining == 0; });
		}
	}

	void begin_zone_load(const char*)
	{
		zone_load_start_ms = is_dvar_enabled(opt_profile_loads, true) ? now_ms() : 0;

		zone_load_prev_priority = GetThreadPriority(GetCurrentThread());
		if (zone_load_prev_priority < THREAD_PRIORITY_ABOVE_NORMAL)
		{
			SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
		}
	}

	void end_zone_load(const char* zone_name)
	{
		if (zone_load_prev_priority < THREAD_PRIORITY_ABOVE_NORMAL)
		{
			SetThreadPriority(GetCurrentThread(), zone_load_prev_priority);
		}

		if (zone_load_start_ms != 0 && zone_name)
		{
			const auto dt = now_ms() - zone_load_start_ms;
			if (dt >= 50)
			{
				console::info("[opt] zone %s loaded in %lld ms (t+%llu ms)\n",
					zone_name, dt, elapsed_ms_since_start());
			}
		}

		zone_load_start_ms = 0;
	}

	std::uint64_t elapsed_ms_since_start()
	{
		return static_cast<std::uint64_t>(
			std::chrono::duration_cast<std::chrono::milliseconds>(opt_clock::now() - process_start_time).count());
	}

	unsigned long filter_create_file_w_flags(const wchar_t* name, const unsigned long access, const unsigned long flags)
	{
		if (!is_dvar_enabled(opt_buffered_casc_io, true))
		{
			return flags;
		}

		if ((access & (GENERIC_READ | GENERIC_ALL | FILE_READ_DATA)) && is_casc_data_path(name))
		{
			return (flags & ~FILE_FLAG_NO_BUFFERING) | FILE_FLAG_SEQUENTIAL_SCAN;
		}

		return flags;
	}

	void track_file_open(void* handle, const wchar_t* name, const unsigned long access, const unsigned long)
	{
		if (is_dvar_enabled(opt_hdd_prefetch, true))
		{
			prefetcher.on_open(static_cast<HANDLE>(handle), name, access);
		}
	}

	bool should_skip_intro()
	{
		return is_dvar_enabled(opt_skip_intro, true);
	}

	class component final : public component_interface
	{
	public:
		void* load_import(const std::string& library, const std::string& function) override
		{
			if (!_stricmp(library.data(), "KERNEL32.dll"))
			{
				if (function == "ReadFile") return read_file_stub;
				if (function == "ReadFileEx") return read_file_ex_stub;
				if (function == "CloseHandle") return close_handle_stub;
			}

			return nullptr;
		}

		void post_start() override
		{
			process_start_time = opt_clock::now();
			prefetcher.init();
		}

		void post_load() override
		{
			console::info("[opt] post_load at +%llu ms (SHA-NI: %s)\n",
				elapsed_ms_since_start(), has_sha_ni() ? "enabled" : "fallback");

			decompress_pool.ensure_started();
			zone_cache.init();
			xpak_cache.init();

			db_sha256_hook.create(game::DB_SHA256, db_sha256_stub);
			xpak_verify_pakfile_hook.create(game::XPak_VerifyPakfile, xpak_verify_pakfile_stub);
			db_auth_load_verify_chunk_hook.create(game::DB_AuthLoad_VerifyChunk, db_auth_load_verify_chunk_stub);
			db_auth_load_inflate_hook.create(game::DB_AuthLoad_Inflate, db_auth_load_inflate_stub);
			db_read_data_auth_cmp_hook.create(game::DB_AsyncIWFileLoad_ReadDataAuthCmp, db_read_data_auth_cmp_stub);
			stream_decompressor_step_hook.create(addr_stream_decompressor_step, stream_decompressor_step_stub);
			load_archive_data_hook.create(game::Load_ArchiveData, load_archive_data_stub);
			preload_archive_data_hook.create(addr_preload_archive_data, preload_archive_data_stub);
			db_read_xfile_hook.create(game::DB_ReadXFile, db_read_xfile_stub);
			stream_register_dvars_hook.create(addr_stream_register_dvars, stream_register_dvars_stub);
			stream_loader_queue_read_hook.create(addr_stream_loader_queue_read, stream_loader_queue_read_stub);
			stream_loader_read_complete_hook.create(addr_stream_loader_read_complete, stream_loader_read_complete_stub);
		}

		void post_unpack() override
		{
			console::info("[opt] post_unpack at +%llu ms\n", elapsed_ms_since_start());

			apply_boot_dvar_overrides();

			constexpr std::uint8_t ret_false[] = { 0x30, 0xC0, 0xC3 };
			utils::hook::copy(addr_aftermath_init_1, ret_false, sizeof(ret_false));
			utils::hook::copy(addr_aftermath_init_2, ret_false, sizeof(ret_false));

			bd_nat_discovery_cfg_ctor_hook.create(addr_bd_nat_discovery_cfg_ctor, bd_nat_discovery_cfg_ctor_stub);
			check_first_snapshot_min_delay_hook.create(addr_check_first_snapshot_min_delay, check_first_snapshot_min_delay_stub);
			stream_load_sync_is_complete_hook.create(addr_stream_load_sync_is_complete, stream_load_sync_is_complete_stub);
			cmd_exec_from_fastfile_hook.create(game::Cmd_Exec_ExecuteFromFastfile, cmd_exec_from_fastfile_stub);
			alwaysloaded_update_hook.create(game::Stream_AlwaysLoaded_Update, alwaysloaded_update_stub);
			alwaysloaded_timed_out_hook.create(game::Stream_AlwaysLoaded_TimedOut, alwaysloaded_timed_out_stub);

			scheduler::once([]()
			{
				db_verify_zone_hashes = game::Dvar_RegisterBool("db_verifyZoneHashes", false, game::DVAR_FLAG_SAVED,
					"Verify SHA-256 of signed fastfile chunks while loading");
				db_verify_xpak_hashes = game::Dvar_RegisterBool("db_verifyXPakHashes", false, game::DVAR_FLAG_SAVED,
					"Verify SHA-256 and RSA signature of xpak files while mounting");
				opt_profile_loads = game::Dvar_RegisterBool("opt_profileLoads", true, game::DVAR_FLAG_SAVED,
					"Log boot milestones and per-zone load timings");
				opt_disable_frontend_scene = game::Dvar_RegisterBool("opt_disableFrontendScene", true, game::DVAR_FLAG_SAVED,
					"Disable the 3D frontend scene for faster startup");
				opt_parallel_decompress = game::Dvar_RegisterBool("opt_parallelDecompress", true, game::DVAR_FLAG_SAVED,
					"Decompress fastfile IWC blocks in parallel across CPU cores");
				opt_parallel_stream_decompress = game::Dvar_RegisterBool("opt_parallelStreamDecompress", true, game::DVAR_FLAG_SAVED,
					"Decompress XPAK stream block groups in parallel across CPU cores");
				opt_buffered_casc_io = game::Dvar_RegisterBool("opt_bufferedCascIo", true, game::DVAR_FLAG_SAVED,
					"Allow OS page cache and sequential read-ahead on CASC data files");
				opt_hdd_prefetch = game::Dvar_RegisterBool("opt_hddPrefetch", true, game::DVAR_FLAG_SAVED,
					"Prefetch recorded game reads in elevator order on startup");
				opt_skip_intro = game::Dvar_RegisterBool("opt_skipIntro", true, game::DVAR_FLAG_SAVED,
					"Skip startup intro video on launch");
				opt_zone_cache = game::Dvar_RegisterBool("opt_zoneCache", true, game::DVAR_FLAG_SAVED,
					"Cache post-patch fastfile streams with parallel LZ4 decompression");
				opt_fast_net_init = game::Dvar_RegisterBool("opt_fastNetInit", true, game::DVAR_FLAG_SAVED,
					"Reduce local NAT discovery timeout for faster startup");
				opt_fast_map_load = game::Dvar_RegisterBool("opt_fastMapLoad", true, game::DVAR_FLAG_SAVED,
					"Skip artificial minimum loading screen delay and stream sync floor");
				opt_xpak_cache = game::Dvar_RegisterBool("opt_xpakCache", true, game::DVAR_FLAG_SAVED,
					"Cache StreamLoader XPAK reads in local appdata for faster alwaysloaded streaming");
			}, scheduler::pipeline::renderer);
		}
	};
}

REGISTER_COMPONENT(optimization::component)
