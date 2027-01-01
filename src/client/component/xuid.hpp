#pragma once
#include "game/game.hpp"

struct XUID
{
	uint64_t m_id;
	void Deserialize(const game::msg_t* msg);
	void Serialize(const game::msg_t* msg);
	XUID* FromHexString(const char* xuidString);
	XUID* FromMsg(const game::msg_t* msg);
	XUID* FromString(const char* xuidString);
	XUID* FromUInt64(uint64_t id);
	XUID* FromUniversalId(uint64_t id);

	uint64_t GetUniversalId();

	bool IsNull();
	bool IsValid();

	XUID* NullXUID();
	XUID* RandomXUID();

	const char* ToDevString();
	const char* ToHexString();
	const char* ToString();

	bool operator !=(const XUID* xuid);
	XUID* operator =(const XUID* xuid);
	bool operator ==(const XUID* xuid);

};