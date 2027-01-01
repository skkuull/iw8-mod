#include <std_include.hpp>
#include "../dw_include.hpp"
#include "bdPublisherVariables.hpp"
#include <utils/io.hpp>
#include <utils/properties.hpp>

namespace demonware
{
	bdPublisherVariables::bdPublisherVariables() : service(95, "bdPublisherVariables")
	{
		this->register_task(1, &bdPublisherVariables::retrievePublisherVariables);
	}

	void bdPublisherVariables::retrievePublisherVariables(service_server* server, byte_buffer* buffer) const
	{
		std::string context, name_space;
		if (!buffer->read_string(&context, 128) || !buffer->read_string(&name_space, 128) || !buffer->has_only_zero_padding())
		{
			server->create_reply(this->task_id(), BD_PARAM_PARSE_ERROR).send();
			return;
		}

		auto result = std::make_unique<bdPublisherVariablesInfo>();
		result->majorVersion = 1;
		result->minorVersion = 0;
		result->nameSpace = name_space;
		result->variables = "{}";
		std::string saved;
		const auto path = utils::properties::get_appdata_path() / "demonware" / "publisher-variables.json";
		if (utils::io::read_file(path.string(), &saved))
		{
			rapidjson::Document config;
			config.Parse(saved.data(), saved.size());
			if (config.HasParseError() || !config.IsObject())
			{
				server->create_reply(this->task_id(), BD_SERVICE_NOT_AVAILABLE).send();
				return;
			}
			const auto found = config.FindMember(name_space.c_str());
			if (found != config.MemberEnd())
			{
				if (!found->value.IsObject())
				{
					server->create_reply(this->task_id(), BD_SERVICE_NOT_AVAILABLE).send();
					return;
				}
				rapidjson::StringBuffer json;
				rapidjson::Writer<rapidjson::StringBuffer> writer(json);
				found->value.Accept(writer);
				result->variables.assign(json.GetString(), json.GetSize());
			}
		}
		console::demonware("[publisher variables] namespace %s\n", name_space.c_str());
		auto reply = server->create_reply(this->task_id());
		reply.add(result);
		reply.send();
	}
}
