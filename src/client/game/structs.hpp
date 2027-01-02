#pragma once
#include "types/database.hpp"

namespace game
{
	using namespace database;

	struct directory_t
	{
		char path[256];
		char gamedir[256];
	};

	struct searchpath_s
	{
		searchpath_s* next;
		directory_t* dir;
		int bLocalized;
		int playersFolder;
		int language;
		int pad;
	};

	enum TraceHitType : __int32
	{
		TRACE_HITTYPE_BEGIN = 0x0,
		TRACE_HITTYPE_NONE = 0x0,
		TRACE_HITTYPE_ENTITY = 0x1,
		TRACE_HITTYPE_DYNENT_MODEL = 0x2,
		TRACE_HITTYPE_DYNENT_BRUSH = 0x3,
		TRACE_HITTYPE_GLASS = 0x4,
		TRACE_HITTYPE_SCRIPTABLE = 0x5,
		TRACE_HITTYPE_CLIENT_MODEL = 0x6,
		TRACE_HITTYPE_END = 0x6,
	};

	enum TraceHitSubType : __int32
	{
		TRACE_HITSUBTYPE_NONE = 0x0,
		TRACE_HITSUBTYPE_COVERWALL = 0x1,
	};

	struct TraceSubTypeData_CoverWall
	{
		unsigned __int16 id;
	};

	union TraceHitSubTypeData
	{
		TraceSubTypeData_CoverWall coverWall;
	};

	struct trace_t
	{
		float fraction;
		vec3_t position;
		vec3_t normal;
		int surfaceFlags;
		int contents;
		TraceHitType hitType;
		TraceHitSubType hitSubType;
		unsigned int hitId;
		float fractionForHitType;
		unsigned __int16 modelIndex;
		scr_string_t partName;
		unsigned __int16 partGroup;
		TraceHitSubTypeData subTypeData;
		bool allsolid;
		bool startsolid;
		bool walkable;
		bool getPenetration;
		bool removePitchAndRollRotations;
		float closestPointsPenetration;
		char surfaceIndex;
		const char* debugHitName;
	};

	struct BNetAuthState_s
	{
		int state;				// 0x0000
		char __pad0[0x2CC];  	// 0x0004
		bool authenticated;  	// 0x02D0
		char __pad1[0x23];	    // 0x02D1
		int v3;				    // 0x02F4
		char v4;				// 0x02F8
		char __pad2[0x3];	    // 0x02F9
		int v5;				    // 0x02FC
	};

	struct MessageLine
	{
		int messageIndex;
		int textBufPos;
		int textBufSize;
		int typingStartTime;
		int lastTypingSoundTime;
		int flags;
	};

	struct MessageWindow
	{
		game::MessageLine* lines;
		void* messages;
		const char* circularTextBuffer;
		int textBufSize;
		int lineCount;
		int padding;
		int scrollTime;
		int fadeIn;
		int fadeOut;
		int textBufPos;
		int firstLineIndex;
		int activeLineCount;
		int messageIndex;
	};

	enum netadrtype_t
	{
		NA_BAD = 0x0,
		NA_LOOPBACK = 0x1,
		NA_BROADCAST = 0x2,
		NA_IP = 0x3,
		NA_RAW = 0x4,
	};

	enum netsrc_t
	{
		NS_CLIENT1 = 0x0,
		NS_CLIENT2 = 0x1,
		NS_MAXCLIENTS = 0x2,
		NS_SERVER = 0x2,
		NS_PACKET = 0x3,
		NS_BOT_FIRST = 0x4,
		NS_BOT_LAST = 0x2713,
		NS_INVALID_NETSRC = 0x2714,
	};

	struct netadr_t
	{
		netadrtype_t type;
		unsigned char ip[4];
		unsigned __int16 port;
		unsigned __int16 flags;
		netsrc_t localNetID;
		unsigned int addrHandleIndex;
	};

	struct NetPingInfo
	{
		bool initialized;
		unsigned __int64 netTicks;
		unsigned __int64 sockTicks;
	};

	struct CmdText
	{
		byte* data;
		int maxsize;
		int cmdsize;
	};

	struct CmdArgs
	{
		int nesting;
		int localClientNum[8];
		int controllerIndex[8];
		int argc[8];
		const char** argv[8];
	};

	struct cmd_function_s
	{
		cmd_function_s* next;
		const char* name;
		const char** autoCompleteList;
		unsigned int autoCompleteListCount;
		void(__fastcall* function)();
	};

	struct XNADDR
	{
		unsigned __int8 addrBuff[84];
	};

	struct bdSecurityID
	{
		unsigned __int8 ab[8];
	};

	struct bdSecurityKey
	{
		unsigned __int8 ab[16];
	};

	struct XSECURITY_INFO
	{
		bdSecurityID m_id;
		bdSecurityKey m_key;
	};

	struct XSESSION_INFO
	{
		XNADDR m_address;
		XSECURITY_INFO m_security;
	};

	static_assert(sizeof(XSESSION_INFO) == 0x6C);

	struct SessionDynamicData
	{
		XSESSION_INFO sessionInfo;
	};

	struct SessionData
	{
		int controllerIndex;
		SessionDynamicData dyn;
	};

	assert_offsetof(SessionData, dyn, 0x4);

	enum PartyType : __int32
	{
		GAME_LOBBY_ID = 0x0,
		PRIVATE_PARTY_ID = 0x1,
		ANY_PARTY_ID = 0x2,
	};

	enum VoteType : __int32
	{
		PARTY_VOTE_NO_VOTE = 0x0,
		PARTY_VOTE_NEXT_MAP = 0x1,
		PARTY_VOTE_ALTERNATE_MAP = 0x2,
		PARTY_VOTE_RANDOM_MAP = 0x3,
	};

	struct PartyData
	{
		SessionData* session;
		char __pad0[0x4BF04];
		PartyType partyId;
		const char* partyName;
		int connectivityBits;
		int connectivityUpdateTime;
		int mapPackFlags;
		int lastPartyStateTime;
		int gameStartTime;
		int interEndTime;
		int inactiveKeepaliveTime;
		int maxGameSlots;
		int partyMembersBits;
		unsigned __int64 lobbySteamID;
		int areWeHost;
		int inParty;
		int party_systemActive;
		int stopAfterRound;
		bool disableGo;
		bool m_disbandAfterRound;
		bool m_gameStartSkipCountdown;
		unsigned __int64 m_lobbyId;
		int backingOut;
		VoteType vote;
		int uploadSentTime;
		int lastMemberInfoTime;
		int hostTimeouts;
		unsigned int backedOutMemberBits[8];
		int hostPresenceIndex;
		unsigned int lobbyFlags;
		int gameFlags;
		bool joiningAGameInProgress;
		bool gameStartRequested;
	};

	assert_offsetof(PartyData, partyId, 0x4BF0C);
	assert_offsetof(PartyData, partyName, 0x4BF10);
	assert_offsetof(PartyData, gameStartTime, 0x4BF28);
	assert_offsetof(PartyData, areWeHost, 0x4BF48);
	assert_offsetof(PartyData, inParty, 0x4BF4C);
	assert_offsetof(PartyData, party_systemActive, 0x4BF50);
	assert_offsetof(PartyData, m_gameStartSkipCountdown, 0x4BF5A);
	assert_offsetof(PartyData, m_lobbyId, 0x4BF60);
	assert_offsetof(PartyData, lastMemberInfoTime, 0x4BF74);
	assert_offsetof(PartyData, backedOutMemberBits, 0x4BF7C);
	assert_offsetof(PartyData, lobbyFlags, 0x4BFA0);
	assert_offsetof(PartyData, gameStartRequested, 0x4BFA9);

	enum PartyHostType : __int32
	{
		PARTY_HOST_CLIENT = 0x0,
		PARTY_HOST_DEDI = 0x1,
	};

	enum ThreadContext
	{
		THREAD_CONTEXT_MAIN = 0,
		THREAD_CONTEXT_BACKEND = 1,
	};

	enum errorParm
	{
		ERR_FATAL = 0,
		ERR_DROP = 1,
		ERR_SERVERDISCONNECT = 2,
		ERR_DISCONNECT = 3,
		ERR_SCRIPT = 4,
		ERR_SCRIPT_DROP = 5,
		ERR_LOCALIZATION = 6,
		ERR_MAPLOADERRORSUMMARY = 7,
	};

	enum Sys_Folder
	{
		SF_ZONE = 0x0,
		SF_ZONE_LOC = 0x1,
		SF_VIDEO = 0x2,
		SF_VIDEO_LOC = 0x3,
		SF_VIDEO_TERRITORY = 0x4,
		SF_PAKFILE = 0x5,
		SF_PAKFILE_LOC = 0x6,
		SF_ZONE_TERRITORY = 0x7,
		SF_COUNT = 0x8,
	};

	enum Sys_FileFlags : std::uint32_t
	{
		SYS_FILE_OVERLAPPED = 0x8,
		SYS_FILE_NO_BUFFERING = 0x10,
	};

	enum GameModeType : std::uint32_t
	{
		GAME_MODE_NONE = 0x0,
		GAME_MODE_SP = 0x1,
		GAME_MODE_MP = 0x2,
		GAME_MODE_CP = 0x3,
	};

	enum connstate_t : std::uint32_t
	{
		CA_DISCONNECTED = 0x0,
		CA_CONNECTING = 0x1,
		CA_CHALLENGING = 0x2,
		CA_CONNECTED = 0x3,
		CA_SENDINGSTATS = 0x4,
		CA_REQUESTING_MATCH_RULES = 0x5,
		CA_STARTING = 0x6,
		CA_LOADING = 0x7,
		CA_PRIMED = 0x8,
		CA_ACTIVE = 0x9,
		CA_MAP_RESTART = 0xA,
	};

	struct clientUIActive_t
	{
		char __pad0[4];
		int keyCatchers;
		connstate_t connectionState;
		char __pad1[24];
		unsigned char frontEndSceneState[1];
		bool cgameInitialized;
		char __pad2[402];
	};
	assert_sizeof(clientUIActive_t, 0x1B8);
	assert_offsetof(clientUIActive_t, keyCatchers, 0x4);
	assert_offsetof(clientUIActive_t, connectionState, 0x8);
	assert_offsetof(clientUIActive_t, frontEndSceneState, 0x24);
	assert_offsetof(clientUIActive_t, cgameInitialized, 0x25);

	struct ClActiveClientMP
	{
		char __pad0[0x25688];
		struct
		{
			unsigned char state[1];
			char __pad0[39];
			unsigned int numClients;
		} snap;
	};
	assert_offsetof(ClActiveClientMP, snap.state, 0x25688);
	assert_offsetof(ClActiveClientMP, snap.numClients, 0x256B0);

	enum Com_GameMode_Feature : std::int32_t
	{
		FEATURE_GRAVITY = 33,
		FEATURE_TIMESCALE = 70,
		FEATURE_RANDOM_PLAYERCARD_WHEN_MISSING = 163,
	};

	enum FontType
	{
		FONT_TYPE_BIG_FONT = 2,
		FONT_TYPE_SMALL_FONT = 3,
		FONT_TYPE_BOLD_FONT = 4,
		FONT_TYPE_CONSOLE_FONT = 5,
		FONT_TYPE_OBJECTIVE_FONT = 6,
		FONT_TYPE_TEXT_FONT = 7,
		FONT_TYPE_EXTRA_BIG_FONT = 8,
		FONT_TYPE_HUD_BIG_FONT = 9,
		FONT_TYPE_HUD_SMALL_FONT = 10,
	};

	enum FontStyle
	{
		FONT_STYLE_NONE = 0,
		FONT_STYLE_SHADOW = 3,
		FONT_STYLE_STRONG_SHADOW = 6,
		FONT_STYLE_OUTLINE = 7,
		FONT_STYLE_STRONG_OUTLINE = 8,
	};

	struct rectDef_s
	{
		float x;
		float y;
		float w;
		float h;
		unsigned __int8 horzAlign;
		unsigned __int8 vertAlign;
	};

	struct FontGlowStyle
	{
		float glowMinDistance;
		float glowMaxDistance;
		vec2_t glowUVOffset;
		vec4_t glowColor;
		float outlineGlowMinDistance;
		float outlineGlowMaxDistance;
		vec4_t outlineGlowColor;
	};

	struct GfxFont
	{
		const char* fontName;
		int pixelHeight;
		TTFDef* ttfDef;
	};

	enum ScreenPlacementMode
	{
		SCRMODE_FULL = 0x0,
		SCRMODE_DISPLAY = 0x1,
		SCRMODE_INVALID = 0x2,
		SCRMODE_COUNT = 0x3,
	};

	struct ScreenPlacement
	{
		vec2_t scaleVirtualToReal;
		vec2_t scaleVirtualToFull;
		vec2_t scaleRealToVirtual;
		vec2_t realViewportPosition;
		vec2_t realViewportSize;
		vec2_t virtualViewableMin;
		vec2_t virtualViewableMax;
		vec2_t realViewableMin;
		vec2_t realViewableMax;
		vec2_t virtualAdjustableMin;
		vec2_t virtualAdjustableMax;
		vec2_t realAdjustableMin;
		vec2_t realAdjustableMax;
		vec2_t subScreenLeft;
	};

	struct GfxShaderBufferView
	{
		ID3D12Resource* resource;
		unsigned int view;
	}; assert_sizeof(GfxShaderBufferView, 0x10);

	struct GfxShaderBufferRWView
	{
		ID3D12Resource* rwResource;
		ID3D12Resource* rwCounterResource;
		unsigned int rwView;
		unsigned int rwCounterView;
		char __pad0[0x8];
	}; assert_sizeof(GfxShaderBufferRWView, 0x20);

	enum GfxWrappedBufferDataFlags : std::uint8_t
	{
		GFX_BUFFER_DATA_ALLOCATED = 0x1,
		GFX_BUFFER_DATA_MAPPED = 0x2,
	};

	struct GfxWrappedBuffer
	{
		ID3D12Resource* buffer;
		char __pad0[0x18];
		GfxShaderBufferView view;
		void* data;
		std::uint8_t dataFlags;
		char __pad1[0x7];
	};
	assert_offsetof(GfxWrappedBuffer, view, 0x20);
	assert_offsetof(GfxWrappedBuffer, data, 0x30);
	assert_offsetof(GfxWrappedBuffer, dataFlags, 0x38);
	assert_sizeof(GfxWrappedBuffer, 0x40);

	struct GfxWrappedRWBuffer : GfxWrappedBuffer
	{
		GfxShaderBufferRWView rwView;
	}; assert_sizeof(GfxWrappedRWBuffer, 0x60);

	enum DvarSetSource : std::uint32_t
	{
		DVAR_SOURCE_INTERNAL = 0x0,
		DVAR_SOURCE_EXTERNAL = 0x1,
		DVAR_SOURCE_SCRIPT = 0x2,
		DVAR_SOURCE_UISCRIPT = 0x3,
		DVAR_SOURCE_SERVERCMD = 0x4,
		DVAR_SOURCE_NUM = 0x5,
	};

	enum DvarFlags : std::uint32_t
	{
		DVAR_FLAG_NONE = 0,					// DVAR_NOFLAG
		DVAR_FLAG_SAVED = 0x1,				// DVAR_ARCHIVE
		DVAR_FLAG_LATCHED = 0x2,			// DVAR_LATCH
		DVAR_FLAG_CHEAT = 0x4,				// DVAR_CHEAT
		DVAR_FLAG_REPLICATED = 0x8,			// DVAR_CODINFO
		DVAR_FLAG_NETWORK = 0x10,			// DVAR_SCRIPTINFO
		DVAR_FLAG_TEMP = 0x20,				// DVAR_TEMP
		DVAR_FLAG_TRUE_SAVED = 0x40,		// DVAR_SAVED
		DVAR_FLAG_INTERNAL = 0x80,			// DVAR_INTERNAL
		DVAR_FLAG_EXTERNAL = 0x100,			// DVAR_EXTERNAL
		DVAR_FLAG_USERINFO = 0x200,			// DVAR_USERINFO
		DVAR_FLAG_SERVERINFO = 0x400,		// DVAR_SERVERINFO
		DVAR_FLAG_WRITE = 0x800,			// DVAR_ROM
		DVAR_FLAG_SYSTEMINFO = 0x1000,		// DVAR_SYSTEMINFO
		DVAR_FLAG_READ = 0x2000,			// DVAR_INIT
		DVAR_FLAG_CHANGEABLE_RESET = 0x4000,
		DVAR_FLAG_AUTOEXEC = 0x8000,

		DVAR_UNADDABLE_FLAGS = DVAR_FLAG_LATCHED | DVAR_FLAG_CHEAT | DVAR_FLAG_EXTERNAL | DVAR_FLAG_WRITE | DVAR_FLAG_READ
	};

	enum DvarType : std::uint8_t // numbering from Dvar_ValueToString
	{
		DVAR_TYPE_BOOL = 0x0,
		DVAR_TYPE_FLOAT = 0x1,
		DVAR_TYPE_FLOAT_2 = 0x2,
		DVAR_TYPE_FLOAT_3 = 0x3,
		DVAR_TYPE_FLOAT_4 = 0x4,
		DVAR_TYPE_INT = 0x5,
		DVAR_TYPE_INT64 = 0x6,
		DVAR_TYPE_UINT64 = 0x7,
		DVAR_TYPE_ENUM = 0x8,
		DVAR_TYPE_STRING = 0x9,
		DVAR_TYPE_COLOR = 0xA,
		DVAR_TYPE_FLOAT_3_COLOR = 0xB,
		DVAR_TYPE_COUNT = 0xC,

		boolean = 0,
		value = 1,
		vec2 = 2,
		vec3 = 3,
		vec4 = 4,
		integer = 5,
		integer64 = 6,
		unsigned_integer64 = 7,
		enumeration = 8,
		string = 9,
		color = 10,
		rgb = 11, // Color without alpha
	};


	struct DvarValueBool
	{
		bool enabled;
		char pad[3];
		int hashedValue;
	};

	struct DvarValueInt
	{
		int integer;
		int hashedValue;
	};

	struct DvarValueEnum
	{
		int defaultIndex;
		int hashedValue;
	};

	union DvarValue
	{
		bool enabled;
		int integer;
		unsigned int unsignedInt;
		__int64 integer64;
		unsigned __int64 unsignedInt64;
		float value;
		float vector[4];
		const char* string;
		unsigned __int8 color[4];

		DvarValueBool boolean_;
		DvarValueInt integer_;
		DvarValueEnum enumeration_;
	};

	struct BbConstUsageFlags
	{
		bool initialized;
		DvarValue codeValue;
	};

	struct $A37BA207B3DDD6345C554D4661813EDD
	{
		int stringCount;
		const char* const* strings;
	};

	struct $9CA192F9DB66A3CB7E01DE78A0DEA53D
	{
		int min;
		int max;
	};

	struct $251C2428A496074035CACA7AAF3D55BD
	{
		float min;
		float max;
	};

	union DvarLimits
	{
		$A37BA207B3DDD6345C554D4661813EDD enumeration;
		$9CA192F9DB66A3CB7E01DE78A0DEA53D integer;
		$251C2428A496074035CACA7AAF3D55BD value;
		$251C2428A496074035CACA7AAF3D55BD vector;
	};

	struct dvar_t
	{
		const char* name;
		unsigned int checksum;
		const char* description;
		unsigned int flags;
		char level[1];
		DvarType type;
		bool modified;
		unsigned __int16 hashNext;
		DvarValue current;
		DvarValue latched;
		DvarValue reset;
		DvarLimits domain;
		BbConstUsageFlags BbConstUsageFlags;
	}; static_assert(sizeof(dvar_t) == 128);

	enum keyNum_t
	{
		K_NONE = 0x0,
		K_BUTTON_A = 0x1,
		K_FIRST = 0x1,
		K_FIRSTGAMEPADBUTTON_RANGE_1 = 0x1,
		K_BUTTON_B = 0x2,
		K_BUTTON_X = 0x3,
		K_BUTTON_Y = 0x4,
		K_BUTTON_LSHLDR = 0x5,
		K_BUTTON_RSHLDR = 0x6,
		K_LASTGAMEPADBUTTON_RANGE_1 = 0x6,
		K_TAB = 0x9,
		K_ENTER = 0xD,
		K_BUTTON_START = 0xE,
		K_FIRSTGAMEPADBUTTON_RANGE_2 = 0xE,
		K_BUTTON_BACK = 0xF,
		K_BUTTON_LSTICK = 0x10,
		K_BUTTON_RSTICK = 0x11,
		K_BUTTON_LTRIG = 0x12,
		K_BUTTON_RTRIG = 0x13,
		K_DPAD_UP = 0x14,
		K_FIRSTDPAD = 0x14,
		K_DPAD_DOWN = 0x15,
		K_DPAD_LEFT = 0x16,
		K_DPAD_RIGHT = 0x17,
		K_LASTDPAD = 0x17,
		K_LASTGAMEPADBUTTON_RANGE_2 = 0x17,
		K_BUTTON_LSTICK_ALTIMAGE = 0x18,
		K_BUTTON_RSTICK_ALTIMAGE = 0x19,
		K_ESCAPE = 0x1B,
		K_APAD1_UP = 0x1C,
		K_FIRSTGAMEPADBUTTON_RANGE_3 = 0x1C,
		K_FIRSTAPAD = 0x1C,
		K_APAD1_DOWN = 0x1D,
		K_APAD1_LEFT = 0x1E,
		K_APAD1_RIGHT = 0x1F,
		K_LASTAPAD = 0x1F,
		K_LASTGAMEPADBUTTON_RANGE_3 = 0x1F,
		K_SPACE = 0x20,
		K_POUND = 0x23,
		K_APOSTROPHE = 0x27,
		K_COMMA = 0x2C,
		K_MINUS = 0x2D,
		K_PERIOD = 0x2E,
		K_SLASH = 0x2F,
		K_0 = 0x30,
		K_1 = 0x31,
		K_2 = 0x32,
		K_3 = 0x33,
		K_4 = 0x34,
		K_5 = 0x35,
		K_6 = 0x36,
		K_7 = 0x37,
		K_8 = 0x38,
		K_9 = 0x39,
		K_SEMICOLON = 0x3B,
		K_ISOB00 = 0x3C,
		K_EQUAL = 0x3D,
		K_LEFTBRACKET = 0x5B,
		K_BACKSLASH = 0x5C,
		K_RIGHTBRACKET = 0x5D,
		K_JIS_BACKSLASH = 0x5F,
		K_GRAVE = 0x60,
		K_A = 0x61,
		K_B = 0x62,
		K_C = 0x63,
		K_D = 0x64,
		K_E = 0x65,
		K_F = 0x66,
		K_G = 0x67,
		K_H = 0x68,
		K_I = 0x69,
		K_J = 0x6A,
		K_K = 0x6B,
		K_L = 0x6C,
		K_M = 0x6D,
		K_N = 0x6E,
		K_O = 0x6F,
		K_P = 0x70,
		K_Q = 0x71,
		K_R = 0x72,
		K_S = 0x73,
		K_T = 0x74,
		K_U = 0x75,
		K_V = 0x76,
		K_W = 0x77,
		K_X = 0x78,
		K_Y = 0x79,
		K_Z = 0x7A,
		K_JIS_YEN = 0x7C,
		K_TILDE = 0x7E,
		K_BACKSPACE = 0x7F,
		K_CAPSLOCK = 0x80,
		K_PRINTSCREEN = 0x81,
		K_SCROLLLOCK = 0x82,
		K_PAUSE = 0x83,
		K_UPARROW = 0x84,
		K_DOWNARROW = 0x85,
		K_LEFTARROW = 0x86,
		K_RIGHTARROW = 0x87,
		K_LALT = 0x88,
		K_RALT = 0x89,
		K_LCTRL = 0x8A,
		K_RCTRL = 0x8B,
		K_LSHIFT = 0x8C,
		K_RSHIFT = 0x8D,
		K_LWIN = 0x8E,
		K_RWIN = 0x8F,
		K_MENU = 0x90,
		K_HIRAGANA = 0x91,
		K_HENKAN = 0x92,
		K_MUHENKAN = 0x93,
		K_INS = 0x94,
		K_DEL = 0x95,
		K_PGDN = 0x96,
		K_PGUP = 0x97,
		K_HOME = 0x98,
		K_END = 0x99,
		K_F1 = 0x9A,
		K_F2 = 0x9B,
		K_F3 = 0x9C,
		K_F4 = 0x9D,
		K_F5 = 0x9E,
		K_F6 = 0x9F,
		K_F7 = 0xA0,
		K_F8 = 0xA1,
		K_F9 = 0xA2,
		K_F10 = 0xA3,
		K_F11 = 0xA4,
		K_F12 = 0xA5,
		K_F13 = 0xA6,
		K_F14 = 0xA7,
		K_F15 = 0xA8,
		K_KP_HOME = 0xA9,
		K_KP_UPARROW = 0xAA,
		K_KP_PGUP = 0xAB,
		K_KP_LEFTARROW = 0xAC,
		K_KP_NUMPAD_5 = 0xAD,
		K_KP_RIGHTARROW = 0xAE,
		K_KP_END = 0xAF,
		K_KP_DOWNARROW = 0xB0,
		K_KP_PGDN = 0xB1,
		K_KP_ENTER = 0xB2,
		K_KP_INS = 0xB3,
		K_KP_DEL = 0xB4,
		K_KP_SLASH = 0xB5,
		K_KP_MINUS = 0xB6,
		K_KP_PLUS = 0xB7,
		K_KP_NUMLOCK = 0xB8,
		K_KP_STAR = 0xB9,
		K_KP_EQUALS = 0xBA,
		K_MOUSE1 = 0xBB,
		K_START_MOUSEBUTTON = 0xBB,
		K_START_MOUSE = 0xBB,
		K_MOUSE2 = 0xBC,
		K_MOUSE3 = 0xBD,
		K_MOUSE4 = 0xBE,
		K_MOUSE5 = 0xBF,
		K_LAST_MOUSEBUTTON = 0xBF,
		K_MWHEELDOWN = 0xC0,
		K_START_MOUSEWHEEL = 0xC0,
		K_MWHEELUP = 0xC1,
		K_MWHEELLEFT = 0xC2,
		K_MWHEELRIGHT = 0xC3,
		K_LAST_MOUSEWHEEL = 0xC3,
		K_LAST_MOUSE = 0xC3,
		K_BUTTON_BACK_LTRIG = 0xC4,
		K_BUTTON_BACK_LSHLDR = 0xC5,
		K_BUTTON_BACK_RTRIG = 0xC6,
		K_BUTTON_BACK_RSHLDR = 0xC7,
		K_BUTTON_BACK_A = 0xC8,
		K_BUTTON_BACK_B = 0xC9,
		K_BUTTON_BACK_X = 0xCA,
		K_BUTTON_BACK_Y = 0xCB,
		K_BUTTON_BACK_LSTICK = 0xCC,
		K_BUTTON_BACK_RSTICK = 0xCD,
		K_BUTTON_BACK_UP = 0xCE,
		K_BUTTON_BACK_DOWN = 0xCF,
		K_BUTTON_BACK_LEFT = 0xD0,
		K_BUTTON_BACK_RIGHT = 0xD1,
		K_BUTTON_VITA_L1 = 0xD2,
		K_BUTTON_VITA_R1 = 0xD3,
		K_BUTTON_VITA_L2 = 0xD4,
		K_BUTTON_VITA_R2 = 0xD5,
		K_BUTTON_VITA_L3 = 0xD6,
		K_BUTTON_VITA_R3 = 0xD7,
		K_BUTTON_VITA_TOUCHPAD = 0xD8,
		K_BUTTON_OPTIONS = 0xD9,
		K_APAD2_UP = 0xDA,
		K_FIRSTGAMEPADBUTTON_RANGE_4 = 0xDA,
		K_FIRSTBPAD = 0xDA,
		K_APAD2_DOWN = 0xDB,
		K_APAD2_LEFT = 0xDC,
		K_APAD2_RIGHT = 0xDD,
		K_LASTBPAD = 0xDD,
		K_LASTGAMEPADBUTTON_RANGE_4 = 0xDD,
		K_INHERIT = 0xDE,
		K_LAST_KEY = 0xDE,
	};

	enum keyCatch_t : std::uint8_t
	{
		KEYCATCH_CONSOLE = 0x1,
		KEYCATCH_MESSAGE = 0x20,
		KEYCATCH_UI = 0x40,
	};

	enum InputContext : std::uint8_t
	{
		INPUT_CONTEXT_ONFOOT = 2,
		INPUT_CONTEXT_GLOBAL = 10,
		INPUT_CONTEXT_COUNT = 15,
	};

	enum Bind : std::uint8_t
	{
		BIND_VOID = 0x0,
		BIND_CHATMODEPUBLIC = 0x77,
		BIND_CHATMODETEAM = 0x78,
		BIND_CHATMODELASTUSED = 0x79,
	};

	struct CL_KeyBind
	{
		Bind action;
		std::uint8_t slot;
	};
	assert_sizeof(CL_KeyBind, 0x2);

	struct CL_KeyBindings
	{
		struct ActionData
		{
			std::uint8_t slotData[2];
			std::uint8_t inherit;
		};

		struct ContextData
		{
			ActionData actionData[255];
			CL_KeyBind keyBinds[222];
		};

		ContextData m_contextData[INPUT_CONTEXT_COUNT];
	};
	assert_sizeof(CL_KeyBindings::ContextData, 0x4B9);
	assert_offsetof(CL_KeyBindings::ContextData, keyBinds, 0x2FD);
	assert_sizeof(CL_KeyBindings, 0x46D7);

	struct KeyState
	{
		const char* bindingCheat;
		int activeBinding;
		unsigned __int8 repeats;
		bool isSuperUser;
		bool down;
	};

	struct field_t
	{
		int cursor;
		int scroll;
		int drawWidth;
		int widthInPixels;
		float charHeight;
		int fixedSize;
		char buffer[256];
	};

	struct PlayerKeyState
	{
		field_t chatField;
		int chat_team;
		int overstrikeMode;
		int anyKeyDown;
		KeyState keys[256];
		char __pad1[16];
	}; static_assert(sizeof(PlayerKeyState) == 0x1138);

	enum team_t : __int32
	{
		TEAM_ZERO = 0x0,
		TEAM_FREE = 0x0,
		TEAM_BAD = 0x0,
		TEAM_ONE = 0x1,
		TEAM_AXIS = 0x1,
		TEAM_TWO = 0x2,
		TEAM_ALLIES = 0x2,
		TEAM_THREE = 0x3,
		TEAM_FOUR = 0x4,
		TEAM_NEUTRAL = 0x4,
		TEAM_FIVE = 0x5,
		TEAM_DEAD = 0x5,
		TEAM_SIX = 0x6,
		TEAM_SP_NUM_TEAMS = 0x6,
		TEAM_SEVEN = 0x7,
		TEAM_EIGHT = 0x8,
		TEAM_NINE = 0x9,
		TEAM_TEN = 0xA,
		TEAM_ELEVEN = 0xB,
		TEAM_TWELVE = 0xC,
		TEAM_THIRTEEN = 0xD,
		TEAM_FOURTEEN = 0xE,
		TEAM_FIFTEEN = 0xF,
		TEAM_SIXTEEN = 0x10,
		TEAM_SEVENTEEN = 0x11,
		TEAM_EIGHTEEN = 0x12,
		TEAM_NINETEEN = 0x13,
		TEAM_TWENTY = 0x14,
		TEAM_TWENTY_ONE = 0x15,
		TEAM_TWENTY_TWO = 0x16,
		TEAM_TWENTY_THREE = 0x17,
		TEAM_TWENTY_FOUR = 0x18,
		TEAM_TWENTY_FIVE = 0x19,
		TEAM_TWENTY_SIX = 0x1A,
		TEAM_TWENTY_SEVEN = 0x1B,
		TEAM_TWENTY_EIGHT = 0x1C,
		TEAM_TWENTY_NINE = 0x1D,
		TEAM_THIRTY = 0x1E,
		TEAM_THIRTY_ONE = 0x1F,
		TEAM_THIRTY_TWO = 0x20,
		TEAM_THIRTY_THREE = 0x21,
		TEAM_THIRTY_FOUR = 0x22,
		TEAM_THIRTY_FIVE = 0x23,
		TEAM_THIRTY_SIX = 0x24,
		TEAM_THIRTY_SEVEN = 0x25,
		TEAM_THIRTY_EIGHT = 0x26,
		TEAM_THIRTY_NINE = 0x27,
		TEAM_FORTY = 0x28,
		TEAM_FORTY_ONE = 0x29,
		TEAM_FORTY_TWO = 0x2A,
		TEAM_FORTY_THREE = 0x2B,
		TEAM_FORTY_FOUR = 0x2C,
		TEAM_FORTY_FIVE = 0x2D,
		TEAM_FORTY_SIX = 0x2E,
		TEAM_FORTY_SEVEN = 0x2F,
		TEAM_FORTY_EIGHT = 0x30,
		TEAM_FORTY_NINE = 0x31,
		TEAM_FIFTY = 0x32,
		TEAM_FIFTY_ONE = 0x33,
		TEAM_FIFTY_TWO = 0x34,
		TEAM_FIFTY_THREE = 0x35,
		TEAM_FIFTY_FOUR = 0x36,
		TEAM_FIFTY_FIVE = 0x37,
		TEAM_FIFTY_SIX = 0x38,
		TEAM_FIFTY_SEVEN = 0x39,
		TEAM_FIFTY_EIGHT = 0x3A,
		TEAM_FIFTY_NINE = 0x3B,
		TEAM_SIXTY = 0x3C,
		TEAM_SIXTY_ONE = 0x3D,
		TEAM_SIXTY_TWO = 0x3E,
		TEAM_SIXTY_THREE = 0x3F,
		TEAM_SIXTY_FOUR = 0x40,
		TEAM_SIXTY_FIVE = 0x41,
		TEAM_SIXTY_SIX = 0x42,
		TEAM_SIXTY_SEVEN = 0x43,
		TEAM_SIXTY_EIGHT = 0x44,
		TEAM_SIXTY_NINE = 0x45,
		TEAM_SEVENTY = 0x46,
		TEAM_SEVENTY_ONE = 0x47,
		TEAM_SEVENTY_TWO = 0x48,
		TEAM_SEVENTY_THREE = 0x49,
		TEAM_SEVENTY_FOUR = 0x4A,
		TEAM_SEVENTY_FIVE = 0x4B,
		TEAM_SEVENTY_SIX = 0x4C,
		TEAM_SEVENTY_SEVEN = 0x4D,
		TEAM_SEVENTY_EIGHT = 0x4E,
		TEAM_SEVENTY_NINE = 0x4F,
		TEAM_EIGHTY = 0x50,
		TEAM_EIGHTY_ONE = 0x51,
		TEAM_EIGHTY_TWO = 0x52,
		TEAM_EIGHTY_THREE = 0x53,
		TEAM_EIGHTY_FOUR = 0x54,
		TEAM_EIGHTY_FIVE = 0x55,
		TEAM_EIGHTY_SIX = 0x56,
		TEAM_EIGHTY_SEVEN = 0x57,
		TEAM_EIGHTY_EIGHT = 0x58,
		TEAM_EIGHTY_NINE = 0x59,
		TEAM_NINETY = 0x5A,
		TEAM_NINETY_ONE = 0x5B,
		TEAM_NINETY_TWO = 0x5C,
		TEAM_NINETY_THREE = 0x5D,
		TEAM_NINETY_FOUR = 0x5E,
		TEAM_NINETY_FIVE = 0x5F,
		TEAM_NINETY_SIX = 0x60,
		TEAM_NINETY_SEVEN = 0x61,
		TEAM_NINETY_EIGHT = 0x62,
		TEAM_NINETY_NINE = 0x63,
		TEAM_HUNDRED = 0x64,
		TEAM_HUNDRED_ONE = 0x65,
		TEAM_HUNDRED_TWO = 0x66,
		TEAM_HUNDRED_THREE = 0x67,
		TEAM_HUNDRED_FOUR = 0x68,
		TEAM_HUNDRED_FIVE = 0x69,
		TEAM_HUNDRED_SIX = 0x6A,
		TEAM_HUNDRED_SEVEN = 0x6B,
		TEAM_HUNDRED_EIGHT = 0x6C,
		TEAM_HUNDRED_NINE = 0x6D,
		TEAM_HUNDRED_TEN = 0x6E,
		TEAM_HUNDRED_ELEVEN = 0x6F,
		TEAM_HUNDRED_TWELVE = 0x70,
		TEAM_HUNDRED_THIRTEEN = 0x71,
		TEAM_HUNDRED_FOURTEEN = 0x72,
		TEAM_HUNDRED_FIFTEEN = 0x73,
		TEAM_HUNDRED_SIXTEEN = 0x74,
		TEAM_HUNDRED_SEVENTEEN = 0x75,
		TEAM_HUNDRED_EIGHTTEEN = 0x76,
		TEAM_HUNDRED_NINETEEN = 0x77,
		TEAM_HUNDRED_TWENTY = 0x78,
		TEAM_HUNDRED_TWENTY_ONE = 0x79,
		TEAM_HUNDRED_TWENTY_TWO = 0x7A,
		TEAM_HUNDRED_TWENTY_THREE = 0x7B,
		TEAM_HUNDRED_TWENTY_FOUR = 0x7C,
		TEAM_HUNDRED_TWENTY_FIVE = 0x7D,
		TEAM_HUNDRED_TWENTY_SIX = 0x7E,
		TEAM_HUNDRED_TWENTY_SEVEN = 0x7F,
		TEAM_HUNDRED_TWENTY_EIGHT = 0x80,
		TEAM_HUNDRED_TWENTY_NINE = 0x81,
		TEAM_HUNDRED_THIRTY = 0x82,
		TEAM_HUNDRED_THIRTY_ONE = 0x83,
		TEAM_HUNDRED_THIRTY_TWO = 0x84,
		TEAM_HUNDRED_THIRTY_THREE = 0x85,
		TEAM_HUNDRED_THIRTY_FOUR = 0x86,
		TEAM_HUNDRED_THIRTY_FIVE = 0x87,
		TEAM_HUNDRED_THIRTY_SIX = 0x88,
		TEAM_HUNDRED_THIRTY_SEVEN = 0x89,
		TEAM_HUNDRED_THIRTY_EIGHT = 0x8A,
		TEAM_HUNDRED_THIRTY_NINE = 0x8B,
		TEAM_HUNDRED_FORTY = 0x8C,
		TEAM_HUNDRED_FORTY_ONE = 0x8D,
		TEAM_HUNDRED_FORTY_TWO = 0x8E,
		TEAM_HUNDRED_FORTY_THREE = 0x8F,
		TEAM_HUNDRED_FORTY_FOUR = 0x90,
		TEAM_HUNDRED_FORTY_FIVE = 0x91,
		TEAM_HUNDRED_FORTY_SIX = 0x92,
		TEAM_HUNDRED_FORTY_SEVEN = 0x93,
		TEAM_HUNDRED_FORTY_EIGHT = 0x94,
		TEAM_HUNDRED_FORTY_NINE = 0x95,
		TEAM_HUNDRED_FIFTY = 0x96,
		TEAM_HUNDRED_FIFTY_ONE = 0x97,
		TEAM_HUNDRED_FIFTY_TWO = 0x98,
		TEAM_HUNDRED_FIFTY_THREE = 0x99,
		TEAM_HUNDRED_FIFTY_FOUR = 0x9A,
		TEAM_HUNDRED_FIFTY_FIVE = 0x9B,
		TEAM_HUNDRED_FIFTY_SIX = 0x9C,
		TEAM_HUNDRED_FIFTY_SEVEN = 0x9D,
		TEAM_HUNDRED_FIFTY_EIGHT = 0x9E,
		TEAM_HUNDRED_FIFTY_NINE = 0x9F,
		TEAM_HUNDRED_SIXTY = 0xA0,
		TEAM_HUNDRED_SIXTY_ONE = 0xA1,
		TEAM_HUNDRED_SIXTY_TWO = 0xA2,
		TEAM_HUNDRED_SIXTY_THREE = 0xA3,
		TEAM_HUNDRED_SIXTY_FOUR = 0xA4,
		TEAM_HUNDRED_SIXTY_FIVE = 0xA5,
		TEAM_HUNDRED_SIXTY_SIX = 0xA6,
		TEAM_HUNDRED_SIXTY_SEVEN = 0xA7,
		TEAM_HUNDRED_SIXTY_EIGHT = 0xA8,
		TEAM_HUNDRED_SIXTY_NINE = 0xA9,
		TEAM_HUNDRED_SEVENTY = 0xAA,
		TEAM_HUNDRED_SEVENTY_ONE = 0xAB,
		TEAM_HUNDRED_SEVENTY_TWO = 0xAC,
		TEAM_HUNDRED_SEVENTY_THREE = 0xAD,
		TEAM_HUNDRED_SEVENTY_FOUR = 0xAE,
		TEAM_HUNDRED_SEVENTY_FIVE = 0xAF,
		TEAM_HUNDRED_SEVENTY_SIX = 0xB0,
		TEAM_HUNDRED_SEVENTY_SEVEN = 0xB1,
		TEAM_HUNDRED_SEVENTY_EIGHT = 0xB2,
		TEAM_HUNDRED_SEVENTY_NINE = 0xB3,
		TEAM_HUNDRED_EIGHTY = 0xB4,
		TEAM_HUNDRED_EIGHTY_ONE = 0xB5,
		TEAM_HUNDRED_EIGHTY_TWO = 0xB6,
		TEAM_HUNDRED_EIGHTY_THREE = 0xB7,
		TEAM_HUNDRED_EIGHTY_FOUR = 0xB8,
		TEAM_HUNDRED_EIGHTY_FIVE = 0xB9,
		TEAM_HUNDRED_EIGHTY_SIX = 0xBA,
		TEAM_HUNDRED_EIGHTY_SEVEN = 0xBB,
		TEAM_HUNDRED_EIGHTY_EIGHT = 0xBC,
		TEAM_HUNDRED_EIGHTY_NINE = 0xBD,
		TEAM_HUNDRED_NINETY = 0xBE,
		TEAM_HUNDRED_NINETY_ONE = 0xBF,
		TEAM_HUNDRED_NINETY_TWO = 0xC0,
		TEAM_HUNDRED_NINETY_THREE = 0xC1,
		TEAM_HUNDRED_NINETY_FOUR = 0xC2,
		TEAM_HUNDRED_NINETY_FIVE = 0xC3,
		TEAM_HUNDRED_NINETY_SIX = 0xC4,
		TEAM_HUNDRED_NINETY_SEVEN = 0xC5,
		TEAM_HUNDRED_NINETY_EIGHT = 0xC6,
		TEAM_HUNDRED_NINETY_NINE = 0xC7,
		TEAM_TWO_HUNDRED = 0xC8,
		TEAM_MAX_ASSIGNABLE = 0xC8,
		TEAM_SPECTATOR = 0xC9,
		TEAM_FOLLOWER = 0xCA,
		TEAM_MP_NUM_TEAMS = 0xCB,
	};

	enum clientConnected_t : __int32
	{
		CON_DISCONNECTED = 0x0,
		CON_CONNECTING = 0x1,
		CON_CONNECTED = 0x2,
	};

	enum sessionState_t : __int32
	{
		SESS_STATE_PLAYING = 0x0,
		SESS_STATE_DEAD = 0x1,
		SESS_STATE_SPECTATOR = 0x2,
		SESS_STATE_INTERMISSION = 0x3,
	};

	enum PMoveFlagsCommon : std::uint64_t;
	enum PMoveFlagsSP : std::uint64_t;
	enum PMoveFlagsMP : std::uint64_t;

	enum POtherFlagsCommon : std::uint64_t;
	enum POtherFlagsSP : std::uint64_t;
	enum POtherFlagsMP : std::uint64_t;

	enum PLinkFlagsCommon : std::uint32_t;
	enum PLinkFlagsSP : std::uint32_t;
	enum PLinkFlagsMP : std::uint32_t;

	enum EntityStateFlagsCommon : std::uint32_t;
	enum EntityStateFlagsSP : std::uint32_t;
	enum EntityStateFlagsMP : std::uint32_t;

	enum PWeaponFlagsCommon : std::uint64_t;
	enum PWeaponFlagsSP : std::uint64_t;
	enum PWeaponFlagsMP : std::uint64_t;

	template<typename CommonE, typename spE, typename mpE, int bitSize>
	struct GameModeFlagContainer
	{
		static_assert(bitSize % sizeof(unsigned int)* CHAR_BIT == 0, "bitSize must be divisible by sizeof(unsigned int) * CHAR_BIT");
		unsigned int m_flags[bitSize >> (sizeof(unsigned int) + 1)];
	};

	struct BgWeaponHandle
	{
		unsigned int m_mapEntryId;
	};

	enum OffhandClass : __int32
	{
		OFFHAND_CLASS_NONE = 0x0,
		OFFHAND_CLASS_FRAG_GRENADE = 0x1,
		OFFHAND_CLASS_SMOKE_GRENADE = 0x2,
		OFFHAND_CLASS_FLASH_GRENADE = 0x3,
		OFFHAND_CLASS_MOLOTOV = 0x4,
		OFFHAND_CLASS_THROWINGKNIFE = 0x5,
		OFFHAND_CLASS_SHIELD = 0x6,
		OFFHAND_CLASS_OTHER = 0x7,
		OFFHAND_CLASS_COUNT = 0x8,
	};

	struct PlayerWeaponCommonState
	{
		char __pad0[44];
		GameModeFlagContainer<PWeaponFlagsCommon, PWeaponFlagsSP, PWeaponFlagsMP, 64> weapFlags; // 44
		float fWeaponPosFrac; // 52
		char __pad1[2560];
	}; static_assert(sizeof(PlayerWeaponCommonState) == 2616);

	static_assert(offsetof(PlayerWeaponCommonState, weapFlags) == 44);
	static_assert(offsetof(PlayerWeaponCommonState, fWeaponPosFrac) == 52);

	enum QueuedActionState : __int32
	{
		QAS_STATE_NONE = 0x0,
		QAS_STATE_FIRE = 0x1,
		QAS_STATE_FIRE_ALT = 0x2,
		QAS_STATE_MELEE = 0x3,
		QAS_STATE_MELEE_ALT = 0x4,
		QAS_STATE_BALL_PASS = 0x5,
		QAS_INSPECT = 0x6,
		QAS_STATE_MAX = 0x7,
	};

	struct PlayerActiveWeaponState
	{
		int prevWeapAnim;
		int weapAnim;
		int weaponPrevFireTime;
		int weaponFireTime;
		int nextFireTimeCounter;
		int weaponTime;
		int weaponDelay;
		int weaponStartingKickTime;
		int weaponEndingKickTime;
		int weaponState;
		int weapHandFlags;
		int weaponFrameTimeRemainder;
		int rechamberNextFireTime;
		unsigned int weaponShotCount;
		unsigned int meleeHitCount;
		unsigned int ammoInClipBeforeReload;
		int weaponChargeAmount;
		int weaponChargeCooldownTime;
		int weaponFiredAtMaxCharge;
		QueuedActionState queuedActionState;
	};

	struct playerState_s
	{
		int commandTime; // 0
		int serverTime; // 4
		int inputTime; // 8
		int pm_type; // 12
		int pm_time; // 16
		GameModeFlagContainer<PMoveFlagsCommon, PMoveFlagsSP, PMoveFlagsMP, 64> pm_flags; // 20
		GameModeFlagContainer<POtherFlagsCommon, POtherFlagsSP, POtherFlagsMP, 64> otherFlags; // 28
		GameModeFlagContainer<PLinkFlagsCommon, PLinkFlagsSP, PLinkFlagsMP, 32> linkFlags; // 36
		int packedBobCycle[2]; // 40
		vec3_t origin; // 48
		vec3_t velocity; // 60
		char __pad0[96];
		vec3_t delta_angles; // 168
		char __pad1[184];
		GameModeFlagContainer<EntityStateFlagsCommon, EntityStateFlagsSP, EntityStateFlagsMP, 32> eFlags; // 364
		char __pad2[92];
		vec3_t viewangles; // 460
		char __pad3[824];
		PlayerActiveWeaponState weapState[2]; // 1296
		char __pad4[296];
		PlayerWeaponCommonState weapCommon; // 1752
		char __pad5[19612 - sizeof(PlayerWeaponCommonState)];
	}; static_assert(sizeof(playerState_s) == 21364);

	assert_offsetof(playerState_s, pm_type, 12);
	assert_offsetof(playerState_s, delta_angles, 168);
	assert_offsetof(playerState_s, eFlags, 364);
	assert_offsetof(playerState_s, viewangles, 460);
	assert_offsetof(playerState_s, weapState, 1296);
	assert_offsetof(playerState_s, weapCommon, 1752);

	struct clientState_t
	{
		int clientIndex;
		team_t team;
		char __pad[108];
		char name[36];
		char __pad1[492];
	}; static_assert(sizeof(clientState_t) == 644);
	assert_offsetof(clientState_t, team, 0x4);
	assert_offsetof(clientState_t, name, 0x74);

	struct clientSession_t
	{
		clientConnected_t connected;
		sessionState_t sessionState;
		char __pad0[572];
		char name[36];
		char __pad1[28];
		clientState_t cs;
		char __pad2[1136];
	}; static_assert(sizeof(clientSession_t) == 2424);
	assert_offsetof(clientSession_t, name, 0x244);
	assert_offsetof(clientSession_t, cs, 0x284);

	struct gclient_s
	{
		playerState_s ps;
		char __pad0[21368 - sizeof(playerState_s)];
		clientSession_t sess;                                // 21368
		char __pad[24016 - sizeof(clientSession_t) - 21368];
		int flags;                                           // 24016 | 0x5DD0
		char __pad1[40476];
	}; static_assert(sizeof(gclient_s) == 64496);

	static_assert(offsetof(gclient_s, sess) == 21368);
	static_assert(offsetof(gclient_s, flags) == 24016);

	struct gentity_s
	{
		__int16 s_number;              // 2 bytes
		char __pad0[139];              // 139 bytes
		__int16 s_clientNum;           // 2 bytes
		char __pad1[106];              // 106 bytes
		unsigned __int8 r_isInUse;     // 1 byte
		char __pad2[51];               // 51 bytes
		float r_currentOrigin[3];      // 12 bytes (3 floats * 4 bytes)
		float r_currentAngles[3];      // 12 bytes
		char __pad3[8];                // 8 bytes
		gclient_s* client;             // 4 or 8 bytes depending on architecture
		char __pad4[16];               // 16 bytes
		uintptr_t agent;               // 4 or 8 bytes
		char __pad5[8];                // 8 bytes
		int turrentHandlem_objIndex;   // 4 bytes
		int classname;                 // 4 bytes
		int script_classname;          // 4 bytes
		char __pad6[24];               // 24 bytes
		int spawnflags;                // 4 bytes
		unsigned int m_flags;          // 8 bytes (2 * 4 bytes)
		char __pad7[20];               // 16 bytes
		char __pad8[264];              // 264 bytes
		uintptr_t tagInfo;             // 4 or 8 bytes
		char __pad9[728];              // 728 bytes
	}; static_assert(sizeof(gentity_s) == 1440);

	struct msg_t
	{
		int overflowed;
		int readOnly;
		unsigned __int8* data;
		unsigned __int8* splitData;
		int maxsize;
		int cursize;
		int splitSize;
		int readcount;
		int bit;
		int lastEntityRef;
		netsrc_t targetLocalNetID;
		unsigned int compressionFlags;
	};

	enum svscmd_type : __int32
	{
		SV_CMD_NONE = 0x0,
		SV_CMD_CAN_IGNORE = 0x1,
		SV_CMD_RELIABLE = 0x2,
	};

	struct BgStatic;

	struct GameThreadLocalData
	{
		char __pad0[0x10];
		BgStatic* activeStatics;
	};
	assert_offsetof(GameThreadLocalData, activeStatics, 0x10);

	enum SayModes : std::int32_t
	{
		SAY_ALL = 0x0,
		SAY_TEAM = 0x1,
		SAY_TELL = 0x2,
	};

	enum SvClientConnectionState : __int8
	{
		CS_FREE = 0x0,
		CS_ZOMBIE = 0x1,
		CS_RECONNECTING = 0x2,
		CS_CONNECTED = 0x3,
		CS_CLIENTLOADING = 0x4,
		CS_ACTIVE = 0x5,
	};

	enum TestClientType : int
	{
		TC_NONE = 0x0,
		TC_TEST_CLIENT = 0x1,
		TC_BOT = 0x2,
		TC_COUNT = 0x3,
	};

	struct NetConnection
	{
		char __pad0[0x20];
	};

	struct SvClientMP
	{
		char __pad0[0x8];
		SvClientConnectionState state;
		char __pad1[0x52B];
		char name[36];
		char __pad2[0x2E5E8];
		NetConnection clientConnection;
		char __pad3[0x137C];
		int ping;
		char __pad4[0x47E4];
		char playerGuid[21];
		unsigned int scriptId;
		int bIsSplitscreenClient;
		TestClientType testClient;
		char __pad5[0x19FC0];
	};
	assert_offsetof(SvClientMP, state, 0x8);
	assert_offsetof(SvClientMP, name, 0x534);
	assert_offsetof(SvClientMP, clientConnection, 0x2EB40);
	assert_offsetof(SvClientMP, ping, 0x2FEDC);
	assert_offsetof(SvClientMP, playerGuid, 0x346C4);
	assert_offsetof(SvClientMP, scriptId, 0x346DC);
	assert_offsetof(SvClientMP, testClient, 0x346E4);
	assert_sizeof(SvClientMP, 0x4E6A8);

	struct usercmd_s
	{
		char __pad0[272];
	};

	struct SvClient_vtbl
	{
		virtual void unk();
		virtual void SendServerCommand(svscmd_type type, const char* text);
		virtual void SendServerCommandMsg(svscmd_type type, const msg_t msg);
		virtual void ResetSnapshotFramesMyChanges();
		virtual bool IsLocalClient();
		virtual bool IsTestClient();
	};

	struct SvClient
	{
		SvClient_vtbl __vftable;               // 0x0000 (8 bytes)
		SvClientConnectionState state;         // 0x0008 (1 byte)
		char __pad0[7];                        // 0x0009 - 0x000F (7 bytes padding)
		usercmd_s lastUsercmd;			       // 0x0010 - 0x011F (272 bytes)
		gentity_s* gentity;					   // 0x0120 (8 bytes)
	}; static_assert(sizeof(SvClient) == 296); // sizeof = 296 (0x128)

	struct ComCodeTimeScale
	{
		float timeFloat;
	};

	enum DDLType : unsigned int
	{
		DDL_INVALID_TYPE = 0xFFFFFFFF,
		DDL_BYTE_TYPE = 0x0,
		DDL_SHORT_TYPE = 0x1,
		DDL_UINT_TYPE = 0x2,
		DDL_INT_TYPE = 0x3,
		DDL_UINT64_TYPE = 0x4,
		DDL_HASH_TYPE = 0x5,
		DDL_FLOAT_TYPE = 0x6,
		DDL_FIXEDPOINT_TYPE = 0x7,
		DDL_STRING_TYPE = 0x8,
		DDL_STRUCT_TYPE = 0x9,
		DDL_ENUM_TYPE = 0xA,
		DDL_PAD_TYPE = 0xB,
	};

	struct DDLMember
	{
		const char* name;
		int unkttt[2];
		const char* unkstr;
		int bitSize;
		int limitSize;
		int unkthing1;
		int type;
		int externalIndex;
		int rangeLimit;
		int unkthing;
		int arraySize;
		int enumIndex;
		int enumIndex1;
	};


	struct DDLHash
	{
		unsigned int hash;
		int index;
	};

	struct DDLHashTable
	{
		DDLHash* list;
		int count;
		int max;
	};

	struct DDLStruct
	{
		const char* name;
		int bitSize;
		int memberCount;
		DDLMember* members;
		DDLHashTable hashTableUpper;
		DDLHashTable hashTableLower;
	};


	struct DDLEnum
	{
		const char* name;
		int memberCount;
		const char** members;
		DDLHashTable hashTable;
	};

	struct __declspec(align(8)) DDLDef
	{
		char* name;
		unsigned __int16 version;
		unsigned __int64 guidSeed;
		unsigned __int64 guid;
		int bitSize;
		int byteSize;
		DDLStruct* structList;
		int structCount;
		DDLEnum* enumList;
		int enumCount;
		DDLDef* next;
		int headerBitSize;
		int headerByteSize;
		bool paddingUsed;
		bool minimalHeader;
	};

	struct DDLState
	{
		bool isValid;
		int offset;
		int arrayIndex;
		DDLMember* member;
		const DDLDef* ddlDef;
	};

	struct DDLContext
	{
		void* buff;
		int len;
		const DDLDef* def;
		void(__fastcall* accessCB)(const DDLContext*, unsigned int, unsigned int, int);
		void* userData;
		bool obfuscated;
		unsigned int randomInt;
	};

	enum StatsSource
	{
		STATS_ONLINE = 0,
		STATS_OFFLINE = 1,
		STATS_COUNT = 2
	};

	enum StatsGroup
	{
		STATSGROUP_FIRST = 0,
		STATSGROUP_RANKED = 0,
		STATSGROUP_COOP = 1,
		STATSGROUP_COMMON = 2,
		STATSGROUP_RANKEDLOADOUTS = 3,
		STATSGROUP_PRIVATELOADOUTS = 4,
		STATSGROUP_NONGAME = 5,
		STATSGROUP_COUNT = 6,
		STATSGROUP_IGNORE = 7
	};

	enum GamerProfileDataType : __int32
	{
		TYPE_INVALID = 0x0,
		TYPE_BYTE = 0x1,
		TYPE_BOOL = 0x2,
		TYPE_SHORT = 0x3,
		TYPE_INT = 0x4,
		TYPE_FLOAT = 0x5,
		TYPE_STRING = 0x6,
		TYPE_BUFFER = 0x7,
		TYPE_FLAG = 0x8,
	};

	struct GamerProfileDataField
	{
		const char* settingName;
		int64_t offset;
		GamerProfileDataType type;
		int size;
		float defaultVal;
		float minVal;
		float maxVal;
		bool isGameOption;
		char __pad0[3];
		int bitShift;
		char __pad1[4];
	};

	union GamerProfileDataUnion
	{
		uint8_t byteVal;
		bool boolVal;
		int16_t shortVal;
		int intVal;
		float floatVal;
		const char* stringVal;
	};

	struct GamerProfileData
	{
		GamerProfileDataType type;
		char __pad0[4];
		GamerProfileDataUnion u;
	};

	struct Weapon
	{
		unsigned __int16 weaponIdx;
		unsigned __int16 stickerIndices[4];
		unsigned __int16 weaponClientLoadout;
		unsigned __int16 weaponOthers;
		unsigned __int8 weaponAttachments[13];
		unsigned __int8 attachmentVariationIndices[29];
		unsigned __int8 weaponCamo;
		unsigned __int8 weaponLootId;
		unsigned __int8 scopeVariation;
		unsigned __int8 visualAttachmentHighAddr;
	};

	struct GCRef
	{
		uint64_t gcptr64;
	};

	struct MRef
	{
		uint64_t ptr64;
	};

	struct $786714AA453B27E35C60A396A53AD846
	{
		int i;
		unsigned int it;
	};

	struct $7ED85BA58DE8B44E0ED009BFF2314D2D
	{
		unsigned int lo;
		unsigned int hi;
	};

	struct TValue
	{
		uint64_t u64;
		long double n;
		GCRef gcr;
		int64_t it64;
		$786714AA453B27E35C60A396A53AD846 __s4;
		int64_t ftsz;
		$7ED85BA58DE8B44E0ED009BFF2314D2D u32;
	};
	static_assert(sizeof(TValue) == 56);

	struct bdAuthTicket
	{
		unsigned int m_magicNumber;
		unsigned __int8 m_type;
		unsigned int m_titleID;
		unsigned int m_timeIssued;
		unsigned int m_timeExpires;
		unsigned __int64 m_licenseID;
		unsigned __int64 m_userID;
		char m_username[64];
		unsigned __int8 m_sessionKey[24];
		unsigned __int8 m_usingHashMagicNumber[3];
		unsigned __int8 m_hash[4];
	}; // size = 136

	enum XAnimSubTreeID : __int16
	{
		XANIM_SUBTREE_DEFAULT = 0x0,
		XANIM_SUBTREE_ATR_START = 0x1,
		XANIM_SUBTREE_ATR_END = 0x81,
		XANIM_MAX_SUBTREES = 0x82,
	};

	enum XAnimNodeTypeID : __int8
	{
		XANIM_NODE_TYPE_BLEND = 0x0,
		XANIM_NODE_TYPE_ANIMPARTS = 0x1,
		XANIM_NODE_TYPE_CUSTOM_BEGIN = 0x2,
		XANIM_NODE_TYPE_MAX = 0xFE,
		XANIM_NODE_TYPE_CUSTOM_END = 0xFE,
		XANIM_NODE_TYPE_INVALID = 0xFF,
	};

	struct XAnimParent
	{
		unsigned int flags;
		unsigned __int16 children;
		BYTE syncGroup[1];
	};

	union $A480BF2DD00D81611C5C9EC10E0D6457
	{
		game::XAnimParts* parts;
		XAnimParent animParent;
	};

	struct XAnimEntry
	{
		XAnimNodeTypeID nodeType;
		char lod;
		unsigned __int16 numAnims;
		unsigned __int16 parent;
		unsigned __int16 bindingIndex;
		$A480BF2DD00D81611C5C9EC10E0D6457 ___u5;
	};

	struct XAnim_s
	{
		unsigned int size;
		bool initialized;
		bool dirtyBindings;
		char* debugName;
		char** debugAnimNames;
		unsigned __int16 numGameParameters;
		unsigned __int16 maxGameParameters;
		unsigned __int16 numBindings;
		unsigned __int16 maxBindings;
		const void** gameParameterNames;
		void* bindings;
		void* publicNodes;
		unsigned __int16 numPublicNodes;
		unsigned __int16 maxPublicNodes;
		XAnimSubTreeID subTreeID;
		char numLods;
		float lodDistances[4];
		XAnimEntry entries[1];
	};

	namespace hks
	{
		struct lua_State
		{
			GCRef nextgc;
			uint8_t marked;
			uint8_t gct;
			uint8_t dummy_ffid;
			uint8_t status;
			char __pad0[4];
			MRef glref;
			GCRef gclist;
			TValue* base;
			TValue* top;
			MRef maxstack;
			MRef stack;
			GCRef openupval;
			GCRef env;
			void* cframe;
			uint32_t stacksize;
			char __pad1[4];
		};
		static_assert(sizeof(lua_State) == 96);

		struct luaL_Reg
		{
			const char* name;
			int(__fastcall* func)(lua_State*);
		};
	}
}
