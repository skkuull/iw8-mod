#include <std_include.hpp>

#include "xuid.hpp"
#include "game/game.hpp"

#include <utils/string.hpp>
#include <utils/cryptography.hpp>

void XUID::Deserialize(const game::msg_t* msg)
{
	this->m_id = game::MSG_ReadInt64(msg);
}

void XUID::Serialize(const game::msg_t* msg)
{
	game::MSG_WriteInt64(msg, this->m_id);
}

XUID* XUID::FromHexString(const char* xuidString)
{
	this->m_id = static_cast<uint64_t>(std::stoull(xuidString, nullptr, 16));
	return this;
}

XUID* XUID::FromMsg(const game::msg_t* msg)
{
	this->Deserialize(msg);
	return this;
}

XUID* XUID::FromString(const char* xuidString)
{
	this->m_id = static_cast<uint64_t>(std::stoull(xuidString, nullptr, 10));
	return this;
}

XUID* XUID::FromUInt64(uint64_t id)
{
	this->m_id = id;
	return this;
}

XUID* XUID::FromUniversalId(uint64_t id)
{
	this->m_id = id;
	return this;
}

uint64_t XUID::GetUniversalId()
{
	return this->m_id;
}

bool XUID::IsNull()
{
	return this->m_id == 0;
}

bool XUID::IsValid()
{
	return this->m_id != 0;
}

XUID* XUID::NullXUID()
{
	this->m_id = 0;
	return this;
}

XUID* XUID::RandomXUID()
{
	uint32_t* RandSeed{};
	uint32_t BackupRandSeed{};

	this->m_id = 0ull;

	RandSeed = game::GetRandSeed();
	BackupRandSeed = *RandSeed;
	*RandSeed = game::Sys_Microseconds() & 0xFFFFFFFF;

	this->m_id = game::I_irand(1, INT_MAX);
	*RandSeed = BackupRandSeed;

	return this;
}

const char* XUID::ToDevString()
{
	return utils::string::va("%zu", this->m_id);
}

const char* XUID::ToHexString()
{
	return utils::string::va("%zx", this->m_id);
}

const char* XUID::ToString()
{
	return utils::string::va("%zu", this->m_id);
}

bool XUID::operator !=(const XUID* xuid)
{
	return this->m_id != xuid->m_id;
}

XUID* XUID::operator =(const XUID* xuid)
{
	this->m_id = xuid->m_id;
	return this;
}

bool XUID::operator ==(const XUID* xuid)
{
	return this->m_id == xuid->m_id;
}