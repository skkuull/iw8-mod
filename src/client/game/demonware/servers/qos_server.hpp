#pragma once
#include "../qos_report.hpp"

namespace demonware
{
	std::string local_qos_configuration(uint64_t user);
	bool record_local_qos_report(uint64_t user, const qos_report& report);
	std::vector<std::string> local_datacenter_preferences(uint64_t user);
	void frame_local_qos();
	void stop_local_qos();
	bool is_local_qos_endpoint(const sockaddr_in& address);
}
