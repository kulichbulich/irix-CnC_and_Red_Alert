# Command & Conquer / Red Alert SDL for SGI IRIX

**This is a port to SGI IRIX 6.5.** Red Alert and Tiberian Dawn run on a real SGI O2, with sound, movies, saved games and network games against a PC. They are built with forks of SDL3, SDL3_net and SDL3_mixer that were ported to IRIX, and with a current GCC, see [What it is built with](#what-it-is-built-with). The same source runs on Linux.

| Red Alert | Tiberian Dawn |
| --- | --- |
| [![Red Alert in a window on the IRIX desktop](doc/images/indy-red-alert.png)](doc/images/indy-red-alert.png) | [![Tiberian Dawn in a window on the IRIX desktop](doc/images/indy-tiberian-dawn.png)](doc/images/indy-tiberian-dawn.png) |
| SGI Indy emulated by [iris](https://github.com/techomancer/iris), a window of 960x600 | The same machine, a window of 640x400 |
| [![Red Alert on an SGI O2](doc/images/o2-red-alert.png)](doc/images/o2-red-alert.png) | [![Tiberian Dawn on an SGI O2](doc/images/o2-tiberian-dawn.png)](doc/images/o2-tiberian-dawn.png) |
| SGI O2, R5000 at 200 MHz, only the contents of the window | The same O2, only the contents of the window |

The pictures were taken on IRIX 6.5.22 during the tests of release 0.1. Red Alert is the version from Steam, Tiberian Dawn the DOS version (`tdsdl-dos`). The graphics of the games belong to Electronic Arts.

This repository is a fork of https://github.com/electronicarts/CnC_Red_Alert, partially merged with https://github.com/electronicarts/CnC_Tiberian_Dawn. It builds more portable, somewhat functional versions of both games.

- **Play on an SGI:** [the programs](https://github.com/kulichbulich/irix-CnC_and_Red_Alert/releases) and [how to install them](#sgi-irix), with the data of the original games: from your own copy, for example on Steam, or from the discs that Electronic Arts released as freeware
- **Build it:** [for IRIX](#building-for-irix) or [for Linux](#linux)

These are modified versions, not made or endorsed by Electronic Arts. Command & Conquer and Red Alert are trademarks of Electronic Arts Inc.; the [licence](LICENSE.md) is the GPL version 3 with additional terms.

## What it is built with

IRIX has no current SDL and no current compiler of its own. These projects fill the gap; each one can be used for other programs too.

| project | version | what it does here |
| --- | --- | --- |
| [SGI_Toolchain](https://github.com/kulichbulich/SGI_Toolchain) | [16.2.0-3](https://github.com/kulichbulich/SGI_Toolchain/releases/tag/v16.2.0-3) | GCC 16.2 as a cross compiler: it runs on Linux and makes n32 programs for IRIX 6.5. It has working link time optimisation, which the games use, and C++ exceptions, and it brings the headers and libraries of IRIX with it. |
| [SDL](https://github.com/kulichbulich/SDL/tree/SDL3-irix), branch `SDL3-irix` | 3.5, `040a4fe` | Window, input and sound output: X11 and OpenGL, windows on 8-bit displays, other screen resolutions for the whole screen, and sound through the IRIX Audio Library. [Its README for IRIX](https://github.com/kulichbulich/SDL/blob/SDL3-irix/docs/README-irix.md) has the details. |
| [SDL_net](https://github.com/kulichbulich/SDL_net/tree/irix), branch `irix` | 3.0, `0616014` | UDP for network games. The fork finds the network interfaces of IRIX and copes with a system without IPv6. |
| [SDL_mixer](https://github.com/kulichbulich/SDL_mixer/tree/irix), branch `irix` | 3.1, `f5926e7` | Mixes the sound effects; music and the sound of the movies are added to its output. The fork brings fixes and cheaper mixing. |
| [mips-pseudo-simd](https://github.com/kulichbulich/mips-pseudo-simd) | submodule of SDL | Lets SDL handle several colour channels or samples at once in a 64-bit register, because these processors have no SIMD instructions for it. |

The versions are those of release 0.2. All libraries are linked statically, so `rasdl` and `tdsdl` need nothing but the system libraries of IRIX.

The games do not call SDL themselves. All access to the system goes through a small hardware abstraction layer in [hal/](hal), which has a backend for SDL3 (IRIX), one for SDL2 (the default, used on Linux) and two for tests; see [Structure](#structure).

## SGI IRIX

Both games run on IRIX 6.5 (MIPS III or newer, n32). There are ready programs on the [release page](https://github.com/kulichbulich/irix-CnC_and_Red_Alert/releases); the data of the games is not included.

**You must own the original games**, for example on Steam, or use the discs that Electronic Arts later released as freeware for personal use. The [overview of CNCNZ](https://cncnz.com/features/freeware-classic-command-conquer-games/) has these discs.

### 1. Unpack the release

```sh
gzcat cnc-ra-irix-0.2.tar.gz | tar xf -
```

| file | game | data it needs |
| --- | --- | --- |
| `redalert/rasdl` | Red Alert, 640x400 | Steam, the freeware discs, or the original CDs |
| `tiberiandawn/tdsdl` | Tiberian Dawn, 640x400 | Steam, the freeware discs, or the original CDs of the Windows 95 version |
| `tiberiandawn/tdsdl-dos` | Tiberian Dawn, 320x200 | the DOS version, which Steam does not have |

There is nothing else to install. Put the directory where you may write, for example into your home directory: the games keep their settings and saved games next to the program. This README is in the archive too; the pictures and the documents in `doc/` that it mentions are only in the [repository](https://github.com/kulichbulich/irix-CnC_and_Red_Alert).

Keep the two games in separate directories. Their data files have the same names (`CONQUER.MIX`, `SCORES.MIX`, ...) and different contents.

### 2. Get the data

Take it from Steam or from the freeware discs.

#### From Steam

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
| `EXPAND.MIX`, `EXPAND2.MIX` | 1 MB | the expansions Counterstrike and The Aftermath; without them the game is the original Red Alert (release 0.1 needs both files) |
| `HIRES1.MIX` | 90 KB | pictures that belong to `EXPAND2.MIX` |
| `MAIN2.MIX` | 501 MB | the Soviet movies from the second mission on |
| `MAIN3.MIX` | 236 MB | the missions of Counterstrike |
| `MAIN4.MIX` | 271 MB | the missions and the music of The Aftermath |
| `SIZZLE*.VQA`, `SIZZLE*.VQP` | 26 MB | the trailers behind *Intro & Sneak Peek* |
| `REDALERT.INI` | 1 KB | settings; without it the game starts with its own |

So 480 MB are enough to play, and everything takes 1.5 GB. With `MAIN3.MIX` or `MAIN4.MIX` the game unpacks parts of them into its own directory when it starts for the first time. That takes another 142 MB and up to a minute with a black window; do not stop it meanwhile. If it was interrupted, delete `GENERAL3.MIX`, `GENERAL4.MIX` and `SCORES.MIX` there and start again.

**Tiberian Dawn**, into the directory `tiberiandawn`: all files `*.MIX` and `CONQUER.INI`. The game needs at least `CCLOCAL.MIX`, `UPDATE.MIX`, `UPDATEC.MIX`, `CONQUER.MIX`, `GENERAL.MIX`, `TRANSIT.MIX`, `TEMPERAT.MIX`, `DESERT.MIX`, `WINTER.MIX`, `TEMPICNH.MIX`, `DESEICNH.MIX`, `WINTICNH.MIX`, `SOUNDS.MIX` and `SPEECH.MIX`; `SCORES.MIX` has the music, `MOVIES.MIX` the movies and `SC-*.MIX` the missions of The Covert Operations.

The Steam version of Tiberian Dawn itself has not been tried, because we did not have it. The list comes from the files that the program opens, and `tdsdl` was played with the data of the freeware discs.

For the DOS version copy all files `*.MIX` and `CONQUER.INI` too, and start `tdsdl-dos`.

#### From the freeware discs

Download both discs of a game from the [overview of CNCNZ](https://cncnz.com/features/freeware-classic-command-conquer-games/) to a PC and unpack them (`unrar` or `unzip`, then for example `7z x` for the image of the disc). The licence of Electronic Arts allows personal use only; do not pass the files on.

**Red Alert**, into the directory `redalert`. The two discs have files with the same name, so two of them get a new one:

| disc | file | new name | what for |
| --- | --- | --- | --- |
| Allied | `INSTALL/REDALERT.MIX` | `REDALERT.MIX` | required |
| Allied | `MAIN.MIX` | `MAIN1.MIX` | required: the same as from Steam |
| Soviet | `MAIN.MIX` | `MAIN2.MIX` | the Soviet movies from the second mission on |
| Allied | `INSTALL/REDALERT.INI` | `REDALERT.INI` | settings |
| Allied | `SIZZLE*.VQA`, `SIZZLE*.VQP` | the same | the trailers behind *Intro & Sneak Peek* |

These two discs do not contain the expansions, and release 0.1 crashes with their data. The overview has discs of the expansions too; they were not tried.

**Tiberian Dawn**, into the directory `tiberiandawn`: some of the files are packed in the installer, and both discs have a `GENERAL.MIX` and a `MOVIES.MIX` with their own missions and movies. A script in the [repository](https://github.com/kulichbulich/irix-CnC_and_Red_Alert/blob/irix-port/scripts/td-disc-data.py) collects everything from the unpacked or mounted discs (840 MB). It needs only Python 3:

```sh
python3 td-disc-data.py tiberiandawn <directory of the GDI disc> <directory of the Nod disc>
```

### 3. Copy the data to IRIX

Upper and lower case in the file names do not matter. The files must arrive unchanged, so with FTP use the binary mode. From the directory of the game on the PC:

```sh
ftp <name of the SGI>
ftp> binary
ftp> prompt
ftp> cd cnc-ra-irix-0.2/redalert
ftp> mput *.MIX
ftp> put REDALERT.INI
```

If the SGI has an SSH server, `scp *.MIX REDALERT.INI <user>@<name of the SGI>:cnc-ra-irix-0.2/redalert` does the same. To check a copy, run `sum -r MAIN1.MIX` on IRIX and on a Linux PC and compare the first number (the second one counts blocks of different sizes).

The data may also stay somewhere else, for example on an NFS server or a CD: give its directory with `-CD`, without a space after it.

```sh
./rasdl -CD/usr/people/me/steam-ra
```

#### As one archive

One file is easier to copy than many. On the PC, collect the files of a game in a directory of their own, for example `redalert-freeware` or `tiberiandawn-win95`, and pack it. Put only the data into it, not the program; then the archive also fits the next release.

```sh
tar --format=ustar -czf redalert-freeware.tar.gz redalert-freeware
```

On IRIX, unpack it next to the directory `cnc-ra-irix-0.2` and copy the program to the data. An O2 needs 10 to 15 minutes to unpack 1 GB.

```sh
gzcat redalert-freeware.tar.gz | tar xf -
cp cnc-ra-irix-0.2/redalert/rasdl redalert-freeware
```

For Tiberian Dawn it is `cp cnc-ra-irix-0.2/tiberiandawn/tdsdl tiberiandawn-win95`. Start the game in the directory with the data. For a newer release, copy only the program again.

### 4. Play

Log in on the screen of the SGI and start the game from a shell window:

```sh
cd cnc-ra-irix-0.2/redalert
./rasdl -SCALE2
```

With the `REDALERT.INI` of Steam or of the discs the first start goes straight to a new campaign; later ones show the main menu. `Esc` skips a movie.

Sizes of the picture on a 1280x1024 display, all of them fast enough on an O2 ([measurements](doc/o2-performance.md)):

- no option: a window of 640x400
- `-SCALE2`: a window of 960x600, because twice the size does not fit with the window frame
- `-SCALE2` with `HAL_FULLSCREEN=1` in the environment: twice the size on the whole screen
- `HAL_FULLSCREEN=640x480` (or 800x600, 1024x768): the whole screen in this resolution

`tdsdl-dos` draws half as large. It opens a window of 320x200 without an option, 640x400 with `-SCALE2` and 960x600 with `-SCALE4`, and fills the whole screen with `-SCALE4` and `HAL_FULLSCREEN=1`.

Options in the environment, for example `HAL_FULLSCREEN=1 ./rasdl -SCALE2` (in `csh`: `env HAL_FULLSCREEN=1 ./rasdl -SCALE2`):

- `HAL_CURSOR=game` lets the game draw the mouse pointer in its own colours.
- `HAL_VIDEO=gl` or `HAL_VIDEO=surface` selects OpenGL or X11 for drawing. Without it the game takes the faster one.
- `SDL_AUDIO_DEVICE_SAMPLE_FRAMES=512` (or 1024) makes sounds start sooner after their cause. The game uses 2048, which delays them by up to 0.2 seconds, because an O2 has gaps in the sound with 512.

If something does not work:

| what happens | what to do |
| --- | --- |
| "The game data was not found", "... was not found or is damaged" | the named file is missing next to the program, or the copy is broken: compare `sum -r` |
| the list of the Counterstrike or Aftermath missions is empty | copy `MAIN3.MIX` or `MAIN4.MIX` |
| `tdsdl` does not find its data, although it is there | it is the data of the DOS version: use `tdsdl-dos` |
| Tiberian Dawn shows a black screen at the start of a mission and does not go on | `SCORES.MIX` is missing, and the program is older than 2027-01-01: take the current archive of release 0.2, or copy `SCORES.MIX` |
| Tiberian Dawn ignores lines that were added to `CONQUER.INI` | programs older than 2027-01-01 need the line ends of DOS (CR LF), which `vi` does not write: take the current archive of release 0.2 |
| the sound stops | the games are silent while another window is active: click into the window of the game |
| wrong lines in an enlarged window in the iris emulator | start with `HAL_VIDEO=gl` |

Network games work between IRIX and a Linux PC and between an O2 and the iris emulator; [Testing network games with IRIX](doc/irix-port-networking.md) describes the set-up. All players need the same version of the program.

### Tested with

Release 0.2 was tested on these machines:

| | SGI O2, real hardware | SGI O2, real hardware | SGI Indy, emulated by [iris](https://github.com/techomancer/iris) |
| --- | --- | --- | --- |
| processor | R5000, 200 MHz | R10000, 195 MHz | R4400 |
| system | IRIX 6.5.22 | IRIX 6.5.22 | IRIX 6.5.22 |
| desktop | 1280x1024, 8 bits | 1024x768, 8 bits | 1280x1024, 24 bits |
| Red Alert | freeware discs, version from Steam | freeware discs | freeware discs |
| Tiberian Dawn | freeware discs of the Windows 95 version, DOS version | freeware discs of the Windows 95 version | freeware discs of the Windows 95 version, DOS version |

The archive of release 0.2 was replaced on 2027-01-01, with fixes for Tiberian Dawn. These programs were tested on the O2 with the R5000, Tiberian Dawn also on a desktop with 24 bits; the other two machines ran the first archive.

On the O2 with the R5000 a player listened to both games: the sound of Red Alert and the speech of Tiberian Dawn, which had been broken, were in order. Recordings of the output show no gaps in music or speech any more. The other O2 has no working sound hardware, so the games were silent there. Network games of both titles between that O2 and a Linux PC stayed in step. Tiberian Dawn from Steam and other machines were not tried.

### Building for IRIX

This is done on a Linux PC.

1. Unpack the toolchain from the [release page of SGI_Toolchain](https://github.com/kulichbulich/SGI_Toolchain/releases). The archive needs glibc 2.38 or newer, for example Ubuntu 24.04 or Debian 13.

   ```sh
   mkdir -p ~/opt
   tar xJf irix-gcc-16.2.0-n32-linux-x86_64.tar.xz -C ~/opt
   export IRIX_GCC_PREFIX=~/opt/irix-gcc-16.2.0-n32
   ```

2. Get the SDL forks into one directory. SDL needs its submodule:

   ```sh
   mkdir -p ~/sdl-irix && cd ~/sdl-irix
   git clone -b SDL3-irix --recurse-submodules https://github.com/kulichbulich/SDL
   git clone -b irix https://github.com/kulichbulich/SDL_net
   git clone -b irix https://github.com/kulichbulich/SDL_mixer
   ```

3. In the directory of this repository, build the three libraries and then the games:

   ```sh
   scripts/build-sdl3.sh irix ~/sdl-irix
   cmake -Bbuild.irix -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/irix-n32.cmake \
         -DCMAKE_BUILD_TYPE=Release -DHAL_BACKEND=sdl3 -DCMAKE_PREFIX_PATH=$PWD/build.sdl3-irix
   cmake --build build.irix -j8
   ```

The programs are `build.irix/RA/rasdl` and `build.irix/TD/tdsdl`. `-DLORES=ON` builds for 320x200 and the DOS data of Tiberian Dawn. `scripts/make-release.sh <version>` builds the archive of the release page. [The plan](doc/hal-port-plan.md) has the details of the port, and [the report on the O2](doc/o2-optimization-report.md) tells what made it fast enough.

## Linux

Needed are a C++ compiler, CMake, SDL2, SDL2_mixer and SDL2_net from the distribution. On Debian and Ubuntu: `sudo apt install g++ cmake libsdl2-dev libsdl2-mixer-dev libsdl2-net-dev`

1. `cmake -Bbuild`
2. `cmake --build build`
3. Copy the program next to the data files, or pass their directory with `-CD<directory>`
4. Run `rasdl` or `tdsdl` (they are in `build/RA` and `build/TD`). `-SCALE2`, `-SCALE4`, `-SCALE8` or `-SCALE16` makes the window that many times larger, or as large as fits on the display
5. (optional) Command and/or conquer

The SDL3 version works on Linux too: `scripts/build-sdl3.sh host <directory with the SDL forks>` builds the libraries, then use `cmake -Bbuild.sdl3 -DHAL_BACKEND=sdl3 -DCMAKE_PREFIX_PATH=$PWD/build.sdl3-host`.

## Status

- **IRIX:** see [Tested with](#tested-with).
- **Linux:** both games run and are used for developing.
- **macOS and Windows:** the code for them comes from the project this one started from. It was not tried here.
- **Network:** both games play in a local network over UDP. Internet games through Westwood Chat are not supported.
- **Not played through:** no campaign was played to its end here; the author of the original port got through most of the GDI campaign of Tiberian Dawn. Code that only later missions of Red Alert use may still be broken.

## Structure

`RA/` and `TD/` are the two games, `SDLLIB/` replaces the original graphics and sound library, and `hal/` is the hardware abstraction layer. Its backends are SDL2 (the default), SDL3 (`-DHAL_BACKEND=sdl3`), one without any display for tests (`-DHAL_BACKEND=null`) and one for measuring the display (`-DHAL_BACKEND=bench`). See [the plan](doc/hal-port-plan.md) and [where the time goes](doc/profiling.md). Unit tests: `ctest --test-dir build`.

## Origin

The SDL2 port that this one started from is the work of [Daft-Freak](https://github.com/Daft-Freak/CnC_and_Red_Alert). That repository also has a port to boards with the RP2350, in the branch `tiny-rebase`.

The original README of Electronic Arts is [over here](README-EA.md).
