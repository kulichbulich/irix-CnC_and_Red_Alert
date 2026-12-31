
# Command & Conquer / Red Alert SDL

This repository is a fork of https://github.com/electronicarts/CnC_Red_Alert, partially merged with https://github.com/electronicarts/CnC_Tiberian_Dawn. It builds more portable, somewhat functional versions of both games.

These are modified versions, not made or endorsed by Electronic Arts. Command & Conquer and Red Alert are trademarks of Electronic Arts Inc.; the [licence](LICENSE.md) is the GPL version 3 with additional terms.

## Dependencies

All this fork needs to compile is:

- A C++ compiler
- CMake
- SDL2, SDL2_mixer and SDL2_net

On Debian and Ubuntu: `sudo apt install g++ cmake libsdl2-dev libsdl2-mixer-dev libsdl2-net-dev`

## Compiling (Everywhere)

1. `cmake -Bbuild`
2. `cmake --build build`
3. Find some data files and copy the program next to them, or pass their directory with `-CD<directory>`
4. Run `tdsdl` or `rasdl`. `-SCALE2`, `-SCALE4`, `-SCALE8` or `-SCALE16` makes the window that many times larger, or as large as fits on the display
5. (optional) Command and/or conquer

## SGI IRIX

Both games run on IRIX 6.5 (MIPS III or newer, n32). There are ready programs on the [release page](https://github.com/kulichbulich/irix-CnC_and_Red_Alert/releases); you need the data of the original games, for example from Steam.

### 1. Unpack the release

```sh
gzcat cnc-ra-irix-0.1.tar.gz | tar xf -
```

| file | game | data it needs |
| --- | --- | --- |
| `redalert/rasdl` | Red Alert, 640x400 | Steam, or the original CDs |
| `tiberiandawn/tdsdl` | Tiberian Dawn, 640x400 | Steam, or the CDs of the Windows 95 version |
| `tiberiandawn/tdsdl-dos` | Tiberian Dawn, 320x200 | the DOS version, which Steam does not have |

There is nothing else to install. Put the directory where you may write, for example into your home directory: the games keep their settings and saved games next to the program. This README is in the archive too; the documents in `doc/` that it mentions are only in the [repository](https://github.com/kulichbulich/irix-CnC_and_Red_Alert).

Keep the two games in separate directories. Their data files have the same names (`CONQUER.MIX`, `SCORES.MIX`, ...) and different contents.

### 2. Get the data from Steam

The games are sold one by one and as part of *Command & Conquer The Ultimate Collection*:

| game | name in Steam | app |
| --- | --- | --- |
| Red Alert | Command & Conquer Red Alert, Counterstrike and The Aftermath | [2229840](https://store.steampowered.com/app/2229840/) |
| Tiberian Dawn | Command & Conquer and The Covert Operations | [2229830](https://store.steampowered.com/app/2229830/) |

The *Remastered Collection* is another product, and its data was not tried.

1. Install the game in Steam on a PC. If Steam on Linux does not offer the installation, choose a Proton version in *Properties → Compatibility* first. You do not have to start the game.
2. Open its directory: right-click the game in the library, then *Manage → Browse local files*. For Red Alert this is `steamapps/common/Command & Conquer Red Alert`.
3. Copy the files below. The rest (`.EXE`, `.DLL`, manuals, ...) is of no use on IRIX.

**Red Alert**, into the directory `redalert`:

| file | size | what for |
| --- | --- | --- |
| `REDALERT.MIX` | 25 MB | required |
| `MAIN1.MIX` | 455 MB | required: both campaigns, skirmish, sounds, music, the Allied movies and the first Soviet one |
| `EXPAND.MIX`, `EXPAND2.MIX` | 1 MB | required, even if you do not want the expansion missions |
| `HIRES1.MIX` | 90 KB | pictures that belong to `EXPAND2.MIX` |
| `MAIN2.MIX` | 501 MB | the Soviet movies from the second mission on |
| `MAIN3.MIX` | 236 MB | the missions of Counterstrike |
| `MAIN4.MIX` | 271 MB | the missions and the music of The Aftermath |
| `SIZZLE*.VQA`, `SIZZLE*.VQP` | 26 MB | the trailers behind *Intro & Sneak Peek* |
| `REDALERT.INI` | 1 KB | settings; without it the game starts with its own |

So 480 MB are enough to play, and everything takes 1.5 GB. With `MAIN3.MIX` or `MAIN4.MIX` the game unpacks parts of them into its own directory when it starts for the first time. That takes another 142 MB and up to a minute with a black window; do not stop it meanwhile. If it was interrupted, delete `GENERAL3.MIX`, `GENERAL4.MIX` and `SCORES.MIX` there and start again.

**Tiberian Dawn**, into the directory `tiberiandawn`: all files `*.MIX` and `CONQUER.INI`. The game needs at least `CCLOCAL.MIX`, `UPDATE.MIX`, `UPDATEC.MIX`, `CONQUER.MIX`, `GENERAL.MIX`, `TRANSIT.MIX`, `TEMPERAT.MIX`, `DESERT.MIX`, `WINTER.MIX`, `TEMPICNH.MIX`, `DESEICNH.MIX`, `WINTICNH.MIX`, `SOUNDS.MIX` and `SPEECH.MIX`; `SCORES.MIX` has the music, `MOVIES.MIX` the movies and `SC-*.MIX` the missions of The Covert Operations.

This part has not been tried: we did not have the Steam version of Tiberian Dawn. The list comes from the files that the program opens. `tdsdl` itself is so far only known to start on IRIX and to report missing data; the same game was played there as `tdsdl-dos`.

For the DOS version copy all files `*.MIX` and `CONQUER.INI` too, and start `tdsdl-dos`.

### 3. Copy the data to IRIX

Upper and lower case in the file names do not matter. The files must arrive unchanged, so with FTP use the binary mode. From the directory of the game on the PC:

```sh
ftp <name of the SGI>
ftp> binary
ftp> prompt
ftp> cd cnc-ra-irix-0.1/redalert
ftp> mput *.MIX
ftp> put REDALERT.INI
```

If the SGI has an SSH server, `scp *.MIX REDALERT.INI <user>@<name of the SGI>:cnc-ra-irix-0.1/redalert` does the same. To check a copy, run `sum -r MAIN1.MIX` on IRIX and on a Linux PC and compare the first number (the second one counts blocks of different sizes).

The data may also stay somewhere else, for example on an NFS server or a CD: give its directory with `-CD`, without a space after it.

```sh
./rasdl -CD/usr/people/me/steam-ra
```

### 4. Play

Log in on the screen of the SGI and start the game from a shell window:

```sh
cd cnc-ra-irix-0.1/redalert
./rasdl -SCALE2
```

With the `REDALERT.INI` of Steam the first start goes straight to a new campaign; later ones show the main menu. `Esc` skips a movie.

Sizes of the picture on a 1280x1024 display, all of them fast enough on an O2 ([measurements](doc/o2-performance.md)):

- no option: a window of 640x400
- `-SCALE2`: a window of 960x600, because twice the size does not fit with the window frame
- `-SCALE2` with `HAL_FULLSCREEN=1` in the environment: twice the size on the whole screen
- `HAL_FULLSCREEN=640x480` (or 800x600, 1024x768): the whole screen in this resolution

`tdsdl-dos` draws half as large. It opens a window of 320x200 without an option, 640x400 with `-SCALE2` and 960x600 with `-SCALE4`, and fills the whole screen with `-SCALE4` and `HAL_FULLSCREEN=1`.

Options in the environment, for example `HAL_FULLSCREEN=1 ./rasdl -SCALE2` (in `csh`: `env HAL_FULLSCREEN=1 ./rasdl -SCALE2`):

- `HAL_CURSOR=game` lets the game draw the mouse pointer in its own colours.
- `HAL_VIDEO=gl` or `HAL_VIDEO=surface` selects OpenGL or X11 for drawing. Without it the game takes the faster one.

If something does not work:

| what happens | what to do |
| --- | --- |
| "The game data was not found", "... was not found or is damaged" | the named file is missing next to the program, or the copy is broken: compare `sum -r` |
| Red Alert crashes when a game starts | `EXPAND.MIX` or `EXPAND2.MIX` is missing |
| the list of the Counterstrike or Aftermath missions is empty | copy `MAIN3.MIX` or `MAIN4.MIX` |
| `tdsdl` does not find its data, although it is there | it is the data of the DOS version: use `tdsdl-dos` |
| the sound stops | the games are silent while another window is active: click into the window of the game |
| wrong lines in an enlarged window in the iris emulator | start with `HAL_VIDEO=gl` |

Network games work between IRIX and a Linux PC and between an O2 and the iris emulator; [Testing network games with IRIX](doc/irix-port-networking.md) describes the set-up. All players need the same version of the program.

### Tested with

Release 0.1 was tested on these machines:

| | SGI O2, real hardware | SGI Indy, emulated by [iris](https://github.com/techomancer/iris) |
| --- | --- | --- |
| processor | R5000, 200 MHz | R4400 |
| system | IRIX 6.5.22 | IRIX 6.5.22 |
| desktop | 1280x1024, 8 bits | 1280x1024, 24 bits |
| Red Alert with the data from Steam | first Allied mission, saving and loading, the list of the Counterstrike missions; a window with `-SCALE2`, the whole screen and 640x480 | with all files and with the smallest set; first Soviet mission, a Counterstrike mission, saving and loading, skirmish; a window with and without `-SCALE2`, the whole screen |
| Tiberian Dawn with the data of the DOS version | first GDI mission | first GDI mission |
| load of the processor with `-SCALE2` | 38 % in Red Alert, 37 % in Tiberian Dawn | not measured, it depends on the PC |

A network game of Red Alert between the O2 and a Linux PC, with four computer players, ran for about four minutes and stayed in step. In the emulator the sound was recorded and checked; on the O2 a player listened to Red Alert and found the sound and the picture in order. Nobody listened to Tiberian Dawn there. Other machines, for example with an R10000, were not tried.

### Building for IRIX

You need the GCC cross toolchain [SGI_Toolchain](https://github.com/kulichbulich/SGI_Toolchain) and the IRIX ports of SDL3, SDL3_net and SDL3_mixer:

```sh
git clone -b irix --recurse-submodules https://github.com/kulichbulich/SDL
git clone -b irix https://github.com/kulichbulich/SDL_net
git clone -b irix https://github.com/kulichbulich/SDL_mixer

export IRIX_GCC_PREFIX=<directory of the toolchain>
scripts/build-sdl3.sh irix <directory with SDL, SDL_net and SDL_mixer>
cmake -Bbuild.irix -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/irix-n32.cmake \
      -DCMAKE_BUILD_TYPE=Release -DHAL_BACKEND=sdl3 -DCMAKE_PREFIX_PATH=$PWD/build.sdl3-irix
cmake --build build.irix -j8
```

The libraries are linked statically, so `rasdl` and `tdsdl` need nothing but the system libraries of IRIX. `-DLORES=ON` builds for 320x200 and the DOS data of Tiberian Dawn. `scripts/make-release.sh <version>` builds the archive of the release page. [The plan](doc/hal-port-plan.md) has the details of the port.

`-DHAL_BACKEND=sdl3` works on Linux too (`scripts/build-sdl3.sh host` builds the libraries).

## Status

Both games compile on Linux/macOS/Windows and run at least to the menus. I have lightly tested a few campain missions, RA is more stable than TD.

There's some support for network multiplayer in both games (LAN, over UDP). Internet games through Westwood Chat are not supported.

Code only used by later RA missions is possibly still broken, or possibly missing entirely if it's part of something I had to translate from assembly. (I've played through most of the TD GDI campaign while fixing crashes, but only a few scenarios into RA.

## Structure

All access to the system goes through a small hardware abstraction layer in `hal/`, with backends for SDL2 (the default), SDL3 (`-DHAL_BACKEND=sdl3`), one without any display for tests (`-DHAL_BACKEND=null`) and one for measuring the display (`-DHAL_BACKEND=bench`). See [the plan](doc/hal-port-plan.md) and [where the time goes](doc/profiling.md). Unit tests: `ctest --test-dir build`.

## "Pico" build

The possibly more interesting thing in this repo is the port to various RP2350-based boards in the `tiny-rebase` branch.

## Original README

[Over here](README-EA.md)

