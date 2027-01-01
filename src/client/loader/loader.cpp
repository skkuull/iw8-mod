#include <std_include.hpp>
#include "loader.hpp"
#include "tls.hpp"

#include <utils/string.hpp>
#include <utils/hook.hpp>

namespace
{
	constexpr uint64_t game_image_base = 0x140000000;

	utils::hook::detour nt_map_view_of_section_hook;
	thread_local bool map_at_game_base = false;

	NTSTATUS NTAPI nt_map_view_of_section_stub(HANDLE section, HANDLE process, void** base, ULONG_PTR zero_bits,
		SIZE_T commit_size, LARGE_INTEGER* offset, SIZE_T* view_size, DWORD inherit, ULONG allocation_type, ULONG protect)
	{
		if (map_at_game_base && base && !*base)
		{
			map_at_game_base = false;

			const auto original_size = view_size ? *view_size : 0;
			*base = reinterpret_cast<void*>(game_image_base);

			const auto status = nt_map_view_of_section_hook.invoke<NTSTATUS>(section, process, base, zero_bits,
				commit_size, offset, view_size, inherit, allocation_type, protect);
			if (NT_SUCCESS(status))
			{
				return status;
			}

			*base = nullptr;
			if (view_size)
			{
				*view_size = original_size;
			}
		}

		return nt_map_view_of_section_hook.invoke<NTSTATUS>(section, process, base, zero_bits,
			commit_size, offset, view_size, inherit, allocation_type, protect);
	}

	utils::nt::library load_at_game_base(const std::string& filename)
	{
		const utils::nt::library ntdll{"ntdll.dll"};
		nt_map_view_of_section_hook.create(ntdll.get_proc<void*>("NtMapViewOfSection"), nt_map_view_of_section_stub);

		map_at_game_base = true;
		const auto target = utils::nt::library::load(filename);
		const auto error = GetLastError();
		map_at_game_base = false;

		nt_map_view_of_section_hook.clear();
		SetLastError(error);

		return target;
	}
}

FARPROC loader::load_library(const std::string& filename, uint64_t* base_address) const
{
	const auto target = load_at_game_base(filename);
	if (!target)
	{
		throw std::runtime_error(utils::string::va("Failed to map binary '%s' (Windows error %lu)",
			filename.data(), GetLastError()));
	}

	*base_address = uint64_t(target.get_ptr());

	this->load_imports(target);
	this->load_exception_table(target);
	this->load_tls(target);

	using prefetch_virtual_memory_fn = BOOL(WINAPI*)(HANDLE, ULONG_PTR, PWIN32_MEMORY_RANGE_ENTRY, ULONG);
	static const auto prefetch_fn = utils::nt::library{"kernel32.dll"}.get_proc<prefetch_virtual_memory_fn>("PrefetchVirtualMemory");
	if (prefetch_fn)
	{
		const auto headers = target.get_section_headers();
		std::vector<WIN32_MEMORY_RANGE_ENTRY> ranges;
		ranges.reserve(headers.size());
		for (const auto* section : headers)
		{
			const auto size = section->Misc.VirtualSize ? section->Misc.VirtualSize : section->SizeOfRawData;
			if (!size)
			{
				continue;
			}

			ranges.push_back({
				target.get_ptr() + section->VirtualAddress,
				static_cast<SIZE_T>(size)
			});
		}

		if (!ranges.empty())
		{
			prefetch_fn(GetCurrentProcess(), ranges.size(), ranges.data(), 0);
		}
	}

	return FARPROC(target.get_ptr() + target.get_relative_entry_point());
}

void loader::set_import_resolver(const std::function<void*(const std::string&, const std::string&)>& resolver)
{
	this->import_resolver_ = resolver;
}

void loader::load_imports(const utils::nt::library& target) const
{
	auto* const import_directory = &target.get_optional_header()->DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];

	if (!import_directory->Size) return;

	auto* descriptor = PIMAGE_IMPORT_DESCRIPTOR(target.get_ptr() + import_directory->VirtualAddress);

	while (descriptor->Name)
	{
		std::string name = LPSTR(target.get_ptr() + descriptor->Name);

		auto* name_table_entry = reinterpret_cast<uintptr_t*>(target.get_ptr() + descriptor->OriginalFirstThunk);
		auto* address_table_entry = reinterpret_cast<uintptr_t*>(target.get_ptr() + descriptor->FirstThunk);

		if (!descriptor->OriginalFirstThunk)
		{
			name_table_entry = reinterpret_cast<uintptr_t*>(target.get_ptr() + descriptor->FirstThunk);
		}

		utils::nt::library library{};
		bool library_loaded = false;

		while (*name_table_entry)
		{
			FARPROC function = nullptr;
			std::string function_name;
			const char* function_procname;

			if (IMAGE_SNAP_BY_ORDINAL(*name_table_entry))
			{
				function_name = "#" + std::to_string(IMAGE_ORDINAL(*name_table_entry));
				function_procname = MAKEINTRESOURCEA(IMAGE_ORDINAL(*name_table_entry));
			}
			else
			{
				auto* import = PIMAGE_IMPORT_BY_NAME(target.get_ptr() + *name_table_entry);
				function_name = import->Name;
				function_procname = function_name.data();
			}

			if (this->import_resolver_) function = FARPROC(this->import_resolver_(name, function_name));
			if (!function)
			{
				if (!library_loaded)
				{
					library = utils::nt::library::load(name);
					library_loaded = true;
				}

				if (library)
				{
					function = GetProcAddress(library, function_procname);
				}
			}

			if (!function)
			{
				throw std::runtime_error(utils::string::va("Unable to load import '%s' from library '%s'",
				                                           function_name.data(), name.data()));
			}

			utils::hook::set(address_table_entry, reinterpret_cast<uintptr_t>(function));

			name_table_entry++;
			address_table_entry++;
		}

		descriptor++;
	}
}

void loader::load_exception_table(const utils::nt::library& target) const
{
	const auto* exception_directory = &target.get_optional_header()->DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
	if (!exception_directory->Size) return;

	auto* function_list = PRUNTIME_FUNCTION(target.get_ptr() + exception_directory->VirtualAddress);
	const auto entry_count = ULONG(exception_directory->Size / sizeof(RUNTIME_FUNCTION));

	if (!RtlAddFunctionTable(function_list, entry_count, DWORD64(target.get_ptr())))
	{
		throw std::runtime_error("Failed to register game exception handlers");
	}
}

void loader::load_tls(const utils::nt::library& target) const
{
	if (target.get_optional_header()->DataDirectory[IMAGE_DIRECTORY_ENTRY_TLS].Size)
	{
		auto* const target_tls = tls::allocate_tls_index();
		tls::prepare_game_tls(target, target_tls);
	}
}
