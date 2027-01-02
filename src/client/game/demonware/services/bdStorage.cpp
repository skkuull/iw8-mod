#include <std_include.hpp>
#include "../dw_include.hpp"
#include "bdStorage.hpp"
#include "../account.hpp"

#include <utils/io.hpp>
#include <utils/nt.hpp>
#include <utils/cryptography.hpp>

namespace demonware
{
	namespace
	{
		bool valid_name(const std::string& value)
		{
			return !value.empty() && value.size() <= 128 && value != "." && value != ".." &&
				std::all_of(value.begin(), value.end(), [](const unsigned char c)
				{
					return std::isalnum(c) || c == '_' || c == '-' || c == '.';
				});
		}

		std::filesystem::path user_file(const std::string& context, const std::string& filename)
		{
			if (!valid_name(context) || !valid_name(filename)) throw std::runtime_error("Invalid storage filename");
			return storage_path() / context / filename;
		}
	}

	std::optional<std::string> load_publisher_file(const std::string& name)
	{
		static const std::unordered_map<std::string, int> resources
		{
			{"unified_large_playlist_tu19.aggr", DW_PLAYLIST},
		};

		const auto found = resources.find(name);
		if (found == resources.end())
		{
			return {};
		}

		auto content = utils::nt::load_resource(found->second);
		if (content.empty())
		{
			return {};
		}

		return content;
	}

	bdStorage::bdStorage() : service(10, "bdStorage")
	{
		this->register_task(18, &bdStorage::upload_files); // uploadFiles
		this->register_task(20, &bdStorage::list_publisher_files); // listAllPublisherFiles
		this->register_task(21, &bdStorage::get_publisher_file); // getPublisherFile
		this->register_task(24, &bdStorage::upload_files); // uploadAndValidateFiles
	}

	void bdStorage::get_publisher_file(service_server* server, byte_buffer* buffer) const
	{
		std::string context, filename;
		if (!buffer->read_string(&context, 128) || !buffer->read_string(&filename, 128))
			throw std::runtime_error("Malformed publisher file request");

		const auto file = load_publisher_file(filename);
		if (!file)
		{
			server->create_reply(this->task_id(), BD_NO_FILE).send();
			return;
		}

		auto reply = server->create_reply(this->task_id());
		auto result = std::make_unique<bdFileData>(*file);
		reply.add(result);
		reply.send();
	}

	void bdStorage::list_publisher_files(service_server* server, byte_buffer* buffer) const
	{
		std::string context, filename;
		uint32_t date{};
		uint16_t count{}, offset{};
		if (!buffer->read_string(&context, 128) || !buffer->read_uint32(&date) || !buffer->read_uint16(&count) ||
			!buffer->read_uint16(&offset) || !buffer->read_string(&filename, 128))
			throw std::runtime_error("Malformed publisher listing request");

		const auto file = load_publisher_file(filename);
		if (!file)
		{
			server->create_reply(this->task_id(), BD_NO_FILE).send();
			return;
		}

		auto reply = server->create_reply(this->task_id());
		if (count && offset == 0)
		{
			auto result = std::make_unique<bdFileInfo>();
			const auto hash = utils::cryptography::sha1::compute(filename);
			memcpy(&result->file_id, hash.data(), sizeof(result->file_id));
			result->create_time = result->modified_time = static_cast<uint32_t>(time(nullptr));
			result->visibility = true;
			result->owner_id = 0;
			result->filename = filename;
			result->file_size = static_cast<uint32_t>(file->size());
			reply.add(result);
		}

		reply.send();
	}

	void bdStorage::upload_files(service_server* server, byte_buffer* buffer) const
	{
		std::string context, platform;
		uint64_t owner{};
		uint32_t count{};
		if (!buffer->read_string(&context, 128) || !buffer->read_uint64(&owner) || !buffer->read_string(&platform, 16) ||
			!buffer->read_uint32(&count) || owner != server->user_id() || count > 64)
			throw std::runtime_error("Invalid user storage upload");

		struct upload
		{
			std::string filename, data;
			uint32_t version{};
			bool priv{};
		};

		std::vector<upload> files(count);
		for (auto& file : files)
		{
			if (!buffer->read_string(&file.filename, 128) || !buffer->read_blob(&file.data, 1048576) ||
				!buffer->read_uint32(&file.version) || !buffer->read_bool(&file.priv))
				throw std::runtime_error("Malformed user storage file");

			user_file(context, file.filename);
		}

		auto reply = server->create_reply(this->task_id());
		for (const auto& file : files)
		{
			if (!utils::io::write_file(user_file(context, file.filename).string(), file.data))
				throw std::runtime_error("User storage write failed");

			auto info = std::make_unique<bdContextUserStorageFileInfo>();
			info->create_time = info->modifed_time = static_cast<uint32_t>(time(nullptr));
			info->owner_id = owner;
			info->account_type = platform;
			info->filename = file.filename;
			info->priv = file.priv;
			reply.add(info);
		}

		reply.send();
	}
}
