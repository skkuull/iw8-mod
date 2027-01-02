#pragma once

#include "loader/component_loader.hpp"

#define WEAK __declspec(selectany)

namespace game
{
	/***************************************************************
	 * Functions
	 **************************************************************/

	// Sys_*
	WEAK symbol<int()> Sys_Milliseconds{ 0x14148FCE0 };
	WEAK symbol<bool()> Sys_IsDatabaseReady{ 0x1412CF3B0 };
	WEAK symbol<bool()> Sys_IsDatabaseReady2{ 0x14199D290 };
	WEAK symbol<unsigned __int64()> Sys_Microseconds{ 0x14148FC10 };
	WEAK symbol<void(int critSec)> Sys_EnterCriticalSection{ 0x1413F54F0 };
	WEAK symbol<void(int critSec)> Sys_LeaveCriticalSection{ 0x1413F55F0 };

	// Cmd_*
	WEAK symbol<int()> Cmd_Argc{ 0x1412968B0 };
	WEAK symbol<void()> Cmd_EndTokenizedString{ 0x141296C40 };
	WEAK symbol<int()> Cmd_LocalControllerIndex{ 0x141298040 };
	WEAK symbol<const char* (const int index)> Cmd_Argv{ 0x141296960 };
	WEAK symbol<void(const char* text_in)> Cmd_TokenizeString{ 0x141298590 };
	WEAK symbol<void(const char* cmdName, void(), cmd_function_s* allocedCmd)> Cmd_AddCommandInternal{ 0x1412965F0 };

	// Com_*
	WEAK symbol<void()> Com_CheckError{ 0x1412AA7D0 };
	WEAK symbol<void()> Com_AddStartupCommands{ 0x1412AA1B0 };
	WEAK symbol<void()> Com_WriteConfig{ 0x1412B58D0 };
	WEAK symbol<void(int channel, const char* fmt, ...)> Com_Printf{ 0x1412B0820 };
	WEAK symbol<void(const char* cmdName)> Cmd_RemoveCommand{ 0x141298270 };
	WEAK symbol<void()> Sys_CreateSplashWindow{ 0x141BD36B0 };
	WEAK symbol<void()> Com_SleepToFrameEnd{ 0x1412AA8C0 };
	WEAK symbol<void()> Com_FastFile_Frame_FrontEnd{ 0x1410B29C0 };
	WEAK symbol<bool(const char* mapname)> Com_FastFile_IsLevelPreloadComplete{ 0x1410B34D0 };
	WEAK symbol<void()> Com_CheckRecommendedSettings{ 0x1412AF330 };
	WEAK symbol<bool()> Com_FrontEnd_IsInFrontEnd{ 0x1410C67A0 };
	WEAK symbol<bool()> Com_IsAnyLocalServerRunning{ 0x1412B0250 };
	WEAK symbol<bool()> Com_IsAnyLocalServerStarting{ 0x1412B0270 };
	WEAK symbol<int(int)> Com_PlayerData_GetStatsBlob{ 0x1410CA7A0 };
	WEAK symbol<const DDLDef* (const char* fileName)> Com_DDL_LoadAsset{ 0x14129F3B0 };
	WEAK symbol<void(errorParm code, const char* message, ...)> Com_Error{ 0x1412AB4A0 };
	WEAK symbol<void(float startTimescale, float endTimescale, int deltaMsec)> Com_SetSlowMotion{ 0x1412B4C10 };
	WEAK symbol<bool(const char* pStr, const char** navStrings, int navStringMax, int* navStringCount)> Com_ParseNavStrings{ 0x1412A02E0 };
	WEAK symbol<bool(void* buffer, int len, const DDLDef* def, DDLContext* const ddlContext, uintptr_t a5, void* userData)> Com_DDL_CreateContext{ 0x14129EEC0 };

	// Com_GameMode_*
	WEAK symbol<GameModeType()> Com_GameMode_GetActiveGameMode{ 0x1410C86E0 };
	WEAK symbol<bool(const char* name)> Com_GameMode_SupportsMap{ 0x1410C89D0 };
	WEAK symbol<void(GameModeType)> Com_GameMode_SetDesiredGameMode{ 0x1410C88F0 };
	WEAK symbol<bool(Com_GameMode_Feature, GameModeType)> Com_GameMode_SupportsFeature{ 0x1410C8980 };

	// CL_*
	WEAK symbol<void(int localClientNum, int orMask)> CL_Keys_AddCatcher{ 0x1415BCD60 };
	WEAK symbol<void()> CL_Main_InitRenderer{ 0x1415C35C0 };
	WEAK symbol<void(int localClientNum)> CL_MainMP_CheckForResend{ 0x1415E4FC0 };
	WEAK symbol<void(int localClientNum)> CL_MainMP_Frame{ 0x1415E5E60 };
	WEAK symbol<void()> CL_Screen_Update{ 0x1415CAA50 };
	WEAK symbol<bool(int localClientNum, int mask)> CL_Keys_IsCatcherActive{ 0x1415C0130 };
	WEAK symbol<const char* (int controllerIndex)> CL_PlayerData_GetCustomClanTag{ 0x1415C70E0 };
	WEAK symbol<void(const int controllerIndex, const char* clan_tag)> CL_PlayerData_SetCustomClanTag{ 0x1415C85F0 };
	WEAK symbol<bool(DDLContext* context, int controllerIndex, int statsSource, __int32 statsGroup)> CL_PlayerData_GetDDLBuffer{ 0x1415C7940 };

	// SV_*
	WEAK symbol<bool()> SV_Loaded{ 0x14132D0C0 };
	WEAK symbol<int()> SV_Cmd_Argc{ 0x141298AF0 };
	WEAK symbol<void()> SV_WaitServer{ 0x14132D750 };
	WEAK symbol<void()> SV_CmdsMP_CheckLoadGame{ 0x14136BF60 };
	WEAK symbol<void()> SV_Cmd_EndTokenizedString{ 0x141298B90 };
	WEAK symbol<const char* ()> SV_BotGetRandomName{ 0x141359880 };
	WEAK symbol<SOCKET(const char* ip, int port)> UDP_OpenSocket{ 0x14148F5D0 };
	WEAK symbol<short* ()> SV_ClientMP_AddTestClient{ 0x14136E570 };
	WEAK symbol<const char* (const int index)> SV_Cmd_Argv{ 0x141298B10 };
	WEAK symbol<void(const char* string)> SV_Cmd_TokenizeString{ 0x141298BD0 };
	WEAK symbol<void(netadr_t* from)> SV_ClientMP_DirectConnect{ 0x14136EB20 };
	WEAK symbol<void(short* ent)> SV_ClientMP_SpawnBotOrTestClient{ 0x141373640 };
	WEAK symbol<uintptr_t(int num)> SV_Game_GetPlayerstateForClientNum{ 0x141377780 };
	WEAK symbol<void(bool loadScripts, bool migrate)> SV_CmdsMP_RequestMapRestart{ 0x14136C310 };
	WEAK symbol<void(int clientNum, const char* reason, bool kickedForInactivity)> SV_CmdsMP_KickClientNum{ 0x14136C160 };
	WEAK symbol<void(const char* map, const char* gameType, int clientCount, int agentCount, int serverFramesDuration, bool uitactical, bool mapIsPreloaded, bool migrate)> SV_CmdsMP_StartMapForParty{ 0x14136C8F0 };

	// G_*
	WEAK symbol<void(int clientNum, uintptr_t weapon)> G_Weapon_SelectWeapon{ 0x14127F840 };
	WEAK symbol<uintptr_t(Weapon wp, const char* name)> G_Weapon_GetWeaponForName{ 0x14173F2E0 };
	WEAK symbol<void(uintptr_t ps, uintptr_t weapon, const bool isAlternative, int hadWeapon)> G_Items_InitializeAmmo{ 0x141218A50 };
	WEAK symbol<int(uintptr_t ps, uintptr_t scrContext, uintptr_t weapon, int dualWield, int startInAltMode, int usedBefore)> G_Weapon_GivePlayerWeapon{ 0x14127C8B0 };
	// UI_*
	WEAK symbol<void()> UI_UpdateArenas{ 0x1410C7E70 };
	WEAK symbol<void(int localClientNum, bool skipStartCountdown)> UI_StartServer{ 0x141B9EB70 };
	WEAK symbol<GfxFont* (const ScreenPlacement* scrPlace, int fontEnum, float scale)> UI_GetFontHandle{ 0x141BA0CB0 };
	WEAK symbol<void(unsigned int localClientNum, const char** args, const char* actualScript, float a4)> UI_RunMenuScript{ 0x141B9E5A0 };
	WEAK symbol<void(const ScreenPlacement* scrPlace, float x, float y, float w, float h, int horzAlign, int vertAlign, const float* color, Material* material)> UI_DrawHandlePic{ 0x141B9B440 };
	WEAK symbol<void(const ScreenPlacement* scrPlace, const char* text, const rectDef_s* rect, GfxFont* font, float scale, const vec4_t* color, int style, int textAlignMode)> UI_DrawWrappedTextSubtitled{ 0x141BA2060 };

	// MSG_*
	WEAK symbol<unsigned __int64(const msg_t*)> MSG_ReadInt64{ 0x1412B9270 };
	WEAK symbol<void(const msg_t* msg, const unsigned __int64 value)> MSG_WriteInt64{ 0x1412BA7F0 };
	WEAK symbol<char*(msg_t* msg, char* string, unsigned int maxChars)> MSG_ReadStringLine{ 0x1412B9670 };

	// DDL_*
	WEAK symbol<DDLType(const DDLState*)> DDL_GetType{ 0x142051DD0 };
	WEAK symbol<int(const DDLState* state, const DDLContext* ddlContext)> DDL_GetInt{ 0x142051BF0 };
	WEAK symbol<DDLState* (DDLState* result, const DDLDef* ddlDef)> DDL_GetRootState{ 0x142051C70 };
	WEAK symbol<void(DDLState* param_1, DDLContext* param_2, int param_3)> DDL_SetInt{ 0x142052820 };
	WEAK symbol<const char* (const DDLState* state, const DDLContext* ddlContext)> DDL_GetEnum{ 0x1420519E0 };
	WEAK symbol<bool(DDLState* param_1, DDLContext* param_2, const char* param_3)> DDL_SetEnum{ 0x142052710 };
	WEAK symbol<bool(DDLState* param_1, DDLContext* param_2, const char* param_3)> DDL_SetString{ 0x1420528D0 };
	WEAK symbol<const char* (const DDLState* state, const DDLContext* ddlContext)> DDL_GetString{ 0x142051CD0 };
	WEAK symbol<bool(const DDLState* fromState, DDLState* toState, int depth, const char** path)> DDL_MoveToPath{ 0x142052430 };

	// I_*
	WEAK symbol<int(int min, int max)> I_irand{ 0x1413DD8B0 };
	WEAK symbol<unsigned __int64(const char* str)> I_atoui64{ 0x1413F3300 };
	WEAK symbol<unsigned __int64(const char* str)> I_atoui64_hex{ 0x1413F3310 };

	// Dvar_*
	WEAK symbol<unsigned int()> Dvar_Command{ 0x1412B6B10 };
	WEAK symbol<void(const char* name, const char* string)> Dvar_SetCommand{ 0x1413E8FE0 };
	WEAK symbol<dvar_t* (const char* name)> Dvar_FindVar{ 0x1413E63A0 };
	WEAK symbol<void(void* callback, void* userData)> Dvar_ForEach{ 0x1413E64F0 };
	WEAK symbol<dvar_t* (unsigned int checksum)> Dvar_FindMalleableVar{ 0x1413E62C0 };
	WEAK symbol<void(const dvar_t* dvar)> Dvar_ClearModified{ 0x1413E5890 };
	WEAK symbol<const char* (const dvar_t* dvar)> Dvar_DisplayableLatchedValue{ 0x1413E5CD0 };
	WEAK symbol<void(char* buffer, int index)> Dvar_GetCombinedString{ 0x1412B6CC0 };
	WEAK symbol<const char* (dvar_t* dvar, DvarValue value)> Dvar_ValueToString{ 0x1413EAE90 };
	WEAK symbol<void(dvar_t* dvar, DvarSetSource source)> Dvar_Reset{ 0x1413E8760 };
	WEAK symbol<unsigned int(const char* name)> Dvar_GenerateChecksum{ 0x1413E66C0 };
	WEAK symbol<void(dvar_t* dvar, bool value)> Dvar_SetBool{ 0x1413E8B50 };
	WEAK symbol<void(dvar_t* dvar, int value)> Dvar_SetInt{ 0x1413E97B0 };
	WEAK symbol<void(dvar_t* dvar, float value)> Dvar_SetFloat{ 0x1413E91E0 };
	WEAK symbol<const char*(const char* dvar)> Dvar_GetStringSafe{ 0x1413E69B0 };
	WEAK symbol<void(const char* dvar, const char* value)> Dvar_SetStringByName{ 0x1413E9A20 };
	//WEAK symbol<void(bool cheatOverride)> Dvar_OverrideCheatProtection{ 0x140CEB250 }; NOT FOUND

	WEAK symbol<const char* (const char* key)> Dvar_DevGetObfuscatedName{ 0x140C84BD0 };
	WEAK symbol<const char* (const char* key)> Dvar_DevGetUnobfuscatedName{ 0x140C84C50 };
	WEAK symbol<dvar_t* (const char* name, bool value,
		unsigned int flags, const char* description)> Dvar_RegisterBool{ 0x1413E7670 };
	WEAK symbol<dvar_t* (const char* name, int value, int min, int max,
		unsigned int flags, const char* description)> Dvar_RegisterInt{ 0x1413E7A00 };
	WEAK symbol<dvar_t* (const char* name, float value, float min,
		float max, unsigned int flags, const char* description)> Dvar_RegisterFloat{ 0x1413E7970 };
	WEAK symbol<dvar_t* (const char* name, const char* value,
		unsigned int flags, const char* description)> Dvar_RegisterString{ 0x1413E7A70 };
	WEAK symbol<dvar_t* (const char* name, float x, float y,
		float min, float max, unsigned int flags, const char* description)> Dvar_RegisterVec2{ 0x1413E8060 };
	WEAK symbol<dvar_t* (const char* name, float x, float y, float z,
		float min, float max, unsigned int flags, const char* description)> Dvar_RegisterVec3{ 0x1413E8160 };
	WEAK symbol<dvar_t* (const char* name, float x, float y, float z,
		float w, float min, float max, unsigned int flags, const char* description)> Dvar_RegisterVec4{ 0x1413E8390 };
	WEAK symbol<dvar_t* (const char* dvarName, const char* const* valueList,
		int defaultIndex, unsigned int flags, const char* description)> Dvar_RegisterEnum{ 0x1413E78D0 };

	// DB_*
	WEAK symbol<void()> DB_BackendCallbacks_CancelAllAndFlush{ 0x140D88670 };
	WEAK symbol<bool(const char* zoneName)> DB_IsLocalized{ 0x140F67000 }; // eng_
	WEAK symbol<bool(const char* zoneName)> DB_IsTerritory{ 0x140F67360 }; // ww_
	WEAK symbol<void(XZoneInfo* zoneInfo, unsigned int zoneCount, std::uint8_t syncMode, bool loadServerZone)> DB_LoadXAssets{ 0x1411ACD30 };
	WEAK symbol<void(const XZoneInfo* zoneInfo, unsigned int zoneCount, unsigned int unloadFlags)> DB_UnloadFastfiles{ 0x1411B0730 };
	WEAK symbol<int(const char* name)> DB_Zones_GetZoneIndexFromName{ 0x140F66BD0 };
	WEAK symbol<unsigned __int16()> DB_Zones_GetCurrentZoneLoadIndex{ 0x140F66A20 };
	WEAK symbol<DB_AssetEntry*(XAssetType type, XAssetHeader* header)> DB_LinkXAssetEntry{ 0x1411AC760 };
	WEAK symbol<void(DB_AssetEntry* table, DB_AssetEntry* newEntry, DB_AssetEntry* existingEntry)> DB_AssetEntryTable_MakeFirstStashedEntry{ 0x140F5E350 };
	WEAK symbol<DB_AssetEntry> s_assetTable{ 0x14C815C60 };
	WEAK symbol<unsigned int> s_assetTypeSizes{ 0x142458160 };
	WEAK symbol<void(*)(XAssetHeader from, XAssetHeader to, int keepDestination)> s_moveXAssetHandler{ 0x1423FC890 };
	WEAK symbol<const char* (const XAsset* asset)> DB_Zones_GetZoneNameFromIndex{ 0x140F66CE0 };
	WEAK symbol<XAssetHeader(XAssetType type, const char* name, int allowCreateDefault)> DB_FindXAssetHeader{ 0x1411AA890 };
	WEAK symbol<int(XAssetType type, const char* name)> DB_XAssetExists{ 0x1411B2220 };
	WEAK symbol<XAssetHeader(XAssetType type, XAssetHeader* header)> DB_AddXAsset{ 0x1411A9C90 };
	WEAK symbol<bool(std::int32_t type, void(__cdecl*)(XAssetHeader, void*), const void* inData)> DB_EnumXSafeAssets_FastFile{ 0x1411AA5B0 };
	WEAK symbol<bool(std::int32_t type, void(__cdecl*)(XAssetHeader, void*), const void* inData, bool includeStashed)> DB_EnumXAssets_FastFile{ 0x1411AA730 };
	WEAK symbol<bool(DB_AuthLoadState* auth, const std::uint8_t* chunk, bool* is_hash_table)> DB_AuthLoad_VerifyChunk{ 0x140D87AF0 };
	WEAK symbol<int(DB_AuthLoadReader* reader)> DB_AuthLoad_Inflate{ 0x140D87E40 };
	WEAK symbol<bool(DB_DecompressState* state)> DB_Inflate_Internal{ 0x140D89E10 };
	WEAK symbol<void(const std::uint8_t* data, std::uint32_t size, std::uint8_t out[32])> DB_SHA256{ 0x1411A73D0 };
	WEAK symbol<bool(const char* name, const void* header)> XPak_VerifyPakfile{ 0x14159F800 };
	WEAK symbol<bool(int local_client, int controller, const char* name, bool flag)> Cmd_Exec_ExecuteFromFastfile{ 0x141297140 };
	WEAK symbol<void()> Stream_AlwaysLoaded_Update{ 0x1413A53C0 };
	WEAK symbol<bool()> Stream_AlwaysLoaded_IsLoading{ 0x1413A51A0 };
	WEAK symbol<bool()> Stream_AlwaysLoaded_TimedOut{ 0x1413A51E0 };
	WEAK symbol<void(DB_AsyncIWFileLoad* loader)> DB_AsyncIWFileLoad_BatchRead{ 0x140D86B70 };
	WEAK symbol<void(DB_AsyncIWFileLoad* loader, std::uint8_t* out, std::uint64_t size)> DB_AsyncIWFileLoad_ReadDataAuthCmp{ 0x140D87470 };
	WEAK symbol<void(DB_AsyncIWFileLoad::ReadBuffer* read_buffer, DB_AsyncIWFileLoad* loader, DB_ReadStream* stream)> DB_AsyncIWFileLoad_SetupDecompressor{ 0x140D876D0 };
	WEAK symbol<int(DB_DecompressState* state, const void* src, void* dst, std::uint32_t src_size, std::uint32_t dst_size)> DB_Block_DecompressOodle{ 0x140D89940 };
	WEAK symbol<int(DB_DecompressState* state, const void* src, void* dst, std::uint32_t src_size, std::uint32_t dst_size)> DB_Block_DecompressLZ4{ 0x140D89860 };
	WEAK symbol<int(DB_DecompressState* state, const void* src, void* dst, std::uint32_t src_size, std::uint32_t dst_size)> DB_Block_DecompressStored{ 0x140D89920 };
	WEAK symbol<int(const void* src, void* dst, int dst_size)> LZ4_decompress_fast{ 0x141F8B5F0 };
	WEAK symbol<const char*(std::uint32_t xpak_index)> XPak_GetName{ 0x14159ED70 };
	WEAK symbol<void()> Stream_DummyReadCallback{ 0x1413AD630 };
	WEAK symbol<dvar_t*> stream_fileBuffers{ 0x14E2F9130 };
	WEAK symbol<dvar_t*> stream_inflightImagesKB{ 0x14E2F9140 };
	WEAK symbol<dvar_t*> stream_inflightMeshesKB{ 0x14E2F9148 };
	WEAK symbol<dvar_t*> stream_inflightGenericsKB{ 0x14E2F9150 };
	WEAK symbol<dvar_t*> stream_maxPakGapKB{ 0x14E2F9158 };
	WEAK symbol<dvar_t*> stream_primerReads{ 0x14E2F9170 };
	WEAK symbol<dvar_t*> stream_primerReadsLoad{ 0x14E2F9178 };
	using oodle_decompress_fn = std::int64_t(*)(const void* comp_buf, std::int64_t comp_size, void* raw_buf, std::int64_t raw_size, int fuzz_safe, int check_crc, int verbosity, void* dec_buf_base, std::int64_t dec_buf_size, void* fp_callback, void* callback_user_data, void* decoder_memory, std::int64_t decoder_memory_size, int thread_phase);
	WEAK symbol<oodle_decompress_fn> OodleLZ_Decompress_ptr{ 0x142352458 };

	// FS_*
	WEAK symbol<void(int h, const char* fmt, ...)> FS_Printf{ 0x1413DA3D0 };
	WEAK symbol<uintptr_t(const char* qPath, const char** buffer)> FS_ReadFile{ 0x1413DA530 };

	// SEH_*
	WEAK symbol<const char* (const char* reference)> SEH_StringEd_GetString{ 0x1413CC2A0 };
	WEAK symbol<char* ()> SEH_GetCurrentLanguageName{ 0x1413CB520 };
	WEAK symbol<char* (int code)> SEH_GetLanguageName{ 0x1413CB630 };
	WEAK symbol<const char* ()> SEH_GetCurrentLanguageCode{ 0x1413CB490 };
	WEAK symbol<const char* ()> SEH_GetCurrentTerritoryCode{ 0x1412DE430 };

	// R_*
	WEAK symbol<void()> R_SyncRenderThread{ 0x141968360 };
	WEAK symbol<void()> R_InitOnce{ 0x1419413D0 };
	WEAK symbol<void(const char* name)> R_LoadWorld{ 0x1418D8FB0 };
	WEAK symbol<void(GfxWorld* world)> R_UnloadWorld{ 0x1418D93D0 };
	WEAK symbol<void()> R_LoadGraphicsAssets{ 0x141941A50 };
	WEAK symbol<void()> R_RegisterCmds{ 0x1418E3D70 };
	WEAK symbol<void()> R_RegisterDvars{ 0x14192A130 };
	WEAK symbol<void(int, int)> R_Shutdown{ 0x141943A80 };
	WEAK symbol<GfxFont* (const char* font, int size)> R_RegisterFont{ 0x1419329B0 };
	WEAK symbol<int(const char* text, int maxChars, GfxFont* font)> R_TextWidth{ 0x141932DA0 };
	WEAK symbol<int(GfxFont* font)> R_GetFontHeight{ 0x141932C30 };
	WEAK symbol<FontGlowStyle* (int style)> R_Font_GetLegacyFontStyle{ 0x141931B60 };
	WEAK symbol<void(float x, float y, float width, float height, float s0, float t0, float s1, float t1,
		float* color, Material* material)> R_AddCmdDrawStretchPic{ 0x141964CD0 };
	WEAK symbol<void(const char* text, int maxChars, GfxFont* font, int fontHeight, float x, float y, float xScale, float yScale, float rotation, const vec4_t* color)> R_AddCmdDrawText_IW8{ 0x141965330 };
	WEAK symbol<void(const char* textPool, int poolSize, int firstChar, int charCount, GfxFont* font, float x, float y, float xScale, float yScale, const float* color, int style)> R_AddCmdDrawConsoleText{ 0x1419649F0 };
	WEAK symbol<void(const char* text, int maxChars, GfxFont* font, Material* fontMaterial, const int fontHeight, float x, float y,
		float xScale, float yScale, char tracking, float rotation, const float* color, int cursorPos, char cursor,
		FontGlowStyle* glowStyle, bool usePost, int allowGPadColor, int allowGPadAnySize, Material* iconsMaterial,
		bool requireUniqueCmd)> AddBaseDrawTextCmd{ 0x141963D80 };
#define R_AddCmdDrawText(TXT, MC, F, X, Y, XS, YS, R, C, S) \
	AddBaseDrawTextCmd(TXT, MC, F, 0, game::R_GetFontHeight(F), X, Y, XS, YS, 0, R, C, -1, 0, game::R_Font_GetLegacyFontStyle(S), 0, 0, 0, 0, 0)
#define R_AddCmdDrawTextWithCursor(TXT, MC, F, UNK, X, Y, XS, YS, R, C, S, CP, CC) \
	AddBaseDrawTextCmd(TXT, MC, F, 0, game::R_GetFontHeight(F), X, Y, XS, YS, 0, R, C, CP, CC, game::R_Font_GetLegacyFontStyle(S), 0, 0, 0, 0, 0)

	// GamerProfile_*
	WEAK symbol<void(unsigned int controllerIndex, const char* settingName, float settingValue)> GamerProfile_SetDataByName{ 0x1415D8BD0 };
	WEAK symbol<GamerProfileData*(GamerProfileData* result, unsigned int controllerIndex, const char* settingName)> GamerProfile_GetDataByName{ 0x1415D6D00 };

	// NET_*
	WEAK symbol<void(netadr_t*, sockaddr*)> NetadrToSockadr{ 0x1413E1350 };
	WEAK symbol<void(netsrc_t a1, netadr_t* a2, const char* a3)> NET_OutOfBandPrint{ 0x1412BB450 };
	WEAK symbol<bool(const unsigned char* data, int* size)> Sys_VerifyPacketChecksum{ 0x1413E1920 };
	WEAK symbol<int(netsrc_t sock, int length, const void* data, const netadr_t* to, const unsigned int flags, NetPingInfo* info)> Sys_SendPacket{ 0x1413E16C0 };
	WEAK symbol<int(netsrc_t sock, int length, const void* data, const netadr_t* to, const unsigned int flags, NetPingInfo* info)> NET_SendPacket{ 0x1412BB490 };
	WEAK symbol<const char*(netadr_t a)> NET_AdrToString{ 0x1412BAEF0 };
	WEAK symbol<int(netadr_t a, netadr_t b)> NET_CompareAdr{ 0x1412BAFF0 };

	// SND_*
	WEAK symbol<void(int)> SND_StopSounds{ 0x141B82D00 };
	WEAK symbol<void()> Voice_Init{ 0x141BD01E0 };
	WEAK symbol<void(const char*)> SND_SetMusicState{ 0x141B80360 };

	// LUA_*
	WEAK symbol<bool(uintptr_t, int)> lua_isstring{ 0x142083A30 };
	WEAK symbol<const char*(uintptr_t, int, size_t*)> lua_tolstring{ 0x142084950 };
	WEAK symbol<void(uintptr_t, int, const char*)> lua_getfield{ 0x1420836E0 };
	WEAK symbol<void(uintptr_t, int)> lua_remove{ 0x142084420 };
	WEAK symbol<void(uintptr_t, int, const char*)> lua_setfield{ 0x142084510 };
	WEAK symbol<void(uintptr_t, int)> lua_settop{ 0x142084790 };
	WEAK symbol<int(uintptr_t)> lua_gettop{ 0x1420838B0 };
	WEAK symbol<int(uintptr_t, const char* buffer, size_t size, const char* name)> luaL_loadbuffer{ 0x14208A180 };
	WEAK symbol<void(uintptr_t, const char*)> lua_pushstring{ 0x142084120 };
	WEAK symbol<void(uintptr_t, __int64)> lua_pushinteger{ 0x142083FE0 };
	WEAK symbol<void(uintptr_t, int(*)(uintptr_t), int)> lua_pushcclosure{ 0x142083EB0 };
	WEAK symbol<int(uintptr_t, int, int)> LuaShared_PCall{ 0x1419B7570 };

	// LUASHARED_*
	WEAK symbol<void(const char* key, bool value, uintptr_t luaVM)> LuaShared_SetTableBool{ 0x1419B7700 };
	WEAK symbol<void(const char* key, std::int64_t value, uintptr_t luaVM)> LuaShared_SetTableInt{ 0x1419B7700 };
	WEAK symbol<void(const char* key, const char* value, uintptr_t luaVM)> LuaShared_SetTableString{ 0x1419B7840 };

	// LUI_*
	WEAK symbol<void()> LUI_CoD_Shutdown{ 0x1419D6B40 };
	WEAK symbol<void(uintptr_t lua_State)> LUI_EndTable{ 0x1419BDAC0 };
	WEAK symbol<void(int localClientNum)> LUI_CoD_CLoseAll{ 0x1419CF1D0 };
	WEAK symbol<void(const char*, uintptr_t)> LUI_BeginTable{ 0x1419BCF00 };
	WEAK symbol<void(bool frontend, bool errorRecovery)> LUI_CoD_Init{ 0x1419D1E70 };
	WEAK symbol<bool()> LUI_LoadLUIInitFile{ 0x1419BEEA0 };
	WEAK symbol<int(uintptr_t lua_State)> LUI_CoD_LuaCall_RefreshServerList{ 0x1419E1490 };
	WEAK symbol<int(uintptr_t lua_State)> LUI_CoD_LuaCall_CreateServersDataModels{ 0x1419E17F0 };
	WEAK symbol<int(uintptr_t lua_State)> LUI_CoD_LuaCall_JoinServer{ 0x1419E19D0 };
	WEAK symbol<unsigned short()> LUI_Model_GetGlobalModel{ 0x141B0D520 };
	WEAK symbol<unsigned short(unsigned short parentNodeIndex, const char* path)> LUI_Model_CreateModelFromPath{ 0x141B0D390 };
	WEAK symbol<void(unsigned short nodeIndex, int value)> LUI_Model_SetInt{ 0x141B0E150 };
	WEAK symbol<void(unsigned short nodeIndex, const char* value)> LUI_Model_SetString{ 0x141B0E280 };
	WEAK symbol<const char*(const char* mapName)> UI_GetMapDisplayName{ 0x141B9D370 };
	WEAK symbol<const char*(const char* gameType)> UI_GetGameTypeDisplayName{ 0x141B9D2B0 };
	WEAK symbol<void(int localClientNum, const char* menuName, int immediate)> LUI_CloseMenu{ 0x141B9BD50 };
	WEAK symbol<void(int localClientNum, const char* menuName, int isPopup, int isModal, int isExclusive)> LUI_OpenMenu{ 0x141B9BDB0 };
	WEAK symbol<void(const char* key, bool value, uintptr_t luaVM)> LUI_SetTableBool{ 0x1419CE460 };
	WEAK symbol<void(const char* key, std::int64_t value, uintptr_t luaVM)> LUI_SetTableInt{ 0x1419CE4F0 };
	WEAK symbol<void(const char* key, const char* value, uintptr_t luaVM)> LUI_SetTableString{ 0x1419CE5A0 };
	WEAK symbol<int(int localClientNum, const char* menuName)> LUI_IsMenuOpenAndVisible{ 0x1419D9F20 };

	// LIVE_*
	WEAK symbol<bool()> Live_IsInSystemlinkLobby{ 0x141528420 };
	WEAK symbol<unsigned int(int controllerIndex)> Live_SyncOnlineDataFlags{ 0x141597410 };

	// LIVESTORAGE_*
	WEAK symbol<int(int)> LiveStorage_GetActiveStatsSource{ 0x1412A1EB0 };
	WEAK symbol<bool(int controllerIndex, StatsSource statsSource)> LiveStorage_AreStatsFetched{ 0x1412A07B0 };
	WEAK symbol<bool(const int controllerIndex, int statsGroup, int statsSource, DDLContext* context, uintptr_t a5, void* userData)> LiveStorage_CreateDDLContext{ 0x1412A13C0 };

	// MISC
	WEAK symbol<unsigned int*()> GetRandSeed{ 0x1413DD630 };
	WEAK symbol<int(const char* a1)> strlen_noncrt{ 0x141298F50 };
	WEAK symbol<Material* (const char* material)> Material_RegisterHandle{ 0x14194C6A0 };
	WEAK symbol<unsigned int(void* dst, const void* src, unsigned int length)> memcpy_noncrt{ 0x141298F20 };
	WEAK symbol<HANDLE(Sys_Folder folder, const char* base_filename, unsigned int flags)> Sys_CreateFile{ 0x1413F4A30 };
	WEAK symbol<HANDLE(const char* path, unsigned int flags)> Sys_OpenFileReliable{ 0x1413F4D50 };
	WEAK symbol<bool(void* self, Sys_Folder folder, const char* base_filename)> TactVFS_FileExists{ 0x140D8A850 };
	WEAK symbol<int()> GetProtocolVersion{ 0x1413E35D0 };

	WEAK symbol<void(char* s, const char* key, const char* value)> Info_SetValueForKey{ 0x1413F2440 };
	WEAK symbol<const char* (const char* val, const char* key)> Info_ValueForKey{ 0x1413F2A10 };
	WEAK symbol<float()> BG_GetGravity{ 0x140CF19F0 };
	WEAK symbol<PartyData*()> Lobby_GetPartyData{ 0x141187EE0 };
	WEAK symbol<PartyData*()> SV_MainMP_GetServerLobby{ 0x14137D670 };
	WEAK symbol<void()> SV_MainMP_MatchEnd{ 0x14137D720 };
	WEAK symbol<int(int clientNum)> SV_ClientMP_GetClientPing{ 0x141370C40 };
	WEAK symbol<const char*(int entNum)> SV_GameMP_GetGuid{ 0x14132E750 };
	WEAK symbol<int(int clientNum)> G_MainMP_GetClientScore{ 0x14121D720 };
	WEAK symbol<const char*(const NetConnection* connection)> NetConnection_GetString{ 0x1410D7AA0 };
	WEAK symbol<netadr_t*(const NetConnection* connection, netadr_t* result)> NetConnection_GetNetadr{ 0x1410D7950 };
	WEAK symbol<void(const netadr_t* addr, unsigned int clientNum)> SvClientMP_AddClientAtAddress{ 0x14136D550 };
	WEAK symbol<void()> SV_MainMP_KillLocalServer{ 0x14137D6F0 };
	WEAK symbol<void(PartyData* party, int localClientNum, int controllerIndex)> PartyHost_AddLocalPlayer{ 0x1411977A0 };
	WEAK symbol<bool(const PartyData* party)> Party_IsServerDedicated{ 0x14118EC70 };
	WEAK symbol<bool(const SessionData* session)> Session_IsValid{ 0x141392010 };
	WEAK symbol<void(int localClientNum, XSESSION_INFO* session, const char* mapname, const char* gametype)> CL_MainMP_ConnectAndPreloadMap{ 0x1415E7290 };
	WEAK symbol<void()> Cbuf_AddServerText_f{ 0x141295ED0 };
	WEAK symbol<void(int localClientNum, const char* string)> CL_ForwardCommandToServer{ 0x1415C3010 };
	WEAK symbol<const char* (int keynum)> Key_KeynumToString{ 0x1410C9490 };
	WEAK symbol<void(gentity_s* ent, SayModes mode, int arg0)> G_CmdsMP_Say{ 0x14120C570 };
	WEAK symbol<const char* (int start)> ConcatArgs{ 0x14120AC40 };
	WEAK symbol<void(svscmd_type type, const char* cmd)> SV_Game_BroadcastServerCommand{ 0x141377270 };
	WEAK symbol<int(const char* gametype)> get_max_agents{ 0x1413359F0 };
	WEAK symbol<const char* ()> get_documents_folder{ 0x1413F5300 };
	WEAK symbol<void(PartyData* party, bool skipStartCountdown)> PartyHost_RequestStartMatch{ 0x14119CFA0 };
	WEAK symbol<void(PartyData* party, void* client)> PartyHost_StartMatch{ 0x14119E3D0 };
	WEAK symbol<void()> CL_MainMP_StartPrivateMatchHost_f{ 0x1415E4910 };
	WEAK symbol<void()> Com_FrontEndScene_ShutdownAndDisable{ 0x1410C74E0 };
	WEAK symbol<bool()> Com_GameStart_IsActive{ 0x1410C9060 };
	WEAK symbol<const char* (const char* name, char* buffer, int size)> DB_ReadRawFile{ 0x1412C2AE0 };
	WEAK symbol<void()> GScr_ExitLevel{ 0x141262D80 };
	WEAK symbol<void(short* ent)> GScr_AddEntity{ 0x1412578A0 };
	WEAK symbol<scrContext_t* ()> ScriptContext_Server{ 0x1412E0E70 };
	WEAK symbol<unsigned int(scrContext_t* scrContext, const char* filename, unsigned int name)> Scr_GetFunctionHandle{ 0x141317270 };
	WEAK symbol<void(scrContext_t* scrContext)> Scr_EndLoadScripts{ 0x141316FE0 };
	WEAK symbol<unsigned int(scrContext_t* scrContext, int handle, unsigned int paramcount)> Scr_ExecThread{ 0x1413238F0 };
	WEAK symbol<void(scrContext_t* scrContext, unsigned int handle)> Scr_FreeThread{ 0x1413242E0 };
	WEAK symbol<void(scrContext_t* scrContext, const char* value)> Scr_AddString{ 0x141322D90 };
	WEAK symbol<void(scrContext_t* scrContext, int value)> Scr_AddInt{ 0x141322B60 };
	WEAK symbol<void(scrContext_t* scrContext)> GScr_IsUsingMatchRulesData{ 0x141268170 };
	WEAK symbol<void(short* ent, unsigned int stringValue, unsigned int paramcount)> GScr_Notify{ 0x141259B30 };
	WEAK symbol<int(const char*)> SL_GetString{ 0x14131AE30 };
	WEAK symbol<int(uint64_t* xuid, const char* xuidString)> XUID_FromString{ 0x14107E850 };

	// INVENTORY TYPESHIT
	WEAK symbol<const char* (StringTable*, int, int)> StringTable_GetColumnValueForRow{ 0x1413E2B40 };

	/***************************************************************
	 * Variables
	 **************************************************************/

	WEAK symbol<int> ui_num_maps{ 0x14C4FD8B4 };
	WEAK symbol<mapInfo> ui_map_infos{ 0x14C4FD8B8 };

	WEAK symbol<CmdArgs> sv_cmd_args{ 0x14D211CA0 };
	WEAK symbol<CmdArgs> cmd_args{ 0x14D20CBD0 };
	WEAK symbol<cmd_function_s*> cmd_functions{ 0x14D216D98 }; // 0x145D65CC8
	WEAK symbol<cmd_function_s*> sv_cmd_functions{ 0x145D65CC8 };
	WEAK symbol<ScreenPlacement> scrPlaceFull{ 0x14EF2DF10 };
	WEAK symbol<ScreenPlacementMode> activeScreenPlacementMode{ 0x14EF2DE9C };
	WEAK symbol<ScreenPlacement> scrPlaceViewDisplay{ 0x14EF2DEA0 };
	WEAK symbol<int> com_num_console_lines{ 0x14D44EB94 };
	WEAK symbol<char*> com_console_lines{ 0x14D44EBA0 };

	WEAK symbol<bool> g_quitRequested{ 0x14E5C0944 };
	WEAK symbol<int> cls_rendererStarted{ 0x14EEB0B24 };

	WEAK symbol<int> keyCatchers{ 0x14EEF1284 };//0x14EEF1288
	WEAK symbol<PlayerKeyState> playerKeys{ 0x14EEAEFC0 }; //0x14EEAF0DC

	WEAK symbol<int> dvarCount{ 0x14E3712D0 };
	WEAK symbol<dvar_t*> dvarPool{ 0x14E371310 };

	WEAK symbol<gentity_s*> g_entities{ 0x14BC20F00 };

	WEAK symbol<SvClient*> ms_clients{ 0x14E17F690 };
	WEAK symbol<unsigned int> TlsIndex{ 0x152EC2E10 };
	WEAK symbol<int(int localClientNum, InputContext inputContext, Bind action, int slot, int key, CL_KeyBind* unboundActions)> CL_Keys_BindKey{ 0x1415BD0A0 };
	WEAK symbol<void(int localClientNum, int andMask)> CL_Keys_RemoveCatcher{ 0x1415C1070 };
	WEAK symbol<CL_KeyBindings> cl_keyBindings{ 0x14EEA61F0 };

	WEAK symbol<WeaponDef*> bg_weaponDefs{ 0x14C6ED9A0 };

	WEAK symbol<unsigned int> svs_numclients{ 0x14E17FCD0 };
	WEAK symbol<SOCKET> ip_socket{ 0x144617FC0 };
	WEAK symbol<int> sv_serverId_value{ 0x14E17FDC8 };
	WEAK symbol<SvClientMP*> svs_clients{ 0x14E17F690 };

	WEAK symbol<char> com_buildVersion{ 0x1445ACE80 };
	WEAK symbol<clientUIActive_t> clientUIActives{ 0x14EEF1280 };
	WEAK symbol<ClActiveClientMP*> ms_activeClients{ 0x14EE854F8 };

	WEAK symbol<int> BattleNet_SignInState{ 0x14E5C0730 };

	WEAK symbol<BNetAuthState_s> BattleNet_AuthState{ 0x14E5C0730 };
	WEAK symbol<BNetAuthState_s> BattleNet_AuthState2{ 0x141660280 };

	WEAK symbol<SOCKET> query_socket{ 0x144617FC0 };

	WEAK symbol<searchpath_s> fs_searchpaths{ 0x14E36AB00 };

	WEAK symbol<int> sv_map_restart{ 0x14E192E72 };
	WEAK symbol<int> sv_loadScripts{ 0x14E192E73 };
	WEAK symbol<int> sv_migrate{ 0x14E192E76 };

	WEAK symbol<uintptr_t> luaVM{ 0x151868880 };

	WEAK symbol<ComCodeTimeScale> com_codeTimeScale{0x14D386B20};

	WEAK symbol<int> LUIMethod_LUIGlobalPackage_list{ 0x151895910 }; // wrong typedef

	WEAK symbol<GamerProfileDataField> PROFILE_DATA_FIELDS{ 0x14461C620 };

	namespace hks
	{
		WEAK symbol<void(uintptr_t L, int narray, int nrec)> lua_createtable{ 0x1420833B0 };
		WEAK symbol<void(hks::lua_State* L, int idx, const char* k)> lua_getfield{ 0x0 };
		WEAK symbol<void(uintptr_t L, int b)> lua_pushboolean{ 0x142083E80 };
		WEAK symbol<void(uintptr_t L)> lua_pushnil{ 0x1420840E0 };
		WEAK symbol<void(hks::lua_State* L, int idx)> lua_remove{ 0x0 };
		WEAK symbol<bool(hks::lua_State* L, int idx)> lua_toboolean{ 0x0 };
		WEAK symbol<std::int64_t(uintptr_t L, int idx)> lua_tointeger32{ 0x1419B78C0 };
		WEAK symbol<std::int64_t(uintptr_t L, int idx)> lua_tointeger{ 0x1420848F0 };
		WEAK symbol<const char* (uintptr_t L, int idx, std::size_t* len)> lua_tolstring{ 0x142084950 };
		WEAK symbol<float(hks::lua_State* L, int idx)> lua_tonumber32{ 0x0 };
		WEAK symbol<void(hks::lua_State* L, const char* libname, const hks::luaL_Reg* l, std::uint32_t nup)> luaL_openlib{ 0x0 };

		WEAK symbol<void(uintptr_t L, int idx)> lua_settable{ 0x142084720 };
		WEAK symbol<void(uintptr_t L, long double n)> lua_pushnumber{ 0x142084100 };
	}

	WEAK symbol<void*()> DWServicesAccess_GetInstance{ 0x140F6B490 };
	WEAK symbol<void*(void*, const int controllerIndex)> DWServicesAccess_GetLogin{ 0x140F6B4A0 };
	WEAK symbol<bool(void*)> DWLogin_succeeded{ 0x140F77B30 };
	WEAK symbol<__int64(void*)> DWLogin_getResult{ 0x140F71CD0 }; // check function typedef
	WEAK symbol<bdAuthTicket*(__int64)> bdLoginResult_getAuthTicket{ 0x1420F8AE0 }; // check inside typedef
	WEAK symbol<bool(void*)> DWLogin_isPending{ 0x140F736F0 };

	// BDLOGIN

	WEAK symbol<void*(void* a1, int Val, size_t Size)> memset{ 0x1421F6CC0 };
	WEAK symbol<void*(void* a1, const void* Src, size_t Size)> memmove{ 0x1421F64A0 };

	WEAK symbol<void(void* _this, char* buffer, unsigned int bufferSize)> bdJSONSerializer_bdJSONSerializer{ 0x1420E5D70 };
	WEAK symbol<void(void* _this)> bdJSONSerializer__bdJSONSerializer{ 0x1420E5DB0 };
	WEAK symbol<bool(void* _this)> bdJSONSerializer_writeBeginObject{ 0x1420E61F0 };
	WEAK symbol<bool(void* _this)> bdJSONSerializer_writeEndObject{ 0x1420E6430 };
	WEAK symbol<bool(void* _this)> bdJSONSerializer_validate{ 0x1420E5DF0 };
	WEAK symbol<bool(void* _this, const char* key, const unsigned __int64 value, bool asString)> bdJSONSerializer_writeUInt64{ 0x1420E6E40 };
	WEAK symbol<bool(void* _this, const char* key, const char* value)> bdJSONSerializer_writeString{ 0x1420E6A80 };
	WEAK symbol<bool(void* _this, const char* key, const bool value)> bdJSONSerializer_writeBoolean{ 0x1420E62C0 };

	// BDMEMORY
	WEAK symbol<void(void* p)> bdMemory_deallocate{ 0x1420EBA60 };
	WEAK symbol<void*(const unsigned __int64 size)> bdMemory_allocate{ 0x1420EBA30 };

	WEAK symbol<int(char* buf, const unsigned __int64 maxlen, const char* format, ...)> bdSnprintf{ 0x140F6D700 };

	WEAK symbol<void(std::size_t bytes)> DB_LoadTimes_OnFileRead{ 0x140D8CEC0 };
	WEAK symbol<void(std::size_t bytes)> LoadBar_ReadResident{ 0x1410E75A0 };
	WEAK symbol<void(void* ptr, std::size_t size)> DB_ReadXFile{ 0x1411A85D0 };
	WEAK symbol<int(void* zone_mem, void* asset_list, const char* zone_name, bool resuming)> Load_ArchiveData{ 0x1411B27E0 };

	WEAK symbol<DWORD> threadIds{ 0x14D57F420 };
}
