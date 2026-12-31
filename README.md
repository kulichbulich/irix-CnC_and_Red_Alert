
# Command & Conquer / Red Alert SDL

This repository is a fork of https://github.com/electronicarts/CnC_Red_Alert, partially merged with https://github.com/electronicarts/CnC_Tiberian_Dawn. It builds more portable, somewhat functional versions of both games.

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

The games also build for IRIX 6.5 (MIPS, n32) with the GCC cross toolchain [SGI_Toolchain](https://github.com/kulichbulich/SGI_Toolchain) and the IRIX ports of SDL3, SDL3_net and SDL3_mixer (branch `irix` of the forks of the same owner):

```sh
export IRIX_GCC_PREFIX=<directory of the toolchain>
scripts/build-sdl3.sh irix <directory with SDL, SDL_net and SDL_mixer>
cmake -Bbuild.irix -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/irix-n32.cmake \
      -DCMAKE_BUILD_TYPE=Release -DHAL_BACKEND=sdl3 -DCMAKE_PREFIX_PATH=$PWD/build.sdl3-irix
cmake --build build.irix -j8
```

The libraries are linked statically, so `rasdl` and `tdsdl` need nothing but the system libraries of IRIX. Red Alert runs on an O2 with an R5000, where it needs 30 to 47 % of the processor with sound, and in the iris emulator (Indy). Tiberian Dawn was run on both with the data of the DOS version in 320x200 (`-DLORES=ON`). Network games work between IRIX and a Linux PC and between the O2 and the emulator; [Testing network games with IRIX](doc/irix-port-networking.md) describes the set-up.

Sizes of the picture on a 1280x1024 display, all of them fast enough on an O2 ([measurements](doc/o2-performance.md)):

- no option: a window of 640x400
- `-SCALE2`: a window of 960x600, because twice the size does not fit with the window frame
- `-SCALE2` with `HAL_FULLSCREEN=1` in the environment: twice the size on the whole screen
- `HAL_FULLSCREEN=640x480` (or 800x600, 1024x768): the whole screen in this resolution

`HAL_CURSOR=game` lets the game draw the mouse pointer in its own colours. [The plan](doc/hal-port-plan.md) has the details of the port.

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

