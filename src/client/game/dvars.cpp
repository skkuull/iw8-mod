#include <std_include.hpp>

#include "game.hpp"
#include "dvars.hpp"
#include "loader/component_loader.hpp"

#include <utils/nt.hpp>
#include <utils/string.hpp>

namespace dvars
{
	game::dvar_t* branding = nullptr;
	game::dvar_t* lui_debug = nullptr;
	game::dvar_t* r_fullbright = nullptr;
	game::dvar_t* player_sustainAmmo = nullptr;
	game::dvar_t* jump_enableFallDamage = nullptr;
	game::dvar_t* jump_height = nullptr;
	game::dvar_t* jump_slowDownEnable = nullptr;
	game::dvar_t* cg_endSlide = nullptr;
	game::dvar_t* cg_weaponImpactType = nullptr;
	game::dvar_t* bg_mantle = nullptr;

	std::string dvar_get_vector_domain(const int components, const game::DvarLimits& domain)
	{
		if (domain.vector.min == -FLT_MAX)
		{
			if (domain.vector.max == FLT_MAX)
			{
				return utils::string::va("Domain is any %iD vector", components);
			}
			else
			{
				return utils::string::va("Domain is any %iD vector with components %g or smaller", components,
					domain.vector.max);
			}
		}
		else if (domain.vector.max == FLT_MAX)
		{
			return utils::string::va("Domain is any %iD vector with components %g or bigger", components,
				domain.vector.min);
		}
		else
		{
			return utils::string::va("Domain is any %iD vector with components from %g to %g", components,
				domain.vector.min, domain.vector.max);
		}
	}

	std::string dvar_get_domain(const game::DvarType type, const game::DvarLimits& domain)
	{
		std::string str;

		switch (type)
		{
		case game::DvarType::boolean:
			return "Domain is 0 or 1"s;

		case game::DvarType::value:
			if (domain.value.min == -FLT_MAX)
			{
				if (domain.value.max == FLT_MAX)
				{
					return "Domain is any number"s;
				}
				else
				{
					return utils::string::va("Domain is any number %g or smaller", domain.value.max);
				}
			}
			else if (domain.value.max == FLT_MAX)
			{
				return utils::string::va("Domain is any number %g or bigger", domain.value.min);
			}
			else
			{
				return utils::string::va("Domain is any number from %g to %g", domain.value.min, domain.value.max);
			}

		case game::DvarType::vec2:
			return dvar_get_vector_domain(2, domain);

		case game::DvarType::rgb:
		case game::DvarType::vec3:
			return dvar_get_vector_domain(3, domain);

		case game::DvarType::vec4:
			return dvar_get_vector_domain(4, domain);

		case game::DvarType::integer:
			if (domain.enumeration.stringCount == INT_MIN)
			{
				if (domain.integer.max == INT_MAX)
				{
					return "Domain is any integer"s;
				}
				else
				{
					return utils::string::va("Domain is any integer %i or smaller", domain.integer.max);
				}
			}
			else if (domain.integer.max == INT_MAX)
			{
				return utils::string::va("Domain is any integer %i or bigger", domain.integer.min);
			}
			else
			{
				return utils::string::va("Domain is any integer from %i to %i", domain.integer.min, domain.integer.max);
			}

		case game::DvarType::color:
			return "Domain is any 4-component color, in RGBA format"s;

		case game::DvarType::enumeration:
			str = "Domain is one of the following:"s;

			for (auto string_index = 0; string_index < domain.enumeration.stringCount; ++string_index)
			{
				str += utils::string::va("\n  %2i: %s", string_index, domain.enumeration.strings[string_index]);
			}

			return str;

		case game::DvarType::string:
			return "Domain is any text"s;

		default:
			return utils::string::va("unhandled dvar type '%i'", type);
		}
	}

	std::unordered_map<const game::dvar_t*, std::string> dvar_names;

	std::string dvar_get_name(const game::dvar_t* dvar)
	{
		const auto offset = dvar_names.find(dvar);
		const auto* registered = offset != dvar_names.end() ? offset->second.data() : nullptr;

		// the game registers its own dvars under their obfuscated name, so look up the real one
		const auto* key = registered ? registered : (dvar ? dvar->name : nullptr);
		if (key)
		{
			const auto* real_name = game::Dvar_DevGetUnobfuscatedName(key);
			if (real_name && *real_name && std::strcmp(real_name, key) != 0)
			{
				return real_name;
			}
		}

		return registered ? registered : "";
	}

	void dvar_set_name(const game::dvar_t* dvar, const std::string& name)
	{
		dvar_names[dvar] = name;
	}

	std::unordered_map<const game::dvar_t*, std::string> dvar_descriptions;

	std::string dvar_get_description(const game::dvar_t* dvar)
	{
		auto offset = dvar_descriptions.find(dvar);
		if (offset != dvar_descriptions.end())
		{
			return offset->second;
		}

		return "";
	}

	void dvar_set_description(const game::dvar_t* dvar, const std::string& description)
	{
		dvar_descriptions[dvar] = description;
	}
}