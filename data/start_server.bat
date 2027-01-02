@echo off
cd /d "%~dp0"

rem ==========================================================================
rem  IW8-Mod dedicated server
rem
rem  Put this file in the game folder, next to iw8-mod.exe.
rem  The server settings are in iw8-mod\server.cfg.
rem ==========================================================================

rem  Configuration file in the iw8-mod folder.
rem  For a second server: copy this file and server.cfg, then change CFG and PORT.
set CFG=server.cfg

rem  Port of the server. Open this UDP port in your router and in your firewall.
set PORT=27016

rem  Folder name in mods\, for example MOD=my_mod. Empty: no mod.
set MOD=

rem ==========================================================================
rem  Do not change the lines below.
rem ==========================================================================

if not exist "iw8-mod.exe" (
	echo iw8-mod.exe not found. Put this file in the game folder, next to iw8-mod.exe.
	pause
	exit /b 1
)

if not exist "iw8-mod\%CFG%" (
	echo iw8-mod\%CFG% not found.
	pause
	exit /b 1
)

if defined MOD if not exist "mods\%MOD%" (
	echo mods\%MOD% not found.
	pause
	exit /b 1
)

set MOD_ARGS=
if defined MOD set MOD_ARGS=+set fs_game "mods/%MOD%"

start "IW8-Mod Dedicated Server" iw8-mod.exe -dedicated -nointro +set net_port %PORT% %MOD_ARGS% +exec %CFG% +map_rotate
