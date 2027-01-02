@echo off
cd /d "%~dp0"

set CFG=server.cfg
set PORT=27016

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

start "IW8-Mod Dedicated Server" iw8-mod.exe -dedicated -nointro +set net_port %PORT% +exec %CFG% +map_rotate
