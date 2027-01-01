# Plan: HAL, SDL / SDL_net / SDL_mixer on Linux and IRIX

Status on 2026-12-31:

| Phase | State |
|---|---|
| 0 foundation, 1 HAL, 2 SDL_mixer, 3 SDL_net | done for RA and TD on Linux (TD with the data of the DOS version, in 320x200). |
| 4 byte order | RA: done, for a single player and for network games, also between little-endian and big-endian machines. TD: the same, with the data of the DOS version. |
| 5 IRIX | Both games run on an O2 (R5000) and in the iris emulator (Indy, R4400), alone and in network games with a PC and with each other. **Open:** an R10000, whole missions of TD. |
| 6 release | open |

The section [Phases 4 and 5: what was done](#phases-4-and-5-what-was-done) has the details and the way to repeat the checks.

Not verified: Windows, macOS and Emscripten builds (CI runs only after a push), and serial and modem games. The section "Where the code stands" describes the tree *before* the port; B1 to B5, F1, F3 to F6, F9 and F10 are fixed, F2 and F7 in part. The measurements are in [profiling.md](profiling.md).

Names: **RA** = Red Alert (`RA/`, `rasdl`). **TD** = Tiberian Dawn, the first Command & Conquer (`TD/`, `tdsdl`).

## Goal

1. All platform access of both games (`rasdl`, `tdsdl`) goes through one hardware abstraction layer (HAL).
2. The first backend runs on Linux with SDL2, SDL2_net and SDL2_mixer.
3. A second OS can be added by writing or adjusting a backend, without touching game code. The concrete target is SGI IRIX 6.5 (MIPS III, n32, big-endian) built with GCC.

Not part of this plan: Westwood Online / WChat, new game features, portable save games between machines.

Changed on 2026-12-30: the IRIX version uses SDL3 (SDL 3.5 from the branch `SDL3-irix` of the SDL fork, and the `irix` branches of the SDL_net and SDL_mixer forks), not SDL2. The HAL therefore has a third backend, `hal/sdl3`. The SDL2 backend stays for the other systems.

## Where the code stands

Checked on 2026-12-28 with the current tree, GCC 14.3 on Linux and the GCC 16.2 IRIX cross toolchain (`SGI_Toolchain`).

**Good news**
- A trial cross-build for IRIX compiles *and links* both games after adding a single include (`<sys/time.h>` for `select()` in `SDLLIB/net_select.cpp`). It has not been run.
- IRIX builds of all three libraries exist: SDL2 2.0.14 and SDL2_net 2.2.0 in `opentyrian-sgi`, SDL2_mixer 2.0.4 (no codecs) in the Doom benchmark of `SGI_Toolchain`.
- SDL is already confined to 8 files in `SDLLIB/`, the two `sdlstub.cpp` and `WINVQ/VQA32/audio.cpp`.

- `rasdl` with the data of the Steam release starts and reaches the "Choose your side" dialog. An ASan/UBSan build found no memory errors on the way there; it reported unaligned reads in `SDLLIB/font.cpp`, `SDLLIB/drawbuff.cpp` and `RA/2keyfram.cpp` (F6, F7).

**What compiles but would be wrong on IRIX**

| # | Finding | Where |
|---|---|---|
| F1 | RA selects its big-endian layouts with `#ifdef BIG_ENDIAN`. The IRIX headers define only `_BIG_ENDIAN`, so the *little-endian* layout is used silently. With `-DBIG_ENDIAN` the code does not compile. | `RA/defines.h:39,517-590`, `RA/fixed.h`, `RA/base64.cpp` |
| F2 | TD has no big-endian layouts at all. | `TD/target.h`, `TD/cell.h`, `TD/defines.h`, `TD/event.h` |
| F3 | Plain `char` is unsigned with the IRIX compiler. The original was built with signed `char` (`/j`, `RA/MAKEFILE:115`). | everywhere |
| F4 | Data files are read straight into structs: MIX, SHP/keyframes, icon sets, fonts, WSA, AUD, PCX, string tables. | `RA/mixfile.cpp`, `TD/mixfile.cpp`, `SDLLIB/{wsa,font,shape,mouse,audio}.cpp`, `RA/2keyfram.cpp`, `TD/keyframe.cpp` |
| F5 | The VQA loader always byte-swaps IFF chunk sizes, which is wrong on big-endian. | `REVERSE_LONG` in `WINVQ/VQA32/loader.cpp` |
| F6 | The rewritten assembly accesses pixels as 16/32-bit words in little-endian order, partly unaligned. MIPS raises a bus error on unaligned access. | `RA/winasm.cpp`, `WINVQ/VQA32/unvqbuff.cpp`, `SDLLIB/drawbuff.cpp` |
| F7 | `-Wcast-align=strict` reports 85 places in RA and 108 in TD. Most are network and queue code. | `connect.cpp`, `ipxgconn.cpp`, `queue.cpp`, `combuf.cpp`, ... |
| F8 | Network packets are raw structs with bitfields. `EventClass` also contains a pointer, so its size differs between 32-bit and 64-bit builds. (Solved for the byte order: `netwire.cpp` of each game.) | `RA/event.h`, `TD/event.h` |
| F9 | `1L << STRUCT_FAKECONST` and `STRUCT_FAKEWEAP` shift by 32 or more. That works with 64-bit `long` on Linux and is undefined on n32 (and Windows). | `RA/defines.h:1471-1472` |
| F10 | TD's `Random()` works on the bytes of a `long`, so on a big-endian machine it produces a different sequence. It is used in game logic (`TD/terrain.cpp`), so a Linux/IRIX network game would desync. | `SDLLIB/misc.cpp` |

**Bugs that exist on Linux too**

| # | Finding | Where |
|---|---|---|
| B1 | `Build_Fading_Table` uses the red gun of the target colour for green and blue, and compares blue with the ideal green. The original assembly (`WIN32LIB/MISC/FADING.ASM`) uses three separate values. | `SDLLIB/misc.cpp`, copied in `TD/support.cpp` |
| B2 | The 60 Hz game timer is `SDL_AddTimer(1000 / 60)`, that is 16 ms or 62.5 Hz. Its counter is also changed from another thread without synchronisation. | `SDLLIB/timer.cpp` |
| B3 | `phonename[21]` is written past the end of the array. | `RA/nulldlg.cpp:6806`, `TD/nulldlg.cpp:6210` |
| B4 | `-CD<path>` never works with a mixed-case path, because the command line is upper-cased first. | `Parse_Command_Line` in both `init.cpp` |
| B5 | TD's `Random()` differs from the original assembly (`WIN32LIB/MISC/RANDOM.ASM`) for exactly half of all states: the carry `c2` is used as 0/0x80 instead of 0/1. | `SDLLIB/misc.cpp` |

## The original assembly

The tree contains 357 `.asm` files (x86, for TASM/MASM). **None of them is built**, and no inline assembly is compiled either. The C++ replacements exist already, so nothing has to be translated for MIPS. The files stay as the reference for the original behaviour; B1 and B5 were found by comparing with them.

| Original | What it does | Replacement |
|---|---|---|
| `RA/2keyfbuf.asm`, `RA/keyfbuff.asm` | Draws unit, building and effect sprites: transparency, shadow, fading, cloak shimmer, clipping | `RA/2keyfbuf.cpp` |
| `RA/winasm.asm` | Enlarges 320x200 pictures to 640x400 with interpolation; modem and port access | `RA/winasm.cpp`; the rest is dropped |
| `RA/2txtprnt.asm`, `RA/txtprnt.asm` | Prints text with a bitmap font | `SDLLIB/drawbuff.cpp`, `SDLLIB/font.cpp` |
| `RA/2support.asm`, `RA/support.asm` | Shadow and light colour tables, `strtrim`, big pixels | `TD/support.cpp` and other game sources |
| `RA/coorda.asm` | Fixed-point multiply and divide | C++ in the games |
| `RA/lcwcomp.asm`, `WIN32LIB/IFF` | LCW compression | `SDLLIB/iff.cpp`, `RA/lcw.cpp`, `RA/lcwuncmp.cpp` |
| `WIN32LIB/DRAWBUFF`, `SHAPE`, `FONT` | Copy, scale, fill, lines, map tiles, shapes | `SDLLIB/drawbuff.cpp`, `shape.cpp`, `font.cpp` |
| `WIN32LIB/AUDIO` | Westwood and IMA ADPCM sound decoders | `SDLLIB/audio.cpp`, `RA/adpcm.cpp` |
| `WIN32LIB/WSA` | XOR delta of WSA animations | `SDLLIB/wsa.cpp` |
| `WIN32LIB/MISC` | Random numbers, CRC, facing, fading table, clipping | `SDLLIB/misc.cpp`, `SDLLIB/drawbuff.cpp`, game sources |
| `WINVQ/VQA32/unvq*.asm` | Unpacks movie frames from 4x2 and 4x4 blocks | `WINVQ/VQA32/unvqbuff.cpp` |
| `RA/cpuid.asm`, `RA/ipx*.asm`, `IPX/`, `LAUNCH/`, keyboard, mouse, VGA/VESA | MMX detection, DOS drivers and hardware access | not needed; SDL does it |
| `WWFLAT32/`, `VQ/`, `WIN32LIB/SRCDEBUG` | DOS versions and copies of the above | not needed |

Speed matters in the sprite, tile, movie and enlargement loops. They are measured on the O2 in phase 5; MIPS assembly is an option only if plain C++ turns out to be too slow.

## Target structure

```
RA/  TD/            game code: no SDL, no OS headers
WINVQ/VQA32/        movie player: sound through the HAL
SDLLIB/             Westwood library API (buffers, shapes, fonts, WSA, keyboard, timer classes)
                    platform-neutral, built on the HAL
hal/include/hal/    the interface: plain C headers, no SDL or OS types
hal/sdl2/           backend: SDL2 + SDL2_mixer + SDL2_net
hal/null/           headless backend for tests
hal/posix/  hal/win32/   files, directories, paths
hal/irix/           only what IRIX needs differently
cmake/toolchains/irix-n32.cmake
tests/
```

- The interface is a set of C functions. The backend is chosen at link time (`-DHAL_BACKEND=sdl2|null`), so there is no dispatch cost and a backend may be written in C, like the IRIS GL code of `opentyrian-sgi`.
- `SDLLIB` keeps its name for now, so that upstream changes still merge easily.

| Header | Interface (sketch) | Replaces |
|---|---|---|
| `hal/platform.h` | `HAL_BIG_ENDIAN` from `__BYTE_ORDER__`, compiler attributes | scattered checks |
| `hal/endian.h` | `le_uint16`, `le_int32`, `be_uint32`, ... stored as bytes, converted on access | raw struct fields |
| `hal/video.h` | open/close, `hal_video_framebuffer(&pitch)` (8-bit, owned by the backend), `set_palette`, `present`, `set_cursor` | `window.cpp`, `drawbuff_sdl.cpp`, part of `mouse.cpp` |
| `hal/input.h` | `hal_poll_event()`: key, mouse, focus, quit | `keyboard.cpp`, both `sdlstub.cpp` |
| `hal/time.h` | `hal_ticks_ms()`, `hal_sleep_ms()` | `timer.cpp` |
| `hal/audio.h` | *voices*: play a PCM block with volume, pan, fade; *streams*: push PCM, ask how much is queued | `audio.cpp`, `VQA32/audio.cpp` |
| `hal/net.h` | UDP: open port, send, broadcast, non-blocking receive, local addresses | `net_select.cpp`, `TD/ipxstub.cpp`, sockets in `RA/wsproto.cpp`, `RA/wspudp.cpp` |
| `hal/file.h` | open/read/write/seek, find files, free space, program and data directory | `file.cpp`, `chdir` code in both `startup.cpp` |
| `hal/serial.h` | optional; "not available" by default, libserialport where present | `wincomm.cpp` |

## Decisions

| Topic | Decision | Reason |
|---|---|---|
| SDL version | SDL2, using only what 2.0.14 offers. SDL2_mixer: only the 2.0.4 API. SDL2_net: 2.2. | These are the versions that exist for IRIX. Linux has newer ones, so CI on Linux alone would not notice a newer call; the IRIX build does. |
| File formats | Change the types of the struct fields to `le_*`; do not convert buffers in place. | Cached MIX data is shared and fetched repeatedly, so in-place swapping would swap twice. On x86-64 such a field still compiles to one `mov`; on MIPS it is also safe for unaligned data. |
| Sound decoding | Keep our own Westwood ADPCM and IMA ADPCM decoders. SDL_mixer gets PCM. | SDL_mixer does not know the AUD format. |
| Effects | Decode once to the device format, keep in a size-limited cache, play with `Mix_QuickLoad_RAW` / `Mix_PlayChannel`. | Mixing, volume, panning and fading move to SDL_mixer. |
| Music and movie sound | Two PCM streams, mixed in one `Mix_HookMusic` callback. | Both are streamed, and movie timing needs the queue length. |
| Network | UDP only, through SDL_net. The TCP code (`tcpip.cpp`, used for Internet games started by WChat) is compiled out. | That service no longer exists. LAN play uses UDP. |
| Wire format | Defined as the present little-endian layout, written by explicit pack/unpack functions. | Linux and IRIX can play together, and packets stay compatible with today's builds. |
| Save games | Stay native memory images. An ABI and byte-order tag is added, so that a foreign file is refused instead of loaded. | A portable format would be a project of its own. |
| Compiler flags | `-fsigned-char -fno-strict-aliasing -fwrapv` for all targets. | Same behaviour everywhere; the 1995 code relies on all three. |
| Other platforms | Windows and macOS stay in CI. Emscripten is kept but not tested; its network backend is `null`. | They come almost free with the SDL backend. |

## Phases

Each phase ends with both games building on Linux and in the IRIX cross-build. Sizes are relative.

### Phase 0: foundation (small)

- CMake: options `HAL_BACKEND` and `LORES`, the common compiler flags, a warning set, `find_package` for SDL2_net and SDL2_mixer.
- `cmake/toolchains/irix-n32.cmake` with the toolchain and library paths as parameters; fix the missing include.
- `tests/` with CTest. First tests: LCW, Westwood ADPCM, IMA ADPCM, CRC, base64, `fixed`, with small vectors kept in the repository.
- CI: run the tests; add a big-endian job (`g++-mips-linux-gnu` and `qemu-mips-static`).
- Fix B1, B3, B5, F9, F10.

**Done when** the tests pass on x86-64 and the IRIX cross-build is one documented command.

### Phase 1: HAL and SDL2 backend, no change in behaviour (large)

- Write the headers and move the existing SDL code behind them: time, files, input, video, cursor.
- Key codes stay the USB HID numbers that `VK_*` already uses, so saved hotkeys remain valid.
- Compute the 60 Hz tick from `hal_ticks_ms()` instead of a timer thread (B2).
- Merge the two `sdlstub.cpp` and the duplicated focus and quit handling.
- Write the `null` backend: in-memory frame buffer, virtual clock, no sound or network.
- Fix B4 together with the path handling.

**Done when** no file outside `hal/` includes SDL or OS headers (a CI check greps for it), and both games start with either backend.

### Phase 2: SDL_mixer (medium)

- Voices, streams and the effect cache as described above; device at 22050 Hz, 16-bit, stereo.
- Move `VQA32/audio.cpp` to HAL streams, including the position that synchronises the picture.
- Keep the Westwood semantics: priorities, `Fade_Sample`, score volume, one channel reserved for music.

**Done when** effects, speech, music, fades and movies sound right in both games, movies stay in sync, and `SDL_OpenAudioDevice` is no longer used.

### Phase 3: SDL_net (medium)

- UDP backend; packets are received by polling in the event loop instead of `select()` callbacks.
- One transport class for both games in place of `UDPInterfaceClass` and `TD/ipxstub.cpp`.
- Find the local addresses with `SDLNet_GetLocalAddresses`. Today's code uses `gethostbyname()` without checking for failure.
- Compile out the TCP and WChat code; the menu entry reports that it is not available.

**Done when** two instances on a LAN finish a skirmish-length game in RA and in TD.

### Phase 4: byte order, alignment, type sizes (large)

RA first, because part of its layouts exists; then TD.

1. Composite types (`COORD`, `CELL`, `TARGET`, `LEPTON`, `fixed`, occupancy flags) with `HAL_BIG_ENDIAN` layouts and a `static_assert` or test for every one (F1, F2).
2. File formats to `le_*` types (F4), then VQA (F5) and the pixel loops (F6).
3. Keys and hashes: `mp.cpp`, `blowfish.cpp`, `sha.cpp`, `crc.cpp`. RA needs them to open encrypted MIX files and to check maps.
4. Network pack/unpack (F8), then the remaining alignment reports (F7).
5. Replace `long` where its size matters.

Tools: unit tests under `qemu-mips-static`, `-fsanitize=alignment,undefined` on Linux, and the whole game with the `null` backend under qemu.

**Done when** the same recorded game gives the same `Compute_Game_CRC` for every frame on x86-64 and on big-endian MIPS.

### Phase 5: IRIX (medium)

- Script that provides the three SDL libraries: `scripts/build-sdl3.sh`, from the branches `SDL3-irix` (SDL) and `irix` (SDL_net, SDL_mixer) of the SDL3 forks. (The first plan was the patched SDL2 fork from `opentyrian-sgi`.)
- Link libstdc++ and libgcc statically; check the binary with `check-target-symbols.sh`, because IRIX reports missing functions only at run time.
- Bring-up order: `null` backend, then video, input, sound, network; first in the iris emulator, then on the O2 (R10000 and R5000).
- Display path for 8-bit screens: draw palette indices directly into the window surface. See the estimate below.
- IRIS GL zoom from `opentyrian-sgi` for enlarged pictures: optional, afterwards.

**Done when** one RA and one TD mission can be played from start to end on an O2 with sound, and a LAN game between Linux and IRIX stays in sync.

### Phases 4 and 5: what was done

**Method.** The same input script (`HAL_SCRIPT`) and the same seed (`-SEED<n>`) are played with the `null` backend on x86-64, on big-endian MIPS under `qemu-mips-static` (`cmake/toolchains/mips-linux-gnu.cmake`) and on IRIX. Its clock is virtual, so the runs are repeatable. Compared were the screenshots, byte for byte, and during the work also every request to the synchronised random generator and a hash of all objects and houses for every frame. Five scripts were used: title and menu, three skirmish games of up to 20 minutes (one where the player builds a base, one where the computer destroys the player and the score screen follows), and the first Allied mission with its movie, a saved and a loaded game. All screenshots are the same on the three systems. Unit tests: 3 of 3 on all of them.

**Kinds of faults found.** They were found in RA. TD has the same code; its own faults are below.

| Fault | Examples |
|---|---|
| Little-endian file structs | MIX index, shapes, icon sets, WSA, PCX, CPS, string tables, LCW and LZO block headers, map templates, the number of palettes in a VQP file |
| A part of an integer accessed through a narrower reference or pointer | `((unsigned char &)Speed) = speed` in `Set_Speed`, `Coord_Move`, TD's `Coord_XCell()` and its relatives |
| A bit field read as a whole through a union | the occupancy flags of a cell (`Flag.Composite`) |
| An overloaded constructor that takes the wrong one of two `union` members | `EventClass(PLACE, type, cell)` with an `int` cell |
| Several random numbers drawn in the arguments of one call | The order is the compiler's choice, and GCC for MIPS chooses another one than GCC for x86-64. They are drawn in separate statements now, in the order of GCC for x86-64. 29 places. |
| 64-bit `long` | `1L << STRUCT_...` sign-extended in `HouseClass::Can_Build`: with x86-64 a building that needs the last structure type could never be built. Here MIPS n32 behaved like the original and x86-64 did not. |
| Unaligned 16 and 32-bit access | the pixel loops of `RA/winasm.cpp` and `WINVQ/VQA32/unvqbuff.cpp`, TD's `Calculate_CRC` |
| Members used before they have a value | the slot number of an empty save game |

`-SEED<n>` did nothing before: it was compiled only with `CHEAT_KEYS`, and the skirmish and network dialogs took their seed from the time. It now fixes those games too.

**Network.** Two big-endian processes (`HAL_NET`, `HAL_SPEED`) find each other in the lobby, start a game and stay in step while both players move units and build: the hashes of 5000 frames are the same on both. The packets are still structs in memory (F8), but on the wire they always have the little-endian layout: a big-endian machine converts each datagram when it sends and receives it (`RA/netwire.cpp` in `RA/wspudp.cpp`, `TD/netwire.cpp` in `TD/ipxstub.cpp`, common part in `RA/netwire.h`). Little-endian machines send the same bytes as before. A new packet member, network command or event type must be added there. Checked:

- RA, one player on x86-64 and one on MIPS under qemu, with either of them as the host: the hashes of about 5000 frames are the same, also with 10 % of the packets lost.
- Every network command and event type, filled in and sent by a test program built from the game sources: the bytes from MIPS are those from x86-64, for RA (60 packets) and for TD (80 packets, with the uncompressed protocol that its LAN games use). 200000 random datagrams come back unchanged and nothing is written behind their end.

- TD, x86-64 with x86-64 and x86-64 with MIPS, with either of them as the host: 10 minutes with computer players, in step.
- **IRIX and a PC** (2026-12-31), the real games: `sdl3` on IRIX in the iris emulator, `sdl2` on Linux, connected by a virtual Ethernet. RA ran for 17 minutes with IRIX as the host and for 4 minutes with the PC as the host, TD for 7 minutes with the PC as the host and two computer players. Both players built and moved units, and the games stayed in step. When the PC's program was ended, IRIX counted down, reported the lost connection and went on with the computer in its place.
- **A real O2** (R5000, 2026-12-31) in the local network. With a PC: RA for 6 minutes (host PC) and TD for 4 minutes (host O2). With IRIX in the emulator: RA for 4 minutes (host O2) and TD for 6 minutes (host emulator). All in step. [irix-port-networking.md](irix-port-networking.md) describes how to repeat these tests; `scripts/irix-net-hub.py` connects the emulator with the PC and with the real network.

In the emulator, one of three games on IRIX hung when it opened the network: `NET_WaitUntilResolved` waits on a condition variable for a thread of SDL_net, and the thread library of IRIX did not wake the main thread any more. Why is not known; a small program with the same calls did not hang in about 700 runs. It seems to concern only the emulator: on the O2 the old version did not hang in 18 starts. `hal/sdl3/sdl3_net.c` asks for the state of the address now instead of waiting, and 61 starts went without a hang.

Not tried: two real SGI machines, more than two players, a wireless network. The obsolete uncompressed protocol of RA is not converted.

**TD** was first changed where reading the code showed a fault: the coordinate functions of `TD/function.h`, the MIX index, the CRC of file names, `Set_Speed`, the cell flags, the order of random numbers, `Can_Build`, the VQP file. On 2026-12-31 it was run with data for the first time. These are the files of the DOS version (1.22, with Covert Operations, without movies), which only a `LORES` build (320x200) can use.

Checked with the `null` backend on x86-64, with AddressSanitizer and UndefinedBehaviorSanitizer, and on big-endian MIPS: the first GDI and Nod missions, building a base, 8 minutes of each of the 15 Covert Operations missions, a saved and loaded game. All pictures are the same on the three. On IRIX in the emulator: window, enlarged window, whole screen, the first GDI mission and the network game above. Not checked: the 640x400 version, which needs the data of the Windows version, movies, sound on IRIX, whole missions up to their end, and the later missions of both campaigns.

Faults that only the runs showed, all fixed:

| Fault | Effect |
|---|---|
| Plain MIX files that are missing were cached anyway (`TD/mixfile.cpp`) | crash at the start of a mission with the DOS data |
| Receive buffer of `IPXManagerClass::Service` not aligned, too small by up to 30 bytes, and an unconditional swap of the length | bus error on MIPS as soon as a second player joined |
| `Plot_Radar_Pixel` read the header of an icon set without conversion | crash on big-endian when the radar map is enlarged |
| `Cell_Shadow` looked at the cell before the first one of the map | crash on x86-64, depending on the addresses |
| The cloaking effect had lost the second table of the assembly for shapes in the right half of the screen (`RA/2keyfbuf.cpp`, both games) | wrong colours, reads outside of the picture |
| The team of a cargo plane used the number of its airstrip as the number of a waypoint (`TD/team.cpp`) | a random target, which can differ between the players of a network game |
| `AI()` of units, infantry and aircraft went on after the object was destroyed | reads and writes of a dead object |
| `-SEED<n>` had no effect | runs could not be repeated |

**IRIX.** `scripts/build-sdl3.sh irix <directory with SDL, SDL_net, SDL_mixer>` builds the three libraries as static libraries, and `cmake/toolchains/irix-n32.cmake` the games; see the comment at its top. `rasdl` then needs only `libaudio`, `libpthread`, `libm` and `libc` on the machine. Checked in the iris emulator with an Indy (R4400, Newport graphics, 1280x1024, 24 bits) under 4Dwm:

- menus, a skirmish game with the mouse and the keyboard, 10 minutes without a fault
- the window surface with 24 bits (the default on IRIX) and with an 8-bit PseudoColor visual (`SDL_VIDEO_X11_VISUALID`), the renderer (`HAL_VIDEO=renderer`), the pointer drawn by the game (`HAL_CURSOR=game`)
- `-SCALE2` does not fit on 1280x1024 with a window frame, and 4Dwm does not tell the size of its frame; the backend now notices that the window came out smaller and uses the scale that fits. `HAL_FULLSCREEN=1` shows the picture twice as large on the whole screen.
- sound through the `dmedia` driver at 22050 Hz: the emulator recorded four minutes of music and effects without clipping

A real O2 (R5000) followed on the same day: the game with sound, movies and the first mission, in windows and on the whole screen. The display was reworked for it; [o2-performance.md](o2-performance.md) has the changes and the measurements. That version was run in the emulator on 2026-12-31: movie, menus, a skirmish game with the mouse, scrolling, and the display with 24 bits as a window (also with `HAL_VIDEO=renderer`), enlarged 1.5 times (`surface` and `gl`, the same picture) and on the whole screen (the automatic choice and `gl`).

One more fault came out there: the unions `Data` of `RA/tevent.h` and `RA/taction.h` had no big-endian layout, so triggers of a mission used a wrong house, speech or flag.

TD ran on the O2 in the network games above, in 320x200 enlarged twice (`-SCALE2`), where it needs about 30 % of the processor. In the emulator its sound was recorded too, during the first GDI mission. TD in 640x400 with the data of the Windows version followed on 2026-12-31: movies, the first GDI and Nod missions, sound. Not checked: whole missions.

In the emulator, a window enlarged twice shows wrong lines in some rectangles when it is drawn with X11 (`HAL_VIDEO=surface`, which the automatic choice took in the last tests): every second line comes from another place of the picture, as if the X server read the image with half its pitch. With `HAL_VIDEO=gl` the picture is right, and on the O2 it is right with both. It was a fault of the emulator, in the DMA of the emulated memory controller. With the branch `vdma-fixes` of [kulichbulich/iris_kulich](https://github.com/kulichbulich/iris_kulich) (2026-12-31) it is right both ways.

Two things to know about the emulator: X programs cannot connect before a user has logged in on the screen, and an IRIX that was started without sound hardware has a kernel without the audio driver; it builds one at the next start with sound and uses it from the start after that.

### Phase 6: release (small)

Release 0.1 for IRIX: `scripts/make-release.sh` builds an archive with both games, [release-0.1.md](release-0.1.md) is the text of the release page, and the README explains how to get the data from Steam. Each game has a directory of its own there, because their data files have the same names and Red Alert unpacks a `SCORES.MIX` next to the program.

The tests of the release found one more fault: SDL's message window ("The game data was not found") stopped the program with an X error on IRIX, because it uses the double buffer extension with a visual that does not have it. The releases 0.1 and 0.2 have an SDL built without this extension; SDL `040a4fe` and later use it only where it exists, so `scripts/build-sdl3.sh` leaves it on. The button of the message could not be pressed either, because the window of the game kept the mouse; `hal_show_error()` releases it now.

Open: an IRIX package (the `.tardist` tool of `opentyrian-sgi`), CI artefacts.

**Order:** 0 → 1, then 2, 3 and 4 in any order, then 5 → 6. The Linux goal is reached after phase 3.

## Display cost on an O2 (estimate)

This was the estimate before the port. The measured times are in [o2-performance.md](o2-performance.md).

Measured on the R10000 O2 for `SGI_Toolchain/doc/app-improvements.md`: writing 1 MB costs 13 to 22 ms.

| Path at 640x400 | Bytes moved per frame | Estimated time |
|---|---|---|
| Today's renderer path: convert to 32 bits, clear, copy, X server | about 4 MB | 53 to 90 ms |
| 8-bit window: `HidPage` to frame buffer, X server | about 0.5 MB | 7 to 11 ms |

The 8-bit path is therefore required on IRIX, and it is why the HAL hands out an 8-bit frame buffer owned by the backend. `LORES` (320x200) divides both figures by four and remains the fallback for an Indy.

## Risks

| Risk | Answer |
|---|---|
| Of TD only the data of the DOS version is available. | RA goes first in every phase. The 640x400 version of TD is not called done before it was run with data. No data is ever committed. |
| Old undefined behaviour shows only with GCC 16 at `-O3`. | Flags above, sanitizer runs, start on IRIX with `-O1`. |
| Desync between CPUs from floating point in path finding, `drive.cpp`, `techno.cpp`. | The CRC comparison of phase 4 finds it; replace with integer code where needed. |
| SDL2 without Xcursor shows only two-colour cursors on IRIX. | `set_cursor` may answer "not supported"; `SDLLIB` then draws the pointer itself, as the original did. |
| RA and TD drift apart, so every fix is needed twice. | New code goes into `hal/` or `SDLLIB/`, not into the games. |

## Prerequisites

| Item | State |
|---|---|
| RA data (`REDALERT.MIX`, `MAIN1.MIX`-`MAIN4.MIX`) | available, start-up verified |
| TD data | DOS version: available, runs with `LORES`. Windows version (`CCLOCAL.MIX`, `UPDATE.MIX`, ...): **missing**, needed for the 640x400 version |
| SDL2_net 2.2.0, SDL2_mixer 2.8.0, `g++-mips-linux-gnu` 12.4, `qemu-mips-static` | installed |
| SDL 3.5, SDL3_net and SDL3_mixer for IRIX (the branch `SDL3-irix` of the SDL fork, `irix` of the other two), GCC 16.2 for IRIX (`SGI_Toolchain`), the iris emulator | available |
| Linux and IRIX in one network game | confirmed |
| TCP / Westwood Chat | confirmed: dropped |
