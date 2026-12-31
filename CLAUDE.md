# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

Portable SDL2 port of Command & Conquer: Tiberian Dawn (`tdsdl`) and Red Alert (`rasdl`), built from EA's 1995–97 source release. `README.md` describes this fork; `README-EA.md` is the original README, and its Watcom/TASM build instructions do not apply here.

## Commands

```sh
cmake -Bbuild -DCMAKE_BUILD_TYPE=Debug      # needs SDL2, SDL2_mixer, SDL2_net; default build type is RelWithDebInfo
cmake --build build -j                      # -> build/RA/rasdl, build/TD/tdsdl
cmake --build build --target rasdl          # one game only (or tdsdl)

# sanitizers
cmake -Bbuild.asan -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined"
# 320x200 build (RESFACTOR 1)
cmake -Bbuild.lores -DLORES=ON
# headless build without SDL, see "Null backend"
cmake -Bbuild.null -DHAL_BACKEND=null
# SDL3 backend; scripts/build-sdl3.sh host <dir with SDL, SDL_net, SDL_mixer> builds the libraries
cmake -Bbuild.sdl3 -DHAL_BACKEND=sdl3 -DCMAKE_PREFIX_PATH=$PWD/build.sdl3-host
# big-endian MIPS for qemu-mips-static, see "Portability"
cmake -Bbuild.mips -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/mips-linux-gnu.cmake -DHAL_BACKEND=null
# IRIX: the comment at the top of cmake/toolchains/irix-n32.cmake has the commands

# stops if something draws without reporting it, see "Display"
cmake -Bbuild.check -DHAL_BACKEND=null -DCMAKE_CXX_FLAGS=-DCHECK_DRAWN

ctest --test-dir build --output-on-failure  # unit tests; they need no game data and no display
ctest --test-dir build -R sdllib            # one of hal, sdllib, tech, tdini
```

- `/build` and `/build.*` are gitignored; use those names for build trees.
- `tests/` covers the HAL, the code that replaced assembly in `SDLLIB`, RA's `tech` library and the INI reader of TD. The expected values come from the original assembly or tables, not from the C++ code. There is no linter. CI builds Linux (gcc, clang), macOS and Windows (MSVC) and runs the tests, also headless with AddressSanitizer. The build prints many warnings from the old code.
- Keep the compiler flags of the top `CMakeLists.txt`: the old code relies on signed `char`, wrapping integers, aliasing, and on `operator new`/`delete` leaving `IsActive` in the memory (`-fno-lifetime-dse`).
- Source files are listed explicitly in each `CMakeLists.txt`; a new file must be added there. `RA/` contains about 40 `.cpp` files that are not built (`winstub.cpp`, `keyframe.cpp`, `rand.cpp`, …), so check the list before editing or trusting a file.

## Running

The game data (`.MIX` files) is not in the repository. Without it both games show a message and exit with code 1.

- At startup the game does `chdir` to the directory of the executable. Data is looked up there, and `REDALERT.INI` / `CONQUER.INI` and the saves are written there.
- RA needs `REDALERT.MIX` plus `MAIN.MIX`, or Steam's `MAIN1.MIX`–`MAIN4.MIX`, and for the expansions `EXPAND.MIX`, `EXPAND2.MIX` and `HIRES1.MIX`. `Is_Counterstrike_Installed()` and `Is_Aftermath_Installed()` look for these files; release 0.1 did not and crashes without them. TD needs `CCLOCAL.MIX`, `UPDATE.MIX`, `UPDATEC.MIX`, `CONQUER.MIX`, … of the Windows version. `scripts/td-disc-data.py` collects them from the discs that EA released as freeware. The files of the DOS version (`LOCAL.MIX`, …) work only with a `LORES` build. `/data` is gitignored; game data must not be committed.
- `-CD<path>[;<path>]` adds search paths. File names are matched without regard to case (`hal_file_resolve`), as the code asks for upper case names.
- `-SEED<n>` fixes the random seed, also for skirmish games and for the host of a network game. Use it for every run that is compared with another one.
- `-SCALE<n>` (2, 4, 8, 16) enlarges the window by whole pixels, limited to what fits on the display. Only the SDL backend scales (picture and mouse pointer); the game always draws and gets mouse positions in 640x400. The offscreen driver has a 1024x768 display, so test this with Xvfb and a window manager.
- `SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy` runs the SDL build with the real graphics driver but without a window.
- The `sdl3` backend reads `HAL_VIDEO=renderer|surface|gl` (on IRIX it measures `surface` and `gl` and takes the faster one; `surface` is the default on 8-bit displays), `HAL_CURSOR=system|game` (who draws the mouse pointer) and `HAL_FULLSCREEN=1` (whole screen, picture enlarged by whole pixels) or `HAL_FULLSCREEN=<w>x<h>` (in that resolution). If `-SCALE2` does not fit, the `surface` and `gl` ways use 1.5x.

### Bench backend

`HAL_BACKEND=bench` has the video of `sdl3` with the clock, input and (missing) sound of `null`: the same frames everywhere, as fast as the machine can. It reads the same `HAL_SCRIPT` with the additional commands `draw 0|1` (display off or on), `mark <name>` (print the time since the last mark) and `sh <command>`. The target `display_bench` measures the display alone. [doc/o2-performance.md](doc/o2-performance.md) has the results for an SGI O2; measure there before and after a change of the drawing code.

### Null backend

A build with `HAL_BACKEND=null` plays without display and sound on a virtual clock, about 1000 times faster than real time. Use it for regression tests, sanitizer runs and profiling. Environment variables:

- `HAL_SCRIPT=<file>`: input. Lines are `<ms> <command>`: `move|click|rclick|down|up <x> <y>`, `key <USB HID code>`, `shot <file.bmp>`, `quit` (close the window), `exit`. The script must end with `exit`, or the game runs forever.
- `HAL_LOAD=<file>`: writes the CPU time of every 1/15 s.
- `HAL_SPEED=<n>`: ties the clock to real time, n times faster. Needed when several processes play together.
- `HAL_NET=<group>.<n>`: network over the loopback interface; processes with the same group and different n (1-8) see each other. `HAL_NET_LOSS=<percent>` drops packets.

Without `-SEED<n>` the random seed is the time in seconds, so two runs differ. `tests/profile` and [doc/profiling.md](doc/profiling.md) describe the profiler and the known hot spots.

## Preprocessor macros

- `WIN32` is defined on **every** platform. It means "the Windows 95 variant of the code, not the DOS one".
- `_WIN32` means real Windows. Use it for Win32 API calls.
- `PORTABLE` marks this port. `#ifndef PORTABLE` hides the original DirectX/DOS code.
- `TD` is defined only for `tdsdl` sources, for headers shared with RA.
- SDL is included only in `hal/sdl2`, `hal/sdl3` and `hal/bench` (CI checks it). `hal` is compiled with `-UWIN32`, because the SDL headers would otherwise pull in Windows headers.
- `RA/defines.h` and `TD/defines.h` hold the feature switches (`FIXIT_*`, `CHEAT_KEYS`, `SCENARIO_EDITOR`, `RESFACTOR`). Multiply UI coordinates by `RESFACTOR`, so that both resolutions work.

## Architecture

**Libraries**
- `hal/` is the hardware abstraction layer, a C API in `hal/include/hal/*.h`: video (8-bit frame buffer and palette), input events, time, audio (voices for effects, streams for music and movies), UDP, files. The backend is chosen at link time: `sdl2` (SDL2, SDL2_mixer, SDL2_net; the default), `sdl3` (SDL3, SDL3_mixer, SDL3_net; the one for IRIX), `null` or `bench`. `hal/common` has what several backends share. `hal/posix` and `hal/win32` hold the file functions. All platform work belongs here. A change of one SDL backend usually belongs into the other one too.
- `SDLLIB/` replaces Westwood's `WIN32LIB` behind the same API, on top of the HAL: drawing, shapes, fonts, WSA animations, audio, keyboard/mouse, timer. It has no platform code and no SDL.
- `port/` has the missing MSVC/Watcom string functions (`stricmp`, `_splitpath`, …).
- `WINVQ/VQA32` is the VQA movie player.
- `WIN32LIB/`, `WWFLAT32/`, `VQ/`, `IPX/`, `LAUNCH/`, `LAUNCHER/`, `TOOLS/` and all `.asm` files are not built. They are the reference for what the original did when a C++ replacement misbehaves.
- Assembly was rewritten in C++ next to the original: `RA/winasm.cpp`, `RA/2keyfbuf.cpp`, `RA/lcwuncmp.cpp`, `TD/support.cpp`, `WINVQ/VQA32/unvqbuff.cpp`, `SDLLIB/drawbuff.cpp`.

**RA and TD are two separate forks of one engine**, with the same file and class names but diverged contents. A fix in one usually has to be ported by hand to the other. TD also compiles a few files straight from `../RA` and has `RA/` on its include path, so a header missing in `TD/` silently resolves to RA's version. In RA the generic code (pipes/straws, compression, crypto, INI, MIX files) is the `tech` library; TD has its own older versions.

**Game sources include `function.h`**, which pulls in all other headers in a required order. Its header comment draws the class hierarchies. The two main ones:
- Game objects: `AbstractClass` → `ObjectClass` → `MissionClass` → `RadioClass` → `TechnoClass` → `FootClass` (units, infantry, aircraft, vessels) or `BuildingClass`. Each has a matching `*TypeClass` with the static properties, defined in `*data.cpp` (`udata` units, `idata` infantry, `bdata` buildings, `aadata` aircraft, `bbdata` bullets, `vdata` vessels, …). TD hard-codes the values there; RA then overrides them from `RULES.INI` (`Rule.Process`).
- Map and UI: a single global `Map` of type `MouseClass`, at the end of the chain `GScreenClass` → `MapClass` → `DisplayClass` → `RadarClass` → `PowerClass` → `SidebarClass` → … → `MouseClass`. Each level adds one part of the screen.

**Control flow**: `main` (`startup.cpp`) → `Main_Game` (`conquer.cpp`) → `Init_Game`, then `Select_Game` (menus, `init.cpp`) and `Main_Loop` in turn. One `Main_Loop` pass is one game frame: `Map.Input`, `Map.Render`, `Logic.AI()` (all objects), `Queue_AI()` (player commands).

**Multiplayer is lockstep.** Player actions must not change the game state directly; they become an `EventClass` in `OutList` and run from `DoList` on the same frame on all machines (`queue.cpp`, `event.cpp`), which compare a CRC of the state. Game logic must therefore use the synchronised generator (`Random_Pick`, in RA also `Percent_Chance`); anything visual or local uses the `Sim_` variants. Types whose size or signedness differs between platforms (`long`, `char`) cause desyncs. IPX calls are carried over UDP (`RA/wspudp.cpp`, `TD/ipxstub.cpp`). TCP and Westwood Chat are compiled out.

**Display**: the game draws 8-bit palettised pixels into `HidPage` and blits them to `SeenBuff`/`VisiblePage`, which is the frame buffer of the HAL (`SDLLIB/display.cpp`). `Video_End_Frame()` presents the frame and also runs the event loop and socket polling (`SDLLIB/netpoll.cpp`). A loop that waits for time or input must call it, `Call_Back()` or the keyboard `Check()` (which runs the event loop), or the window freezes and the Emscripten build hangs.

Only the parts that have changed are copied and displayed, in tiles of 16x16 pixels, so **code that draws must report it**: `Get_Offset()` of a viewport or buffer reports all of it, `Get_Pixels()` nothing, and `Mark_Drawn(x0, y0, x1, y1)` one area. Use the last two in functions that draw often. Do not keep an address from `Get_Offset()` for later frames (the movie player does, and therefore `VQ_Call_Back` reports its buffer). A missing report leaves old pixels in the window for up to a second; a build with `-DCHECK_DRAWN` stops at it.

**Pointers to game objects** can outlive the object: objects live in fixed heaps, `delete this` happens deep inside `AI()`, `Take_Damage()` and `Per_Cell_Process()`. After such a call check `IsActive` before touching members. `As_Unit(target)` and the like return NULL for a dead object.

**Save games** are raw memory images of the objects with pointers converted to indices (`saveload.cpp`, `ioobj.cpp`, `iomap.cpp`). The version number is computed from `sizeof` of the classes, so changing a class, or using a different ABI, invalidates existing saves.

## Portability (big-endian, IRIX)

The second target is SGI IRIX 6.5 (MIPS n32, big-endian) with GCC and the IRIX ports of SDL3, SDL3_net and SDL3_mixer. The state, the faults that were found and what is open are in [doc/hal-port-plan.md](doc/hal-port-plan.md), section "Phases 4 and 5: what was done".

- Both games work on big-endian machines: the same script and seed give the same pictures on x86-64 and on MIPS under qemu (RA also on IRIX). TD was compared this way in 320x200 (`LORES`, DOS data) and in 640x400.
- [doc/irix-port-networking.md](doc/irix-port-networking.md) describes network games between a PC, the iris emulator and an O2 (`scripts/irix-net-hub.py` connects the emulator). Network packets are raw structs with bit fields (`GlobalPacketType`, `EventClass`, `queue.cpp`). On the wire they have the little-endian layout: `RA/netwire.cpp` and `TD/netwire.cpp` convert each datagram on big-endian machines. Add every new packet member, `NET_*` command and event type there. Test with a `build.null` and a `build.mips` process in one `HAL_NET` group; the players need different names (`[MultiPlayer] Handle` in `REDALERT.INI`).
- Check a change of game logic or of a file reader on big-endian too: build `build.mips`, run `qemu-mips-static build.mips/RA/rasdl` with `HAL_SCRIPT` and `-SEED<n>` in a directory with the data, and compare the screenshots with those of `build.null`. Unaligned access stops the program under qemu (bus error), as on a real MIPS.
- Rules for new code:
  - Fields of files and packets get the `le_*` types of `hal/endian.h` (byte arrays, no alignment), or are converted once with `hal_le16()`/`hal_le32()` after reading. `HAL_BIG_ENDIAN` (0 or 1, `hal/platform.h`) selects a layout; do not use `BIG_ENDIAN`.
  - Do not access a part of an integer through a narrower pointer or reference, and do not read bit fields as a whole through a union without a `HAL_BIG_ENDIAN` layout.
  - Do not access 16 or 32-bit values through a cast pointer into a byte buffer: use `hal_get_le16()` and its relatives, or `memcpy`.
  - Draw each synchronised random number in a statement of its own. With two `Random_Pick()` in the arguments of one call the compiler chooses the order, and GCC for MIPS chooses another one than GCC for x86-64.
  - `long` has 64 bits on Linux and 32 bits on IRIX n32 and Windows; use `int32_t`/`uint32_t` where the size matters.
- IRIX: `cmake/toolchains/irix-n32.cmake` and `scripts/build-sdl3.sh irix`. The libraries are static. `scripts/make-release.sh <version>` builds the archive of a release. Use `-DCMAKE_BUILD_TYPE=Release` for playing and measuring; the toolchain file adds the options that were the fastest on an O2. The backend was tried on an O2 (R5000) and in the iris emulator; X programs cannot connect there before a user has logged in on the screen.
- `hal/sdl3/sdl3_x11gl.c` (OpenGL in colour index mode) is built only for IRIX.

## Editing

- About 15 sources (e.g. `RA/language.h`, `RA/conquer.h`, `RA/debug.h`, `RA/gadget.h`, `TD/logic.cpp`, `TD/combuf.cpp`) are not valid UTF-8. Edit them with a byte-safe tool such as `sed` under `LC_ALL=C`, and check `git diff` for unintended changes.
- Commit subjects start with the affected part: `RA: …`, `TD: …`, `RA/TD: …`, `SDLLIB: …`.
