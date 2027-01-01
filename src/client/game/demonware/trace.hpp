#pragma once

#include <utils/io.hpp>
#include <utils/properties.hpp>

namespace demonware
{
	inline void capture_service_request(const uint8_t service, const uint8_t task, const std::string& data)
	{
#ifdef DEBUG
		// Diagnostic fixtures stay in local appdata, never in the repository or console.
		// Restrict captures to the service schemas currently being implemented.
		if (service != 193 && service != 194 && service != 198 && service != 255 && service != 125 && service != 95 && service != 145 && service != 80 && !(service == 0 && task == 10)) return;
		static std::mutex mutex;
		static std::map<std::pair<uint8_t, uint8_t>, size_t> counts;
		std::lock_guard lock(mutex);
		auto& count = counts[{service, task}];
		if (count >= 12 || data.size() > 1048576) return;
		const auto path = utils::properties::get_appdata_path() / "demonware" / "captures" /
			(std::to_string(GetCurrentProcessId()) + "-" + std::to_string(service) + "-" + std::to_string(task) + "-" + std::to_string(count++) + ".bin");
		utils::io::write_file(path.string(), data);
#endif
	}

	inline void trace_service(const uint8_t service, const uint8_t task, const size_t bytes, const char* outcome)
	{
		static std::mutex mutex;
		static const auto path = utils::properties::get_appdata_path() / "demonware" /
			("services-" + std::to_string(GetCurrentProcessId()) + ".log");
		const auto line = std::to_string(time(nullptr)) + " service=" + std::to_string(service) +
			" task=" + std::to_string(task) + " bytes=" + std::to_string(bytes) + " " + outcome + "\n";
		std::lock_guard lock(mutex);
		utils::io::write_file(path.string(), line, true);
	}
}
