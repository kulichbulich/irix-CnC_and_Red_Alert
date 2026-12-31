# Red Alert on an SGI O2

Measured on 2026-12-30 with `rasdl` at 640x400 on an O2 with an R5000 and IRIX 6.5: 1280x1024, 4Dwm, 8-bit PseudoColor. A 24-bit desktop gives the same times, because the game opens its window with an 8-bit visual anyway. Tiberian Dawn has the same display code and was built, but could not be run without its data.

**Summary:** the game needs 9 to 13 ms of the 36 ms that it has for a picture, at every size, and 30 to 47 % of the processor with sound. In a window it is three times as fast as before, and on the whole screen at twice the size seven times.

## How to play

| Wanted | Start with | |
|---|---|---|
| Window, 1x | nothing | |
| Window, as large as possible | `-SCALE2` | 960x600 (1.5x) on 1280x1024, because the window frame needs some room; 2x on larger displays |
| Whole screen, 2x | `HAL_FULLSCREEN=1` and `-SCALE2` | recommended |
| Whole screen, 1x, in another resolution | `HAL_FULLSCREEN=640x480` | as fast as the window at 1x; the monitor has to support it. The old resolution comes back when the game ends. 800x600 and 1024x768 work too. |

`HAL_FULLSCREEN` is an environment variable. Build with `-DCMAKE_BUILD_TYPE=Release`.

## The same frames before and after

The backend `bench` plays exactly the same stretch of the game on every machine and displays it as fast as it can. The script starts the first Allied mission and has three parts of 10 to 12 seconds of the game: the map at rest, the map scrolling, and units on their way after an order. The times are for the whole part, in ms.

| | at rest, 280 pictures | scrolling, 331 pictures | battle, 280 pictures | together |
|---|---|---|---|---|
| Window 1x, before | 6620 | 13211 | 7298 | 27129 |
| **Window 1x** | 2498 | 3040 | 3350 | **8888** |
| **Window 1.5x** | 2876 | 4070 | 3639 | **10585** |
| Whole screen 2x, before | 18586 | 34970 | 19270 | 72826 |
| **Whole screen 2x** | 2768 | 3902 | 3663 | **10333** |
| **640x480** | 2552 | 3075 | 3413 | **9040** |

"Before" is the IRIX version without these changes, built with `-O2`. It had no 1.5x; `-SCALE2` gave a window of 1x. While scrolling it displayed 448 pictures, because it also sent those in which nothing had changed. Its times in the window include a profiler, which adds about 2 %.

[o2-optimization-report.md](o2-optimization-report.md) describes each step, what did not help and the open ends, for whoever continues this work.

The processor time up to the first picture of the mission, without waiting, fell from 14.8 to 10.9 s.

## In real time with sound

The normal game (`sdl3` backend) with music and effects, played through XTest. Share of the processor, without the X server:

| | at rest | scrolling | battle |
|---|---|---|---|
| Window 1x | 43 % | 33 % | 30 % |
| Window 1.5x | 44 % | 36 % | 47 % |
| Whole screen 2x | 45 % | 36 % | 32 % |
| 640x480 | 43 % | 33 % | 30 % |

The input arrives in real time here, so the parts are not exactly the same in each run.

The sound needs enough in store for the moments when the game keeps the processor busy. SDL takes blocks of 512 samples at 22050 Hz and the driver holds two of them, 46 ms. A recording of the output of the O2, compared with the music and speech files of Tiberian Dawn, showed gaps of 12 to 28 ms at the start of a mission and in the speech at its end. With blocks of 2048 samples there were none, so `hal/sdl3` sets `SDL_AUDIO_DEVICE_SAMPLE_FRAMES` to 2048 on IRIX. A sound then starts up to 0.19 s after its cause; the environment variable of that name changes the size.

## The display alone

`tests/display_bench.cpp`, ms for each picture:

| | whole picture | scrolling map, 480x384 | 5 areas of 48x48 | 1 area of 48x48 |
|---|---|---|---|---|
| Window 1x, X11 | 9.7 | 7.1 | 2.2 | 1.0 |
| Window 1x, OpenGL | 4.6 | 3.6 | 1.9 | 0.5 |
| Window 1.5x, X11 | 21.8 | 16.0 | 3.0 | 1.1 |
| Window 1.5x, OpenGL | 19.6 | 14.2 | 2.2 | 0.5 |
| Whole screen 2x, X11 | 36.9 | 26.5 | 4.0 | 1.3 |
| Whole screen 2x, OpenGL | 16.2 | 11.9 | 2.6 | 0.7 |
| 640x480, OpenGL | 4.6 | 3.6 | 2.0 | 0.5 |

1.5x costs more than 2x for a whole picture, because the processor enlarges it. The graphics hardware does that only for whole numbers.

## What was changed

1. **Only what has changed is copied and displayed.** Every function that draws reports the area (`GraphicBufferClass::Mark`, `SDLLIB/display.cpp`). The copy from `HidPage` to the window compares only these tiles of 16x16 pixels, and the backend gets a list of rectangles. This works on all systems and is most of the gain.
2. **OpenGL in colour index mode** (`hal/sdl3/sdl3_x11gl.c`, IRIX only). The graphics hardware reads the 8-bit pixels from memory and enlarges them. When the window opens or its size changes, the backend measures three pictures with OpenGL and three with X11, and uses the faster way. `HAL_VIDEO=gl` or `surface` selects one of them.
3. **Mouse pointers are kept** (`hal/common/cursors.c`). While scrolling the game changes the pointer several times in a frame, and each change made a new one.
4. **Compiler flags**: `-O3 -funroll-loops -mno-shared` and link time optimisation (LTO), 13 to 15 % less time than with `-O2`; see [Compiler flags](#compiler-flags). They are in `cmake/toolchains/irix-n32.cmake`. `-march=mips4` makes no measurable difference (1 to 2 % slower, but two runs of one program differ by up to 3 %), so one program serves all machines. Its main gain is the multiply-add for floating point, which the game hardly uses: only 0.3 % of the instructions are new ones, nearly all conditional moves, and the loops of SHA-1, the movies and the enlarging have none.
5. **SHA-1**, the check of the MIX files at the start, takes half the time (`RA/sha.cpp`). `Buffer_Frame_To_Page`, which draws the sprites, takes 12 % less.

One fault was found on the way: on big-endian machines a trigger of a mission read a wrong house, speech or flag (`RA/tevent.h`, `RA/taction.h`), so a mission could run differently from the one on a PC.

## Compiler flags

The same program and the same script with three sets of flags, in seconds. The first two rows are the sum of the three parts of the script, the last one is the time before them: loading, movies and menus with the display off.

| | `-O2` | `-O3 -funroll-loops -mno-shared` | the same with LTO | LTO alone |
|---|---|---|---|---|
| Window 1x | 10.47 | 10.31 | **9.13** | -11.5 % |
| Whole screen 2x | 12.06 | 11.79 | **10.54** | -10.6 % |
| Loading | 13.41 | 11.90 | **11.39** | -4.3 % |

The versions with and without LTO ran twice in each mode, in both orders; two runs of one version differ by about 1 %. `-O2` ran once in each mode, so the 1.5 to 2 % between the first two columns are close to the noise.

- **LTO helps the game logic.** In the profile its C++ functions take 5.5 s instead of 7.2 s. They call many small functions of other source files, such as `HouseClass::As_Pointer`, and only LTO can inline those.
- **LTO does not help the loops over pixels and data.** SHA-1, `UnVQ_4x4`, `LCW_Uncompress` and `Buffer_Frame_To_Page` take the same time with and without it.
- **Loading gains more from the other flags** (11 %), because it consists mostly of such loops.

## Where the rest goes

Processor time of the whole script in the window at 1x, in % of 21 s: SHA-1 12, copying from `HidPage` to the window 8, unpacking movie frames 7, unpacking (`LCW_Uncompress`) 5, drawing sprites 5, enlarging movies 5, `read` 4, `memcpy` 4, sound decoding 3. No part is large any more. What is left:

- Keep unpacked sprites, see [profiling.md](profiling.md).
- Copy the map on the screen when it scrolls. The hardware copies 52 million pixels per second, but it draws 60 million, so there is little to gain.

## How it was checked

- The 8 pictures of the script from the O2 are the same, byte for byte, as those from a PC.
- The contents of the window, read back from the X server, were compared with the frame buffer after many small changes, in every mode of the table above, on an 8-bit and on a 24-bit desktop: no pixel was different.
- A build with `-DCHECK_DRAWN` compares the whole picture after each copy and stops if something was drawn without a report. Ten scripts (skirmish games, the first mission, menus, movies) ran through.
- The unit tests pass on the O2.

- The window was resized while the game ran, up to 1264x900 and down to its minimum.

Not checked: the R10000, other graphics than those of the O2 with this version.

## How to repeat it

```sh
cmake -Bbuild.irix-bench -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/irix-n32.cmake -DCMAKE_BUILD_TYPE=Release \
      -DHAL_BACKEND=bench -DCMAKE_PREFIX_PATH=$PWD/build.sdl3-irix
cmake --build build.irix-bench -j8 --target rasdl

# on the O2, without a login during the measurement
HAL_SCRIPT=bench.script ./rasdl -SEED1234 -CD<directory with the data>
```

Use the same `REDALERT.INI` for all runs: other settings change the number of pictures. Compare only runs that report the same numbers.

`bench` reads the same scripts as the `null` backend and has more commands: `draw 0` and `draw 1` switch the display off and on, `mark <name>` prints the time since the last mark, `sh <command>` runs a program. Movies and loading are best passed with the display off.

The target `display_bench` measures the display alone: `display_bench [<scale> [<picture.ppm> [<command>]]]`.
