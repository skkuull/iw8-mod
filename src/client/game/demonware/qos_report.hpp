#pragma once
#include "byte_buffer.hpp"
#include <cmath>

namespace demonware
{
	struct qos_measurement
	{
		std::string common_address, real_address, data;
		std::vector<float> latencies;
		bool disabled{};
		uint32_t bandwidth_up{}, bandwidth_down{};
		float latency{};
		bool succeeded() const
		{
			return !disabled && !latencies.empty() && latency >= 0 && data == "local";
		}
	};

	struct qos_report
	{
		uint64_t transaction{};
		std::vector<qos_measurement> hosts;
	};

	inline qos_report read_qos_report(byte_buffer* buffer)
	{
		qos_report report;
		uint64_t count{};
		if (!buffer->read_uint64(&report.transaction) || !buffer->read_uint64(&count) || count > 16)
			throw std::runtime_error("Invalid QoS report header");
		for (uint64_t i = 0; i < count; ++i)
		{
			qos_measurement host;
			uint32_t probes{}, element_size{};
			if (!buffer->read_blob(&host.common_address, 84) || host.common_address.size() != 84 ||
				!buffer->read_blob(&host.real_address, 6) || host.real_address.size() != 6 ||
				!buffer->read_array_header(13, &probes, &element_size) || probes > 64 || (probes && element_size != 4))
				throw std::runtime_error("Invalid QoS host report");
			buffer->set_use_data_types(false);
			for (uint32_t j = 0; j < probes; ++j)
			{
				float latency{};
				if (!buffer->read_float(&latency) || !std::isfinite(latency)) throw std::runtime_error("Invalid QoS latency sample");
				host.latencies.push_back(latency);
			}
			buffer->set_use_data_types(true);
			if (!buffer->read_blob(&host.data, 1024) || !buffer->read_bool(&host.disabled) ||
				!buffer->read_uint32(&host.bandwidth_up) || !buffer->read_uint32(&host.bandwidth_down) ||
				!buffer->read_float(&host.latency) || !std::isfinite(host.latency))
				throw std::runtime_error("Invalid QoS measurement fields");
			report.hosts.push_back(std::move(host));
		}
		if (!buffer->has_only_zero_padding()) throw std::runtime_error("Unexpected QoS report fields");
		return report;
	}
}
