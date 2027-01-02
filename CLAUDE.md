# CLAUDE.md

Guide for agents and humans who work on iw8-mod. Read it before you change code.

## What iw8-mod is

iw8-mod is a client for the replay build of Call of Duty: Modern Warfare (2019), version 1.20. It loads `game_dx12_ship_replay.exe` into its own process at `0x140000000` and patches it in memory. It never changes a game file.

iw8-mod is the only successor of iw7-mod. The structure is nearly 1:1: the same loader, component system, utils and component names. What is new is the set of patches that IW8 needs. So each feature starts with the same question: how does iw7-mod do it?

Three repositories work together. This file expects them as sibling folders.

| Repository | Gives us |
|---|---|
| `../iw7-mod` | The feature: component structure, hooks, behavior, and the IW7 address of each hook |
| `../x64-zt` | The engine facts: disassembly of IW7 and IW8, search tools, zone formats, map ports |
| `../OpenIW8` | The names: engine structs, fields and functions of an IW8 Xbox build |

If a folder is missing, ask the user where it is. Do not search a drive for it.

## Ground rules

1. The asm of the 1.20 exe is the source of truth. Do not guess an address, an offset or a behavior. Prove it. See "Reverse IW8 with x64-zt".
2. Look at the iw7-mod component first. Port its structure, then find the IW8 addresses. Write a new design only if IW8 works in a different way.
3. Write 0 comments, unless the user asks for one. Names and types explain the code. See "Code style".
4. Use engine structs with their engine names, not raw offsets and byte casts.
5. Fix the cause. Do not disable a feature to hide a crash.
6. Do not commit or push, unless the user asks for it in that message. A commit message is one subject line. Do not add an AI co-author or attribution line.
7. Do not close a game that you did not start. Do not start the game or send input to it, unless the user allows it. The user can be in a match.
8. Keep machine paths, user names and keys out of the repository.
9. Report a game feature as working only after a game screenshot, a log line or the user shows it. A build that succeeds is not proof. List what you did not check as "Not verified".

## Build

- `generate.bat` updates the submodules and writes `build/iw8-mod.sln` (Visual Studio 2022). `build.bat` does the same with `--dev-build`.
- Run `generate.bat` again after you add or remove a source file. The project lists files by glob when premake runs.
- Build from PowerShell:

```powershell
$msbuild = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -requires Microsoft.Component.MSBuild -find MSBuild\**\Bin\MSBuild.exe
& $msbuild build\iw8-mod.sln -p:Configuration=Debug -p:Platform=x64 -m:2 -v:minimal -nologo
```

- The result is `build/bin/x64/<Debug|Release>/iw8-mod.exe`.
- The CI builds Debug and Release. Build both before you say that a change is ready for a pull request.
- To install, copy the exe to the game folder, next to `game_dx12_ship_replay.exe`. The copy fails while the game runs. Do not close the game for it: tell the user.
- `generate.bat --copy-to=<folder>` adds that copy as a post-build step.

## Game folder

| Path | Content |
|---|---|
| `iw8-mod/` | Client data. `register_path` adds it to the search paths of the client |
| `iw8-mod/players/` | Config and profile. A second instance on the same PC uses `iw8-mod-2/` |
| `iw8-mod/logs/console_mp.log` | Console log. Read this first after a test |
| `minidumps/iw8-mod-crash-<time>/` | `info.txt` and `crash.dmp` of a crash |
| `usermaps/<map>/` | Custom maps |

`-debug` and `-nointro` are the launch flags that the client reads.

### Custom maps

| File in `usermaps/<map>/` | Purpose |
|---|---|
| `<map>.ff` | The map zone. The client treats the folder as a map only if this file exists |
| `<map>_load.ff` | Load screen image and material |
| `<map>.arena` | Title and game types. Puts the map in the lobby map list |
| `<map>.sabs` | Streamed sound of the map bank |

- x64-zt builds all of these files. Its `AGENTS.md` describes the commands.
- A usermap with the name of a stock map is ignored (`fastfiles::usermap_exists`). Give it a new name.
- On a cold start, the lobby shows "Waiting. Loading level" for 1 to 2 minutes while common zones and shaders load. This is not a hang.

## Source layout

```
src/client/main.cpp             startup: load the exe, check the version, run the components
src/client/loader/              PE loader, component loader, TLS setup
src/client/component/           one file for each feature
src/client/game/symbols.hpp     addresses of game functions and variables, with types
src/client/game/structs.hpp     engine structs
src/client/game/types/          zone asset structs (database.hpp)
src/client/game/engine/         small rebuilt engine functions, in the folder names of the engine source
src/client/game/demonware/      local DemonWare servers and services
src/client/resources/           icon, splash, embedded DemonWare files
src/common/utils/               hook, memory, io, string, concurrency, nt, compression
src/common/exception/           minidump writer
src/tlsdll/                     DLL that holds the TLS block of the game
deps/                           submodules, with one premake file each in deps/premake/
```

### Components

A component is a class in `src/client/component/<name>.cpp` that derives from `component_interface` and ends with `REGISTER_COMPONENT(<name>::component)`.

| Callback | Runs | Use it for |
|---|---|---|
| `post_start` | Before the game exe loads | Checks that can stop the start |
| `post_load` | The exe is mapped, its entry point did not run | Import patches, and hooks that must exist before the first engine code runs, for example dvar registration and zone loads |
| `post_unpack` | At the first `CreateFileA` call of the game | All other hooks and patches |
| `pre_destroy` | At exit | Cleanup |

- `main.cpp` stops if the exe is not the supported build (`game::is_supported_version`). All addresses are for that build only.
- Put a hook in `post_unpack`, unless it is too late there. Use `utils::hook::detour` to wrap a function. Use `utils::hook::call` or `jump` to replace one call site or branch.
- Keep hook functions and state in an anonymous namespace. Name a hook after the engine function: `ui_update_arenas_hook`, `ui_update_arenas_stub`.
- Run engine code on the correct thread with `scheduler::once`, `loop` or `schedule`. The pipelines are `async`, `renderer`, `server`, `main`, `lui` and `overlay`.
- Share data between threads with `utils::concurrency::container`.
- Use `command::add` for a console command, and `localized_strings::override` for a text.
- There is no dedicated server yet. `game::environment::is_dedi()` always returns false.

## Code style

- Tabs, braces on their own line, lowercase snake_case for our names. Engine functions, structs and fields keep their engine names. Match the file that you edit. Most source files are CRLF.
- Write 0 comments. Old files still have some. When you change such a line, replace the comment with a name.
- Give each engine address a typed symbol in `game/symbols.hpp`. A raw address in a component is acceptable only for a patch inside a function. Put such a patch in a function whose name tells what it does.
- Type the symbol with real structs. Do not use `void*` or `uintptr_t` when the struct is known.
- Put structs in `game/structs.hpp`, or in `game/types/database.hpp` for zone assets. Do not declare them in a component.
- Add `assert_offsetof` for each field that code uses, and `assert_sizeof` when the asm proves the size.
- Use `__pad<n>` for a range that nobody has proven. Do not give a field a name from one example.

| Bad | Good |
|---|---|
| `*reinterpret_cast<int*>(party + 0x4BF4C) != 0` | `party->inParty` |
| `utils::hook::invoke<void>(0x14137D720); // SV_MainMP_MatchEnd` | `game::SV_MainMP_MatchEnd();` |
| `utils::hook::jump(0x14136F013, 0x14136F0EA); // accept clients ...` | `accept_clients_outside_party_session();` |

## Reverse IW8 with x64-zt

`../x64-zt/AGENTS.md` is the research manual for this project too. Its zone rules are for the fastfile tool, but its method and its tools apply here without change. Read these sections of it:

| Section of `AGENTS.md` | What it gives iw8-mod |
|---|---|
| "Research with re_reference" | How to search the disassembly, read it and find a function without a name |
| "Working formula" | The loop: control, survey, proof, smallest fix, test. Also the proof levels |
| "Agent playbook", "Theories" | How to remove wrong causes before you write code |
| "Agent playbook", "A game crash" | From a minidump to the faulting field, and live memory reads |
| "Zone format rules" | IW8 blocks and pointers, for work on fastfile hooks |
| "Port a map", "Map events and scripts" | What a usermap holds, when a map loads badly |
| "Known mistakes" | Mistakes that already cost hours |

Differences from `AGENTS.md`: x64-zt accepts a short label comment, and iw8-mod accepts none. x64-zt reads files only, so it has no rules for hooks or threads.

Research notes are in `../x64-zt/docs/`, a local folder that git ignores. Start with `IW8_SUPPORT.md`. Read its headings first, then the newest entries.

### The IW8 dump

- `../x64-zt/re_reference/iw8/ship/` is the dump of the exe that this client loads.
- The dump uses RVAs: `0x14119E3D0` in our code is `119e3d0` in the dump. `asm_slice.py` accepts both forms. IDA labels use the RVA: `sub_119E3D0`.
- The `iw7` dump uses full addresses, the same as the iw7-mod code.
- The `iw8_1.67` dump is a different build. An address from it is wrong here.
- About 94% of the functions in the IW8 dump have no name. Find them through strings, constants, field offsets and IW7.
- Never open `ship_asm.txt` with a file tool. Use `tools/asm_slice.py`, or `rg` with a hit limit.

Run these in `../x64-zt`:

```bash
python tools/asm_slice.py iw8 14119E3D0 -m 120
python tools/asm_slice.py iw8 -a 1410C7959 -m 40
python tools/asm_slice.py iw8 -l 1411B22C0 1411B26CD 140F6785D
python tools/asm_slice.py iw8 -c sub_118D450
python tools/asm_slice.py iw8 -r "\+4BF4Ch\]"
grep -n "RequestStartMatch failed" re_reference/iw8/ship/strings.txt
```

They print a function, the lines around an address, the functions of a call stack, the callers of a function, each use of a field offset, and the address of a string.

### Order of trust

1. The IW8 1.20 asm.
2. Values in the live process or in a crash dump of that build.
3. Stock zone data that x64-zt dumps.
4. IW7 asm and iw7-mod. The logic is often the same. Offsets, sizes and enum values are often not.
5. OpenIW8. It is an Xbox build of a different date. Names and field order are good hints. Offsets are not proof.

Take only names and layouts from OpenIW8. Do not paste function bodies from it.

### Find the IW8 address of an iw7-mod hook

1. Take the address from the iw7-mod component. Example: `arena.cpp` hooks `0x1405AF240`.
2. Print that function in the `iw7` dump. Note its strings, constants, dvars and callees. This one uses `"%s/basemaps.arena"`.
3. Find the same string in the IW8 `strings.txt`, and its label in `names.txt`. The label is `aSBasemapsArena`.
4. Search the label in both dumps:

```bash
python tools/asm_slice.py iw7 -r aSBasemapsArena
python tools/asm_slice.py iw8 -r aSBasemapsArena
```

   The result is `sub_1405AF240` in IW7 and `sub_10C78F0` in IW8.
5. Compare the two functions: arguments, call order, conditions. Only then port the hook. Here IW8 needs one call hook at `0x1410C7959`, not a detour of the function.
6. If the function has no string, start at a caller or a callee that has one, and walk with `-c`.
7. Look for the function in OpenIW8 to get its name and signature. Add it to `symbols.hpp`.

### Add an engine struct

1. Find the struct in `../OpenIW8/workspace/iw8_xb1_08_09_2020.h`. The file is 35 MB. Use `grep -n "PartyData$"` on that one file, then print a line range. A recursive search of the repository is slow.
2. Find PC code that proves each field that you need. A log string next to the access is the best proof. Example: `sub_118D450` tests `+4BF4Ch`, and its caller `sub_1199BD0` prints "RequestStartMatch failed: we are not in a party" when the test fails. So the field is `inParty`.
3. Search other uses of the same offset with `-r`. A size or a type that disagrees means that the name is wrong.
4. Use the neighbors as a check. The OpenIW8 field order must fit between two proven offsets. If it does not fit, the PC build has different fields there. In `PartyData`, the proven offsets leave no room for `m_prevLobbyId`, and `splitscreenData` is not at the OpenIW8 position.
5. Write the struct, pad what is not proven, and add the asserts.

### Zone assets

`../x64-zt/src/games/iw8/structs.hpp` holds IW8 1.20 asset structs that the x64-zt reader checks against thousands of stock zones. Use it for an asset struct before you use OpenIW8. To see real data of an asset, dump it with `zonetool.exe -game iw8`.

### Save what you find

- A proven function or struct goes into `symbols.hpp` or `structs.hpp` with its engine name. That is the documentation.
- The proof and the ruled out theories go into a task file in `../x64-zt/docs/`, not into a code comment.

## Crashes

1. Read `minidumps/<newest>/info.txt`: exception, address, `Fastfile:` line, call stack, registers.
2. Check the `Version:` line. An old build explains many reports.
3. Map each `game_dx12_ship_replay.exe+0x...` frame with `asm_slice.py iw8 -l`. Ignore the `sprintf + 0x...` names in the log. They are only the nearest known symbol.
4. `iw8-mod.exe` frames already have a file and a line.
5. Print the faulting instruction with `-a`. Write which register holds which struct and field. A read from a small address such as `0x540` is a field of a null pointer.
6. While the crash dialog is open, the process is alive. Read its memory with `python tools/livemem.py <pid> read <address> 40`.
7. Write the cause as a chain with a proof for each link. Then make the fix.

A crash in `load_x_file` code with a map zone can be a bad zone, not a client bug. Try a stock map with the same steps.

## Port from iw7-mod

Large parts of iw7-mod that iw8-mod does not have yet: GSC loading and script extensions (`gsc/`, `scripting`), UI scripting, the debug GUI and asset viewers (`gui/`), dump commands, dedicated server, server list, rcon, downloads, map rotation, RenderDoc, Discord and the updater. Compare the two `src/client/component/` folders for the current list.

1. Read the iw7-mod component and the components that it includes.
2. List each address and struct that it uses. Find the IW8 match of each one before you write code.
3. Keep the file name, the namespace and the public functions, so that later changes carry over.
4. Keep the IW7 behavior, unless the IW8 asm shows that the engine changed.
5. Test the feature alone, then with a usermap.

If iw7-mod does not have the feature, tell the user, and ask before you take a design from a different client.

## Before you reply

1. The build succeeded, and it is the exe that is in the game folder. If you could not copy it, say so.
2. `git status --short` lists only files that you meant to change.
3. `git diff HEAD | grep "^+.*//"` shows no new comment. A URL in a string is fine.
4. No debug output, test command or raw offset is left in the change.
5. The report separates what you built, what you saw in the game and what is not verified.
