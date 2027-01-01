#pragma once

#include "game.hpp"
#include "structs.hpp"

namespace dvars
{
	extern game::dvar_t* branding;
	extern game::dvar_t* branding_dev;
	extern game::dvar_t* lui_debug;
	extern game::dvar_t* r_fullbright;
	extern game::dvar_t* player_sustainAmmo;
	extern game::dvar_t* jump_enableFallDamage;
	extern game::dvar_t* jump_height;
	extern game::dvar_t* jump_slowDownEnable;
	extern game::dvar_t* cg_endSlide;
	extern game::dvar_t* cg_weaponImpactType;
	extern game::dvar_t* bg_mantle;

	std::string dvar_get_vector_domain(const int components, const game::DvarLimits& domain);
	std::string dvar_get_domain(const game::DvarType type, const game::DvarLimits& domain);

	std::string dvar_get_name(const game::dvar_t* dvar);
	std::string dvar_get_description(const game::dvar_t* dvar);
	void dvar_set_name(const game::dvar_t* dvar, const std::string& name);
	void dvar_set_description(const game::dvar_t* dvar, const std::string& description);
}