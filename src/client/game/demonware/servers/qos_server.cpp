#include <std_include.hpp>
#include "qos_server.hpp"
#include "../trace.hpp"
#include "../account.hpp"
#include <utils/io.hpp>
#include <utils/hook.hpp>
#include <utils/cryptography.hpp>

namespace demonware
{
	namespace
	{
		// These SDK entry points belong to this IW8 development image. A separate
		// router listens on its own real socket; the game's router is never modified.
		template <typename T, typename... Args>
		T sdk(const size_t address, Args... args) { return utils::hook::invoke<T>(address, args...); }

		void destroy_sdk_object(void* object)
		{
			if (object) sdk<void>((*static_cast<size_t**>(object))[0], object, 1u);
		}

		struct qos_state
		{
			std::mutex mutex;
			SOCKET socket = INVALID_SOCKET;
			alignas(16) std::array<char, 16> native_socket{};
			void* router{};
			void* common{};
			std::string security_id, security_key, address;
			uint64_t transaction{};
			std::map<uint64_t, uint64_t> transactions;
			std::map<uint64_t, std::chrono::steady_clock::time_point> measured_users;
			sockaddr_in endpoint{};

			void stop()
			{
				destroy_sdk_object(router);
				router = nullptr;
				if (common && InterlockedDecrement(reinterpret_cast<volatile LONG*>(static_cast<char*>(common) + 8)) == 0)
					destroy_sdk_object(common);
				common = nullptr;
				if (socket != INVALID_SOCKET) closesocket(socket);
				socket = INVALID_SOCKET;
				security_id.clear();
				security_key.clear();
				address.clear();
				transactions.clear();
				measured_users.clear();
			}

			void start()
			{
				if (router) return;
				try
				{
					socket = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
					sockaddr_storage local{};
					auto& ipv4 = *reinterpret_cast<sockaddr_in*>(&local);
					ipv4.sin_family = AF_INET;
					ipv4.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
					u_long nonblocking = 1;
					int length = sizeof(local);
					if (socket == INVALID_SOCKET || socket > INT_MAX || bind(socket, reinterpret_cast<sockaddr*>(&local), sizeof(ipv4)) == SOCKET_ERROR ||
						getsockname(socket, reinterpret_cast<sockaddr*>(&local), &length) == SOCKET_ERROR || ioctlsocket(socket, FIONBIO, &nonblocking) == SOCKET_ERROR)
						throw std::runtime_error("Could not bind local QoS endpoint");
					this->endpoint = ipv4;
					sdk<void*>(0x1420EDAC0, native_socket.data());
					*reinterpret_cast<int32_t*>(native_socket.data() + 8) = static_cast<int32_t>(socket);
					alignas(16) std::array<char, 0x98> endpoint{};
					sdk<void*>(0x1420EBC50, endpoint.data(), &local, static_cast<unsigned short>(ntohs(ipv4.sin_port)));
					struct address_array { void* data; uint32_t capacity, size; } addresses{endpoint.data(), 1, 1};
					common = sdk<void*>(0x1420EBA30, size_t(0x4E0));
					if (!common) throw std::bad_alloc();
					sdk<void*>(0x1420EC390, common, &addresses, endpoint.data(), 1u, 101u);
					InterlockedIncrement(reinterpret_cast<volatile LONG*>(static_cast<char*>(common) + 8));
					router = sdk<void*>(0x1420EBA30, size_t(0x4B8));
					if (!router) throw std::bad_alloc();
					sdk<void*>(0x14218BD00, router);
					alignas(16) std::array<char, 32> config{};
					sdk<void*>(0x1421954F0, config.data());
					void* reference = common;
					InterlockedIncrement(reinterpret_cast<volatile LONG*>(static_cast<char*>(common) + 8));
					if (!sdk<bool>(0x14218DCA0, router, native_socket.data(), &reference, config.data()))
						throw std::runtime_error("Could not initialize local QoS router");
					security_id.resize(8);
					security_key.resize(16);
					utils::cryptography::random::get_data(security_id.data(), security_id.size());
					utils::cryptography::random::get_data(security_key.data(), security_key.size());
					if (!sdk<bool>(0x142193940, static_cast<char*>(router) + 0x80, security_id.data(), security_key.data()))
						throw std::runtime_error("Could not register local QoS security key");
					static char payload[] = "local";
					if (!sdk<bool>(0x142185C00, static_cast<char*>(router) + 0x330, security_id.data(), payload, 5u))
						throw std::runtime_error("Could not listen for local QoS probes");
					address.resize(84);
					if (!sdk<bool>(0x1420ECA10, common, address.data()))
						throw std::runtime_error("Could not serialize local QoS address");
					trace_service(145, 25, 0, "local-qos-listening");
				}
				catch (...)
				{
					this->stop();
					throw;
				}
			}
		};

		qos_state& local_qos() { static qos_state state; return state; }
	}

	std::string local_qos_configuration(const uint64_t user)
	{
		auto& state = local_qos();
		std::lock_guard lock(state.mutex);
		state.start();
		const auto transaction = ++state.transaction;
		state.transactions[transaction] = user;
		while (state.transactions.size() > 256) state.transactions.erase(state.transactions.begin());
		return "{\"num_probes\":3,\"transaction_id\":" + std::to_string(transaction) +
			",\"hosts\":[{\"security_id\":\"" + utils::cryptography::base64::encode(state.security_id) +
			"\",\"security_key\":\"" + utils::cryptography::base64::encode(state.security_key) +
			"\",\"address\":\"" + utils::cryptography::base64::encode(state.address) + "\",\"datacenter\":\"local\"}]}";
	}

	bool record_local_qos_report(const uint64_t user, const qos_report& report)
	{
		auto& state = local_qos();
		std::lock_guard lock(state.mutex);
		const auto issued = state.transactions.find(report.transaction);
		if (issued == state.transactions.end() || issued->second != user || report.hosts.size() != 1 || report.hosts[0].common_address != state.address)
			return false;
		state.transactions.erase(issued);
		const auto& host = report.hosts[0];
		state.measured_users.erase(user);
		if (host.succeeded()) state.measured_users[user] = std::chrono::steady_clock::now();
		rapidjson::Document json(rapidjson::kObjectType);
		auto& allocator = json.GetAllocator();
		json.AddMember("transaction", report.transaction, allocator);
		json.AddMember("success", host.succeeded(), allocator);
		json.AddMember("bandwidthUp", host.bandwidth_up, allocator);
		json.AddMember("bandwidthDown", host.bandwidth_down, allocator);
		json.AddMember("disabled", host.disabled, allocator);
		json.AddMember("latency", host.latency, allocator);
		rapidjson::Value samples(rapidjson::kArrayType);
		for (auto latency : host.latencies) samples.PushBack(latency, allocator);
		json.AddMember("samples", samples, allocator);
		rapidjson::StringBuffer output;
		rapidjson::Writer<rapidjson::StringBuffer> writer(output);
		json.Accept(writer);
		if (!utils::io::write_file((storage_path() / "qos" / "latest.json").string(), {output.GetString(), output.GetSize()}))
			throw std::runtime_error("Could not record measured QoS results");
		trace_service(145, 4, 0, host.succeeded() ? "qos-measured-success" : "qos-measured-failure");
		return host.succeeded();
	}

	std::vector<std::string> local_datacenter_preferences(const uint64_t user)
	{
		auto& state = local_qos();
		std::lock_guard lock(state.mutex);
		const auto measured = state.measured_users.find(user);
		if (measured == state.measured_users.end() ||
			std::chrono::steady_clock::now() - measured->second > std::chrono::minutes(10)) return {};
		// There is one configured endpoint. Rank it only after this user's
		// authenticated QoS transaction produced actual successful measurements.
		return {"local"};
	}

	void frame_local_qos()
	{
		auto& state = local_qos();
		std::lock_guard lock(state.mutex);
		if (!state.router) return;
		// pump advances timers; receiveFrom also dispatches native NAT/DTLS/QoS
		// control packets. A standalone listener must perform both operations.
		for (unsigned i = 0; i < 32; ++i)
		{
			void* handle{};
			char data[2048];
			const auto size = sdk<int>(0x142190AE0, state.router, &handle, data, unsigned(sizeof(data)));
			if (handle && InterlockedDecrement(reinterpret_cast<volatile LONG*>(static_cast<char*>(handle) + 8)) == 0)
				destroy_sdk_object(handle);
			if (size < 0) break;
		}
		sdk<void>(0x14218FFC0, state.router);
	}

	void stop_local_qos()
	{
		auto& state = local_qos();
		std::lock_guard lock(state.mutex);
		state.stop();
	}

	bool is_local_qos_endpoint(const sockaddr_in& address)
	{
		auto& state = local_qos();
		std::lock_guard lock(state.mutex);
		return state.router && address.sin_addr.s_addr == state.endpoint.sin_addr.s_addr && address.sin_port == state.endpoint.sin_port;
	}
}
