#include <std_include.hpp>
#include "tls.hpp"

#include <TlHelp32.h>
#include <utils/nt.hpp>
#include <utils/binary_resource.hpp>
#include <utils/hook.hpp>

extern "C" ULONG _tls_index;

namespace tls
{
	namespace
	{
		utils::binary_resource tls_dll_file(TLS_DLL, "iw8-tlsdll.dll");
		DWORD client_tls_index = TLS_OUT_OF_INDEXES;
		const void* game_tls_template{};
		size_t game_tls_size{};
		HMODULE game_module{};
		PIMAGE_TLS_CALLBACK* game_callbacks{};
		bool callbacks_enabled = false;

		// The game maps a private copy of gdi32.dll and invokes its exports
		// directly. Delay-loaded imports inside such a copy cannot be resolved by
		// the native loader because the private mapping is not a registered
		// module, so LdrResolveDelayLoadedAPI returns null and the delay thunk
		// jumps to address zero. Resolve those imports through the normal
		// LoadLibrary/GetProcAddress path when the native resolver declines.
		struct image_delayload_descriptor
		{
			uint32_t attributes;
			uint32_t dll_name_rva;
			uint32_t module_handle_rva;
			uint32_t import_address_table_rva;
			uint32_t import_name_table_rva;
			uint32_t bound_import_address_table_rva;
			uint32_t unload_information_table_rva;
			uint32_t time_date_stamp;
		};

		utils::hook::detour resolve_delay_loaded_api_hook;

		void* resolve_private_delay_import(const void* parent, const image_delayload_descriptor* descriptor,
			void* thunk)
		{
			if (!parent || !descriptor || !thunk || !(descriptor->attributes & 1))
			{
				return nullptr;
			}

			auto* const base = static_cast<uint8_t*>(const_cast<void*>(parent));
			const auto* const dll_name = reinterpret_cast<const char*>(base + descriptor->dll_name_rva);
			auto* const module_slot = reinterpret_cast<HMODULE*>(base + descriptor->module_handle_rva);
			auto* const iat = reinterpret_cast<ULONG_PTR*>(base + descriptor->import_address_table_rva);
			const auto* const int_table = reinterpret_cast<const ULONG_PTR*>(base + descriptor->import_name_table_rva);
			auto* const thunk_entry = static_cast<ULONG_PTR*>(thunk);

			if (thunk_entry < iat)
			{
				return nullptr;
			}

			const auto index = static_cast<size_t>(thunk_entry - iat);
			const auto name_entry = int_table[index];
			if (!name_entry)
			{
				return nullptr;
			}

			HMODULE module = *module_slot;
			if (!module)
			{
				module = LoadLibraryA(dll_name);
				if (!module)
				{
					return nullptr;
				}
				*module_slot = module;
			}

			FARPROC procedure{};
			if (name_entry & (1ull << 63))
			{
				procedure = GetProcAddress(module, reinterpret_cast<LPCSTR>(name_entry & 0xFFFF));
			}
			else
			{
				const auto* const import = reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(base + name_entry);
				procedure = GetProcAddress(module, reinterpret_cast<LPCSTR>(import->Name));
			}

			if (!procedure)
			{
				return nullptr;
			}

			*thunk_entry = reinterpret_cast<ULONG_PTR>(procedure);
			return procedure;
		}

		void* WINAPI resolve_delay_loaded_api(void* parent, const image_delayload_descriptor* descriptor,
			void* failure_dll_hook, void* failure_system_hook, void* thunk, const unsigned long flags)
		{
			const auto result = resolve_delay_loaded_api_hook.invoke<void*>(
				parent, descriptor, failure_dll_hook, failure_system_hook, thunk, flags);

			if (result)
			{
				return result;
			}

			thread_local bool resolving = false;
			if (resolving)
			{
				return nullptr;
			}

			resolving = true;
			const auto resolved = resolve_private_delay_import(parent, descriptor, thunk);
			resolving = false;
			return resolved;
		}

		void install_delay_load_support()
		{
			const utils::nt::library ntdll("ntdll.dll");
			const auto target = ntdll.get_proc<void*>("LdrResolveDelayLoadedAPI");
			if (!target)
			{
				throw std::runtime_error("Unable to locate LdrResolveDelayLoadedAPI");
			}

			resolve_delay_loaded_api_hook.create(target, reinterpret_cast<void*>(&resolve_delay_loaded_api));
		}

		void swap_tls_blocks(void** tls_array)
		{
			std::memmove(tls_array[client_tls_index], game_tls_template, game_tls_size);
			auto* const client_data = tls_array[0];
			tls_array[0] = tls_array[client_tls_index];
			tls_array[client_tls_index] = client_data;
		}

		void run_callbacks(const DWORD reason, void* reserved)
		{
			if (!callbacks_enabled) return;

			for (auto* callback = game_callbacks; callback && *callback; ++callback)
			{
				(*callback)(game_module, reason, reserved);
			}
		}

		void NTAPI tls_callback(void*, const DWORD reason, void* reserved)
		{
			if (reason == DLL_THREAD_ATTACH && client_tls_index != TLS_OUT_OF_INDEXES)
			{
				swap_tls_blocks(reinterpret_cast<void**>(__readgsqword(0x58)));
			}

			if (reason != DLL_PROCESS_ATTACH)
			{
				run_callbacks(reason, reserved);
			}
		}

		struct thread_basic_information
		{
			NTSTATUS exit_status;
			void* teb;
			CLIENT_ID client_id;
			ULONG_PTR affinity_mask;
			LONG priority;
			LONG base_priority;
		};

		static_assert(sizeof(thread_basic_information) == 0x30);

		void relocate_client_tls(const DWORD index)
		{
			if (_tls_index != 0 || index == 0 || index == TLS_OUT_OF_INDEXES)
			{
				throw std::runtime_error("Unexpected TLS indices: client=" + std::to_string(_tls_index) + ", DLL=" + std::to_string(index));
			}

			const utils::nt::library ntdll("ntdll.dll");
			const auto query_thread = ntdll.get_proc<NTSTATUS(NTAPI*)(HANDLE, THREADINFOCLASS, void*, ULONG, ULONG*)>(
				"NtQueryInformationThread");
			if (!query_thread)
			{
				throw std::runtime_error("Unable to query startup thread TLS");
			}

			const utils::nt::handle<INVALID_HANDLE_VALUE> snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
			if (!snapshot)
			{
				throw std::runtime_error("Unable to enumerate startup threads");
			}

			struct startup_thread
			{
				utils::nt::handle<> handle;
				bool suspended{};
			};

			std::vector<startup_thread> threads;
			THREADENTRY32 entry{};
			entry.dwSize = sizeof(entry);
			if (Thread32First(snapshot, &entry))
			{
				do
				{
					if (entry.th32OwnerProcessID != GetCurrentProcessId() || entry.th32ThreadID == GetCurrentThreadId())
					{
						continue;
					}

					const auto thread = OpenThread(THREAD_QUERY_INFORMATION | THREAD_SUSPEND_RESUME, FALSE, entry.th32ThreadID);
					if (thread)
					{
						threads.push_back({utils::nt::handle<>(thread), false});
					}
				} while (Thread32Next(snapshot, &entry));
			}

			// No allocations or loader calls while startup threads are suspended.
			for (auto& thread : threads)
			{
				thread.suspended = SuspendThread(thread.handle) != DWORD(-1);
			}

			client_tls_index = index;
			for (auto& thread : threads)
			{
				if (!thread.suspended) continue;

				thread_basic_information info{};
				if (query_thread(thread.handle, static_cast<THREADINFOCLASS>(0), &info, sizeof(info), nullptr) >= 0)
				{
					auto** const tls_array = *reinterpret_cast<void***>(static_cast<uint8_t*>(info.teb) + 0x58);
					if (tls_array && tls_array[0] && tls_array[index])
					{
						swap_tls_blocks(tls_array);
					}
				}
			}

			swap_tls_blocks(reinterpret_cast<void**>(__readgsqword(0x58)));
			_tls_index = index;

			for (auto& thread : threads)
			{
				if (thread.suspended) ResumeThread(thread.handle);
			}
		}
	}

	PIMAGE_TLS_DIRECTORY allocate_tls_index()
	{
		static auto already_allocated = false;
		if (already_allocated)
		{
			throw std::runtime_error("Currently only a single allocation is supported!");
		}

		const auto dll_path = tls_dll_file.get_extracted_file();
		const auto tls_dll = utils::nt::library::load(dll_path);
		if (!tls_dll)
		{
			throw std::runtime_error("Failed to load TLS DLL");
		}

		const auto tls_rva = tls_dll.get_optional_header()->DataDirectory[IMAGE_DIRECTORY_ENTRY_TLS].VirtualAddress;
		if (!tls_rva)
		{
			throw std::runtime_error("TLS DLL is invalid");
		}

		already_allocated = true;
		return PIMAGE_TLS_DIRECTORY(tls_dll.get_ptr() + tls_rva);
	}

	void prepare_game_tls(const utils::nt::library& library, PIMAGE_TLS_DIRECTORY target_tls)
	{
		const auto* entry = &library.get_optional_header()->DataDirectory[IMAGE_DIRECTORY_ENTRY_TLS];
		if (!entry->Size) return;

		auto* const source_tls = PIMAGE_TLS_DIRECTORY(library.get_ptr() + entry->VirtualAddress);
		const auto tls_size = source_tls->EndAddressOfRawData - source_tls->StartAddressOfRawData;
		const auto tls_capacity = target_tls->EndAddressOfRawData - target_tls->StartAddressOfRawData;
		if (tls_size > tls_capacity || source_tls->SizeOfZeroFill > tls_capacity - tls_size)
		{
			throw std::runtime_error("Game TLS exceeds the TLS DLL capacity");
		}

		const auto index = *reinterpret_cast<DWORD*>(target_tls->AddressOfIndex);
		DWORD old_protect;
		if (!VirtualProtect(PVOID(target_tls->StartAddressOfRawData), size_t(tls_capacity), PAGE_READWRITE, &old_protect))
		{
			throw std::runtime_error("Failed to prepare TLS DLL template");
		}

		std::memmove(PVOID(target_tls->StartAddressOfRawData), PVOID(source_tls->StartAddressOfRawData), size_t(tls_size));
		std::memset(reinterpret_cast<char*>(target_tls->StartAddressOfRawData) + tls_size, 0, source_tls->SizeOfZeroFill);
		VirtualProtect(PVOID(target_tls->StartAddressOfRawData), size_t(tls_capacity), old_protect, &old_protect);

		auto* const tls_base = reinterpret_cast<void**>(__readgsqword(0x58))[index];
		std::memmove(tls_base, PVOID(source_tls->StartAddressOfRawData), size_t(tls_size));
		std::memset(static_cast<char*>(tls_base) + tls_size, 0, source_tls->SizeOfZeroFill);
		utils::hook::set<DWORD>(source_tls->AddressOfIndex, 0);

		game_module = library.get_handle();
		game_callbacks = reinterpret_cast<PIMAGE_TLS_CALLBACK*>(source_tls->AddressOfCallBacks);
		game_tls_template = PVOID(target_tls->StartAddressOfRawData);
		game_tls_size = size_t(tls_size + source_tls->SizeOfZeroFill);

		// IW8's optimized EXE code reads slot zero directly. Keep the game's
		// DLL-backed block there and move the client's original block to index.
		relocate_client_tls(index);
	}

	void start_callbacks()
	{
		install_delay_load_support();
		callbacks_enabled = true;
		run_callbacks(DLL_PROCESS_ATTACH, nullptr);
	}
}

#pragma section(".CRT$XLB", long, read)
extern "C" __declspec(allocate(".CRT$XLB")) PIMAGE_TLS_CALLBACK iw8_tls_callback = tls::tls_callback;
#pragma comment(linker, "/include:iw8_tls_callback")
