@echo off
cd /d "%~dp0"

set CFG=server.cfg
set PORT=27016
rem Folder name in mods\, for example MOD=my_mod. Empty: no mod.
set MOD=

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

set MOD_ARGS=
if defined MOD set MOD_ARGS=+set fs_game "mods/%MOD%"

start "IW8-Mod Dedicated Server" iw8-mod.exe -dedicated -nointro +set net_port %PORT% %MOD_ARGS% +exec %CFG% +map_rotate
