#pragma once

#include <utils/string.hpp>

#include "game/types/demonware.hpp"

#include "component/console.hpp"

#include "servers/service_server.hpp"

namespace demonware
{
	class service
	{
		using callback_t = std::function<void(service_server*, byte_buffer*)>;

		uint8_t id_;
		std::string name_;
		std::mutex mutex_;
		uint8_t task_id_;
		std::map<uint8_t, callback_t> tasks_;

	public:
		virtual ~service() = default;
		service(service&&) = delete;
		service(const service&) = delete;
		service& operator=(const service&) = delete;

		service(const uint8_t id, std::string name) : id_(id), name_(std::move(name)), task_id_(0)
		{
		}

		uint8_t id() const
		{
			return this->id_;
		}

		const std::string& name() const
		{
			return this->name_;
		}

		uint8_t task_id() const
		{
			return this->task_id_;
		}

		virtual void exec_task(service_server* server, const std::string& data)
		{
			std::lock_guard<std::mutex> _(this->mutex_);

			byte_buffer buffer(data);
			if (!buffer.read_ubyte(&this->task_id_))
			{
				console::error("[DW] %s: malformed task header\n", name_.data());
				server->create_reply(0, game::demonware::BD_PARAM_PARSE_ERROR).send();
				return;
			}

			const auto& it = this->tasks_.find(this->task_id_);
			if (it == this->tasks_.end())
			{
				console::error("[DW] %s: missing task '%d'\n", name_.data(), this->task_id_);
				server->create_reply(this->task_id_, game::demonware::BD_SERVICE_NOT_AVAILABLE).send();
				return;
			}

			console::demonware("[DW] %s: executing task '%d' (transaction ID: %llu)\n", name_.data(), this->task_id_, service_reply::transaction_id + 1);

			// the services throw on a request they can't read, which gets an error reply instead of taking down the server thread
			try
			{
				it->second(server, &buffer);
			}
			catch (const std::exception& error)
			{
				console::error("[DW] %s task %d: %s\n", name_.data(), this->task_id_, error.what());

				auto reply = server->create_reply(this->task_id_, game::demonware::BD_PARAM_PARSE_ERROR);
				if (this->uses_structured_replies())
				{
					reply.send_struct();
				}
				else
				{
					reply.send();
				}
			}
		}

	private:
		// bdAchievementsEngine, bdObjectStore, bdABTesting and bdMessaging answer in the structured (protobuf) format
		bool uses_structured_replies() const
		{
			return this->id_ == 125 || this->id_ == 193 || this->id_ == 194 || this->id_ == 198;
		}

	protected:

		template <typename Class, typename T, typename... Args>
		void register_task(const uint8_t id, T (Class::* callback)(Args ...) const)
		{
			this->tasks_[id] = [this, callback](Args ... args) -> T
			{
				return (reinterpret_cast<Class*>(this)->*callback)(args...);
			};
		}

		template <typename Class, typename T, typename... Args>
		void register_task(const uint8_t id, T (Class::* callback)(Args ...))
		{
			this->tasks_[id] = [this, callback](Args ... args) -> T
			{
				return (reinterpret_cast<Class*>(this)->*callback)(args...);
			};
		}
	};
}
