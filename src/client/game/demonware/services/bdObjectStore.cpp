#include <std_include.hpp>
#include "../dw_include.hpp"
#include "bdObjectStore.hpp"
#include "../account.hpp"
#include "../protobuf.hpp"
#include "../structured_reply.hpp"
#include "../servers/publisher_server.hpp"
#include <utils/io.hpp>
#include <utils/cryptography.hpp>

namespace demonware
{
	namespace
	{
		using allocator = rapidjson::Document::AllocatorType;

		std::string checksum(const std::string& content)
		{
			hash_state state{};
			unsigned char digest[16]{};
			if (md5_init(&state) != CRYPT_OK || md5_process(&state, reinterpret_cast<const unsigned char*>(content.data()),
				static_cast<unsigned long>(content.size())) != CRYPT_OK || md5_done(&state, digest) != CRYPT_OK)
				throw std::runtime_error("Could not checksum stored object");
			return utils::cryptography::base64::encode(digest, sizeof(digest));
		}

		rapidjson::Value text(const std::string& value, allocator& alloc)
		{
			return rapidjson::Value(value.data(), static_cast<rapidjson::SizeType>(value.size()), alloc);
		}

		bool valid_name(const std::string& value)
		{
			return !value.empty() && value.size() <= 128 && value != "." && value != ".." &&
				std::all_of(value.begin(), value.end(), [](const unsigned char c)
				{ return isalnum(c) || c == '_' || c == '-' || c == '.'; });
		}

		std::string parameter(const std::string& url, const std::string& key)
		{
			auto pos = url.find('?');
			while (pos != std::string::npos && pos < url.size())
			{
				const auto end = url.find('&', pos + 1);
				const auto field = url.substr(pos + 1, end == std::string::npos ? end : end - pos - 1);
				if (field.starts_with(key + "=")) return field.substr(key.size() + 1);
				pos = end;
			}
			return {};
		}

		bool authorized(const std::string& owner, const uint64_t id)
		{
			return owner == "me" || owner == "uno-" + std::to_string(id) || owner == "bnet-" + std::to_string(id);
		}

		protobuf::message request(byte_buffer* buffer)
		{
			std::string data;
			if (!buffer->read_struct(&data, 1048576) || !buffer->has_only_zero_padding())
				throw std::runtime_error("Malformed object-store request");
			return protobuf::message(data);
		}

		std::string serialize(const rapidjson::Document& document)
		{
			rapidjson::StringBuffer buffer;
			rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
			document.Accept(writer);
			return {buffer.GetString(), buffer.GetSize()};
		}

		class http_result final : public bdTaskResult
		{
		public:
			http_result(std::string body, std::string authorization) : body_(std::move(body)), authorization_(std::move(authorization)) {}
			void serialize(byte_buffer* buffer) override
			{
				std::string header, response;
				protobuf::bytes(header, 1, "Content-Length");
				protobuf::bytes(header, 2, std::to_string(body_.size()));
				protobuf::bytes(response, 1, header);
				if (!authorization_.empty())
				{
					header.clear();
					protobuf::bytes(header, 1, "Authorization");
					protobuf::bytes(header, 2, authorization_);
					protobuf::bytes(response, 1, header);
				}
				protobuf::number(response, 2, 200);
				protobuf::bytes(response, 3, body_);
				buffer->write_struct(response.data(), static_cast<int>(response.size()));
			}
		private:
			std::string body_, authorization_;
		};

		void respond(service_server* server, const uint8_t task, const rapidjson::Document& document)
		{
			auto result = std::make_unique<http_result>(serialize(document), task == 16 ? publisher_authorization() : std::string{});
			auto reply = server->create_reply(task);
			reply.add(result);
			reply.send_struct();
		}

		rapidjson::Value metadata(const std::string& context, const std::string& owner, const std::string& name,
			const std::string& content, allocator& alloc)
		{
			rapidjson::Value value(rapidjson::kObjectType);
			value.AddMember("owner", text(owner, alloc), alloc);
			value.AddMember("name", text(name, alloc), alloc);
			value.AddMember("context", text(context, alloc), alloc);
			value.AddMember("checksum", text(checksum(content), alloc), alloc);
			value.AddMember("contentLength", static_cast<uint64_t>(content.size()), alloc);
			value.AddMember("acl", "private", alloc);
			uint64_t object_id{};
			const auto identifier = utils::cryptography::sha1::compute(context + "/" + owner + "/" + name);
			memcpy(&object_id, identifier.data(), sizeof(object_id));
			value.AddMember("objectID", object_id, alloc);
			value.AddMember("objectVersion", "1", alloc);
			value.AddMember("created", static_cast<uint64_t>(time(nullptr)), alloc);
			value.AddMember("modified", static_cast<uint64_t>(time(nullptr)), alloc);
			value.AddMember("expiresOn", 0, alloc);
			value.AddMember("hasSummary", false, alloc);
			for (const auto* key : {"contentID", "contentVersion", "category", "extraData", "extraDataSize", "summaryContentLength", "summaryChecksum"})
				value.AddMember(rapidjson::StringRef(key), rapidjson::Value(), alloc);
			return value;
		}
	}

	bdObjectStore::bdObjectStore() : service(193, "bdObjectStore")
	{
		this->register_task(6, &bdObjectStore::get_objects);
		this->register_task(16, &bdObjectStore::get_objects);
		this->register_task(7, &bdObjectStore::upload_objects);
		this->register_task(8, &bdObjectStore::publisher_metadata);
	}

	void bdObjectStore::publisher_metadata(service_server* server, byte_buffer* buffer) const
	{
		const auto message = request(buffer);
		const auto context = parameter(message.string(2), "context");
		if (!valid_name(context) || message.string(1) != "GET")
			throw std::runtime_error("Invalid publisher metadata request");
		// No object is published under an unknown numeric ID. Return an HTTP error
		// in the expected envelope rather than an empty successful task result.
		send_http_reply(server, this->task_id(), "{\"error\":\"Error:ClientError:NotFound\"}", 404);
	}

	void bdObjectStore::get_objects(service_server* server, byte_buffer* buffer) const
	{
		const auto message = request(buffer);
		const auto context = parameter(message.string(2), "context");
		if (!valid_name(context)) throw std::runtime_error("Invalid object-store context");
		const protobuf::message body(message.string(4));
		rapidjson::Document objects;
		const auto json = body.string(2);
		objects.Parse(json.data(), json.size());
		if (objects.HasParseError() || !objects.IsArray() || objects.Size() > 64)
			throw std::runtime_error("Invalid object-store object list");
		rapidjson::Document response(rapidjson::kObjectType);
		auto& alloc = response.GetAllocator();
		rapidjson::Value found(rapidjson::kArrayType), errors(rapidjson::kArrayType);
		for (rapidjson::SizeType index = 0; index < objects.Size(); ++index)
		{
			const auto& item = objects[index];
			if (!item.IsObject() || !item.HasMember("name") || !item["name"].IsString() || !item.HasMember("owner") || !item["owner"].IsString())
				throw std::runtime_error("Invalid object identifier");
			const std::string name(item["name"].GetString(), item["name"].GetStringLength());
			const std::string owner(item["owner"].GetString(), item["owner"].GetStringLength());
			if (!valid_name(name)) throw std::runtime_error("Invalid object name");
			const bool user_object = this->task_id() == 6;
			const bool allowed = !user_object || authorized(owner, server->user_id());
			std::string content;
			const auto path = storage_path() / "objectstore" / context / name;
			const auto published = user_object ? std::optional<std::string>{} : load_publisher_file(name);
			const bool exists = user_object ? allowed && utils::io::read_file(path.string(), &content) : published.has_value();
			if (published) content = *published;
			console::demonware("[object store] %s %s: %s\n", user_object ? "user" : "publisher", name.c_str(), exists ? "found" : "missing");
			if (!exists)
			{
				rapidjson::Value error(rapidjson::kObjectType);
				error.AddMember("requestIndex", index, alloc);
				error.AddMember("owner", text(owner, alloc), alloc);
				error.AddMember("name", text(name, alloc), alloc);
				error.AddMember("error", text(allowed ? "Error:ClientError:NotFound" : "Error:ClientError:Unauthorized", alloc), alloc);
				errors.PushBack(error, alloc);
				continue;
			}
			rapidjson::Value object(rapidjson::kObjectType);
			object.AddMember("requestIndex", index, alloc);
			auto info = metadata(context, owner, name, content, alloc);
			if (!user_object)
			{
				info["acl"].SetString("public", alloc);
				info.AddMember("contentURL", text(publish_content(context, name, content), alloc), alloc);
			}
			object.AddMember("metadata", info, alloc);
			if (user_object) object.AddMember("content", text(utils::cryptography::base64::encode(content), alloc), alloc);
			found.PushBack(object, alloc);
		}
		response.AddMember("objects", found, alloc);
		response.AddMember("errors", errors, alloc);
		respond(server, this->task_id(), response);
	}

	void bdObjectStore::upload_objects(service_server* server, byte_buffer* buffer) const
	{
		const auto message = request(buffer);
		const auto context = parameter(message.string(2), "context");
		if (!valid_name(context)) throw std::runtime_error("Invalid object-store context");
		const auto body = message.string(3);
		rapidjson::Document request;
		request.Parse(body.data(), body.size());
		if (request.HasParseError() || !request.IsObject() || !request.HasMember("objects") || !request["objects"].IsArray() || request["objects"].Size() > 64)
			throw std::runtime_error("Invalid object-store upload");
		struct upload { std::string owner, name, content; };
		std::vector<upload> uploads;
		for (const auto& item : request["objects"].GetArray())
		{
			if (!item.IsObject() || !item.HasMember("metadata") || !item["metadata"].IsObject() || !item.HasMember("content") || !item["content"].IsString())
				throw std::runtime_error("Malformed object upload");
			const auto& meta = item["metadata"];
			if (!meta.HasMember("name") || !meta["name"].IsString() || !meta.HasMember("owner") || !meta["owner"].IsString())
				throw std::runtime_error("Missing upload identity");
			upload value{meta["owner"].GetString(), meta["name"].GetString(), {}};
			if (!valid_name(value.name) || !authorized(value.owner, server->user_id()))
			{
				server->create_reply(this->task_id(), BD_ACCESS_DENIED).send_struct();
				return;
			}
			if (item["content"].GetStringLength() > 2 * 1024 * 1024) throw std::runtime_error("Object upload too large");
			value.content = utils::cryptography::base64::decode(std::string(item["content"].GetString(), item["content"].GetStringLength()));
			if (utils::cryptography::base64::encode(value.content) != item["content"].GetString()) throw std::runtime_error("Invalid object content encoding");
			uploads.push_back(std::move(value));
		}
		rapidjson::Document response(rapidjson::kObjectType);
		auto& alloc = response.GetAllocator();
		rapidjson::Value objects(rapidjson::kArrayType);
		for (const auto& item : uploads)
		{
			if (!utils::io::write_file((storage_path() / "objectstore" / context / item.name).string(), item.content))
				throw std::runtime_error("Object storage write failed");
			rapidjson::Value object(rapidjson::kObjectType);
			object.AddMember("metadata", metadata(context, item.owner, item.name, item.content, alloc), alloc);
			objects.PushBack(object, alloc);
		}
		response.AddMember("objects", objects, alloc);
		respond(server, this->task_id(), response);
	}
}
