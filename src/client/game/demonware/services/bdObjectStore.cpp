#include <std_include.hpp>
#include "../dw_include.hpp"
#include "bdObjectStore.hpp"
#include "bdStorage.hpp"
#include "../account.hpp"
#include "../structured_reply.hpp"
#include "../servers/publisher_server.hpp"

#include <utils/io.hpp>
#include <utils/cryptography.hpp>

namespace demonware
{
	namespace
	{
		using allocator = rapidjson::Document::AllocatorType;

		rapidjson::Value text(const std::string& value, allocator& alloc)
		{
			return rapidjson::Value(value.data(), static_cast<rapidjson::SizeType>(value.size()), alloc);
		}

		std::string serialize(const rapidjson::Document& document)
		{
			rapidjson::StringBuffer buffer;
			rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
			document.Accept(writer);
			return {buffer.GetString(), buffer.GetSize()};
		}

		std::string checksum(const std::string& content)
		{
			hash_state state{};
			unsigned char digest[16]{};
			md5_init(&state);
			md5_process(&state, reinterpret_cast<const unsigned char*>(content.data()), static_cast<unsigned long>(content.size()));
			md5_done(&state, digest);
			return utils::cryptography::base64::encode(digest, sizeof(digest));
		}

		bool is_valid_name(const std::string& value)
		{
			return !value.empty() && value.size() <= 128 && value != "." && value != ".."
				&& std::all_of(value.begin(), value.end(), [](const unsigned char c)
				{
					return std::isalnum(c) || c == '_' || c == '-' || c == '.';
				});
		}

		// "me", or the player's own uno-/bnet- id
		bool is_own_object(const std::string& owner, const uint64_t user_id)
		{
			return owner == "me" || owner == "uno-" + std::to_string(user_id) || owner == "bnet-" + std::to_string(user_id);
		}

		// reads "key" from the query string of the request url
		std::string get_url_parameter(const std::string& url, const std::string& key)
		{
			for (auto pos = url.find('?'); pos != std::string::npos; pos = url.find('&', pos + 1))
			{
				const auto end = url.find('&', pos + 1);
				const auto field = url.substr(pos + 1, end == std::string::npos ? end : end - pos - 1);
				if (field.starts_with(key + "="))
				{
					return field.substr(key.size() + 1);
				}
			}

			return {};
		}

		// the request url is field 2, e.g. ...?context=5800
		std::string get_context(const protobuf::message& request)
		{
			auto context = get_url_parameter(request.string(2), "context");
			if (!is_valid_name(context))
			{
				throw std::runtime_error("Invalid object store context");
			}

			return context;
		}

		std::filesystem::path get_object_path(const std::string& context, const std::string& name)
		{
			return storage_path() / "objectstore" / context / name;
		}

		rapidjson::Value create_metadata(const std::string& context, const std::string& owner, const std::string& name,
			const std::string& content, allocator& alloc)
		{
			const auto now = static_cast<uint64_t>(time(nullptr));

			uint64_t object_id{};
			const auto hash = utils::cryptography::sha1::compute(context + "/" + owner + "/" + name);
			std::memcpy(&object_id, hash.data(), sizeof(object_id));

			rapidjson::Value metadata(rapidjson::kObjectType);
			metadata.AddMember("owner", text(owner, alloc), alloc);
			metadata.AddMember("name", text(name, alloc), alloc);
			metadata.AddMember("context", text(context, alloc), alloc);
			metadata.AddMember("checksum", text(checksum(content), alloc), alloc);
			metadata.AddMember("contentLength", static_cast<uint64_t>(content.size()), alloc);
			metadata.AddMember("acl", "private", alloc);
			metadata.AddMember("objectID", object_id, alloc);
			metadata.AddMember("objectVersion", "1", alloc);
			metadata.AddMember("created", now, alloc);
			metadata.AddMember("modified", now, alloc);
			metadata.AddMember("expiresOn", 0, alloc);
			metadata.AddMember("hasSummary", false, alloc);

			for (const auto* key : {"contentID", "contentVersion", "category", "extraData", "extraDataSize", "summaryContentLength", "summaryChecksum"})
			{
				metadata.AddMember(rapidjson::StringRef(key), rapidjson::Value(), alloc);
			}

			return metadata;
		}

		rapidjson::Value create_error(const rapidjson::SizeType index, const std::string& owner, const std::string& name,
			const char* error, allocator& alloc)
		{
			rapidjson::Value value(rapidjson::kObjectType);
			value.AddMember("requestIndex", index, alloc);
			value.AddMember("owner", text(owner, alloc), alloc);
			value.AddMember("name", text(name, alloc), alloc);
			value.AddMember("error", rapidjson::StringRef(error), alloc);
			return value;
		}
	}

	bdObjectStore::bdObjectStore() : service(193, "bdObjectStore")
	{
		this->register_task(6, &bdObjectStore::getUserObjects);
		this->register_task(7, &bdObjectStore::uploadUserObjects);
		this->register_task(8, &bdObjectStore::getPublisherObjectMetadata);
		this->register_task(16, &bdObjectStore::getPublisherObjects);
	}

	void bdObjectStore::getUserObjects(service_server* server, byte_buffer* buffer) const
	{
		this->get_objects(server, buffer, true);
	}

	void bdObjectStore::getPublisherObjects(service_server* server, byte_buffer* buffer) const
	{
		this->get_objects(server, buffer, false);
	}

	void bdObjectStore::get_objects(service_server* server, byte_buffer* buffer, const bool user_objects) const
	{
		const auto request = read_structured_request(buffer);
		const auto context = get_context(request);

		// the wanted objects are a json array of {owner, name} in field 2 of the body (field 4)
		const protobuf::message body(request.string(4));
		const auto json = body.string(2);

		rapidjson::Document wanted;
		wanted.Parse(json.data(), json.size());
		if (wanted.HasParseError() || !wanted.IsArray() || wanted.Size() > 64)
		{
			throw std::runtime_error("Invalid object store object list");
		}

		rapidjson::Document response(rapidjson::kObjectType);
		auto& alloc = response.GetAllocator();
		rapidjson::Value objects(rapidjson::kArrayType);
		rapidjson::Value errors(rapidjson::kArrayType);

		for (rapidjson::SizeType index = 0; index < wanted.Size(); ++index)
		{
			const auto& item = wanted[index];
			if (!item.IsObject() || !item.HasMember("name") || !item["name"].IsString() || !item.HasMember("owner") || !item["owner"].IsString())
			{
				throw std::runtime_error("Invalid object identifier");
			}

			const std::string name = item["name"].GetString();
			const std::string owner = item["owner"].GetString();
			if (!is_valid_name(name))
			{
				throw std::runtime_error("Invalid object name");
			}

			// players can only read their own objects; publisher objects are the embedded files
			const auto allowed = !user_objects || is_own_object(owner, server->user_id());
			std::string content;
			auto found = false;

			if (user_objects)
			{
				found = allowed && utils::io::read_file(get_object_path(context, name).string(), &content);
			}
			else if (const auto file = load_publisher_file(name))
			{
				content = *file;
				found = true;
			}

			console::demonware("[object store] %s %s: %s\n", user_objects ? "user" : "publisher", name.data(), found ? "found" : "missing");

			if (!found)
			{
				errors.PushBack(create_error(index, owner, name, allowed ? "Error:ClientError:NotFound" : "Error:ClientError:Unauthorized", alloc), alloc);
				continue;
			}

			auto metadata = create_metadata(context, owner, name, content, alloc);

			rapidjson::Value object(rapidjson::kObjectType);
			object.AddMember("requestIndex", index, alloc);

			if (user_objects)
			{
				object.AddMember("metadata", metadata, alloc);
				object.AddMember("content", text(utils::cryptography::base64::encode(content), alloc), alloc);
			}
			else
			{
				// publisher objects are downloaded by the game from the url
				metadata["acl"].SetString("public", alloc);
				metadata.AddMember("contentURL", text(publisher_server::get_url(context, name), alloc), alloc);
				object.AddMember("metadata", metadata, alloc);
			}

			objects.PushBack(object, alloc);
		}

		response.AddMember("objects", objects, alloc);
		response.AddMember("errors", errors, alloc);

		// the game only downloads a publisher object when the reply carries an Authorization header; its value isn't checked
		send_http_reply(server, this->task_id(), serialize(response), 200, user_objects ? std::string{} : "Bearer iw8-mod"s);
	}

	void bdObjectStore::uploadUserObjects(service_server* server, byte_buffer* buffer) const
	{
		const auto request = read_structured_request(buffer);
		const auto context = get_context(request);
		const auto body = request.string(3);

		rapidjson::Document upload;
		upload.Parse(body.data(), body.size());
		if (upload.HasParseError() || !upload.IsObject() || !upload.HasMember("objects") || !upload["objects"].IsArray() || upload["objects"].Size() > 64)
		{
			throw std::runtime_error("Invalid object store upload");
		}

		struct object
		{
			std::string owner;
			std::string name;
			std::string content;
		};

		// check every object before writing any of them
		std::vector<object> objects;
		for (const auto& item : upload["objects"].GetArray())
		{
			if (!item.IsObject() || !item.HasMember("metadata") || !item["metadata"].IsObject() || !item.HasMember("content") || !item["content"].IsString())
			{
				throw std::runtime_error("Malformed object upload");
			}

			const auto& metadata = item["metadata"];
			if (!metadata.HasMember("name") || !metadata["name"].IsString() || !metadata.HasMember("owner") || !metadata["owner"].IsString())
			{
				throw std::runtime_error("Missing upload owner or name");
			}

			object value{metadata["owner"].GetString(), metadata["name"].GetString(), {}};
			if (!is_valid_name(value.name) || !is_own_object(value.owner, server->user_id()))
			{
				server->create_reply(this->task_id(), BD_ACCESS_DENIED).send_struct();
				return;
			}

			const std::string encoded(item["content"].GetString(), item["content"].GetStringLength());
			if (encoded.size() > 2 * 1024 * 1024)
			{
				throw std::runtime_error("Object upload too large");
			}

			value.content = utils::cryptography::base64::decode(encoded);
			if (utils::cryptography::base64::encode(value.content) != encoded)
			{
				throw std::runtime_error("Invalid object content encoding");
			}

			objects.push_back(std::move(value));
		}

		rapidjson::Document response(rapidjson::kObjectType);
		auto& alloc = response.GetAllocator();
		rapidjson::Value saved(rapidjson::kArrayType);

		for (const auto& item : objects)
		{
			if (!utils::io::write_file(get_object_path(context, item.name).string(), item.content))
			{
				throw std::runtime_error("Could not save object");
			}

			rapidjson::Value value(rapidjson::kObjectType);
			value.AddMember("metadata", create_metadata(context, item.owner, item.name, item.content, alloc), alloc);
			saved.PushBack(value, alloc);
		}

		response.AddMember("objects", saved, alloc);
		send_http_reply(server, this->task_id(), serialize(response));
	}

	void bdObjectStore::getPublisherObjectMetadata(service_server* server, byte_buffer* buffer) const
	{
		get_context(read_structured_request(buffer));

		// no object is published under a numeric id
		send_http_reply(server, this->task_id(), R"({"error":"Error:ClientError:NotFound"})", 404);
	}
}
