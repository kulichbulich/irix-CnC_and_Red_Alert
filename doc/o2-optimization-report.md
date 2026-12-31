# Optimisation of Red Alert on the SGI O2: report for another model

You get this report because you are going to continue, review or reuse this work. It assumes that you know C++, X11 and OpenGL, but nothing about this project. [o2-performance.md](o2-performance.md) is the shorter version for people who play or build the game; where the two differ, this one is more exact.

**State:** 2026-12-31, branch `irix-port`, not pushed. The code is in commit `30eb4f0`, the measurement of the compiler flags in `e3dbe07`.

**How sure a statement is:**

- *measured*: the number comes from a run on the O2. All times are such unless something else is said.
- *inferred*: follows from measurements or from the code, but was not tested on its own.
- *untested*: an idea.

## 1. Result

Time for the same stretch of the game, drawn as fast as the machine can (sum of the three parts described in section 4):

| Mode | Before | After | Factor | After, per picture |
|---|---|---|---|---|
| Window 640x400 (1x) | 27.1 s | 8.9 s | 3.0 | 10.0 ms |
| Window 960x600 (1.5x) | did not exist | 10.6 s | | 11.9 ms |
| Whole screen, 2x (1280x800 on 1280x1024) | 72.8 s | 10.3 s | 7.0 | 11.6 ms |
| Whole screen in 640x480 | not measured | 9.0 s | | 10.1 ms |
| CPU time of loading | 14.8 s | 10.9 s | 1.4 | |

The game displays 28 pictures per second when the map is at rest, so it has about 36 ms for each. Before, one took 66 to 78 ms on the whole screen, so the game could not keep up. In real time, with sound, it now uses 30 to 47 % of the CPU (the X server not included).

## 2. The machine and the program

- SGI O2, R5000 at 200 MHz (rev. 2.1), 32 KB + 32 KB first-level and 1 MB second-level cache, 256 MB, CRM graphics ("CRIME"), IRIX 6.5.22, X server with an 8-bit PseudoColor desktop at 1280x1024.
- GCC 16.2.0 cross compiler, n32 ABI, big-endian, `-march=mips3`. SDL 3 is the branch `SDL3-irix`, SDL_net and SDL_mixer are the `irix` branches of the kulichbulich forks, all linked statically.
- Red Alert (`rasdl`), 640x400 in 8 bits with a palette. Tiberian Dawn (`tdsdl`) uses the same display code. When this was measured it had been built but never run; section 11 has what followed.

Numbers that explain most decisions, for one picture of 640x400 8-bit pixels (256000 bytes):

| Operation | Time | |
|---|---|---|
| `memcpy` | 4.2 to 4.8 ms | about 55 MB/s: memory is the limit, not instructions |
| compare 64 bits at a time, equal | 3.7 ms | cheaper than copying, because nothing has to be written back |
| compare and copy, all different | 4.7 ms | hardly dearer than `memcpy` |
| palette to 32 bits | 19.4 ms | |
| palette to 16 bits | 13.4 ms | |
| MIT-SHM, 8 bits, 1x, put only | 4.8 ms | the server needs 4.1 ms of CPU for it |
| MIT-SHM, 8 bits, 2x, enlarged by the CPU | 60.7 ms | put only: 17.6 ms |
| MIT-SHM, 24 bits, 2x | 97.0 ms | |
| **`glDrawPixels`, colour index, 1x** | **4.4 ms** | 58 million pixels per second, no copy before it |
| **`glDrawPixels`, colour index, `glPixelZoom` 2** | **16.0 ms** | 64 million pixels per second |
| `glDrawPixels`, colour index, `glPixelZoom` 1.5 | 68.0 ms | factors that are not whole leave the fast path |
| `glDrawPixels`, 24 bits, 2x | 36.4 ms | |
| 5551 texture, 2x | 46.3 ms | the upload alone takes 28 ms |
| texture with a colour table, 1x / 2x | 1.0 s / 4.2 s | drawn in software |
| `XCopyArea` or `glCopyPixels`, 472x376, 1x / 2x | 3.4 / 13.7 ms | 52 million pixels per second |

A `glDrawPixels` of 24x24 pixels takes 0.26 ms, one of 64x64 takes 0.40 ms. A call therefore costs about 0.25 ms before it draws anything.

## 3. How a picture gets to the display

```
game code ── draws ──> HidPage (memory, 640x400x8)
                          │  Blit of the whole buffer: Linear_Blit_To_Linear -> Copy_To_Window
                          v
              SeenBuff/VisiblePage = frame buffer of the HAL
                          │  Video_End_Frame -> GraphicBufferClass::Present -> hal_video_present(rects)
                          v
              hal/sdl3: Draw_Changes -> glDrawPixels, or SDL window surface -> MIT-SHM
```

**Before**, every step handled all 256000 pixels in every picture: `HidPage` to the frame buffer, frame buffer to the window surface (enlarged by the CPU at 2x), surface to the X server. `memcpy` was 29 % of the profile in the window, and `hal_video_present` took 10.5 ms per picture at 1x and 51.6 ms at 2x.

**Now** the drawing functions record what they touch. The first copy looks only at those parts, and only what is really different goes on. `hal_video_present` takes 1.7 to 2.4 ms at 1x and 2.4 to 4.6 ms at 2x, on average.

The layers matter: `SDLLIB/` and the game know no SDL and no platform. Platform code belongs in `hal/`, and CI checks that SDL is included only in `hal/sdl2`, `hal/sdl3` and `hal/bench`.

## 4. How it was measured

`HAL_BACKEND=bench` combines the real video backend with a virtual clock, scripted input and no sound. The clock advances only when the game waits, so the game goes through the same states on every machine as fast as it can. The script starts the first Allied mission. `draw 0` hides loading and movies, `mark` prints the time of a part:

| Part | Content | Pictures |
|---|---|---|
| (skipped) | program start, menus, movies, loading, not displayed | 0 |
| still | 10 s of the game, map at rest | 280 |
| scroll | 12 s, the map moves to all four edges | 331 (before: 448) |
| battle | 10 s, a group of units carries out an order | 280 |

**Things that make the comparison with "before" slightly inexact.** They do not change the conclusions, but do not quote more digits than the first table has:

- While scrolling, the old version displayed 448 pictures and the new one 331. The old code also sent pictures in which nothing had changed. The stretch of the game is the same, so compare times, not pictures per second.
- "Before" for the window ran with the sampling profiler, which adds about 2 %. All other numbers in section 1 are without it.
- On big-endian machines the old version evaluated some mission triggers wrongly (section 8), so its battle was a slightly different one, probably with less to do: after the fix the same step took longer (rows A in section 5).
- "Before" is the first working IRIX port. It was never committed and cannot be rebuilt from the history.

**Noise:** repeated runs of one program within a session differ by about 1 %, between sessions by 2 to 3 %. Compare variants only within one session, in both orders.

The profiles come from a PC-sampling profiler (`sprofil`, one sample per ms) that belongs to the toolchain project. `tests/profile` has one for Linux.

## 5. The steps and what each one gained

Whole screen at 2x, in ms. Each row includes the changes of the rows above.

| Step | still | scroll | battle | sum | CPU, loading |
|---|---|---|---|---|---|
| Before | 18586 | 34970 | 19270 | 72826 | 14710 |
| A. Change tracking and OpenGL | 3439 | 11556 | 4197 | 19192 | 14830 |
| (trigger fault fixed, with profiler) | 3603 | 11738 | 4807 | 20148 | 14970 |
| B. Pointer cache and SHA-1 | 3365 | 4417 | 4417 | 12199 | 13250 |
| C. Compiler flags with LTO | 2908 | 4054 | 3771 | 10733 | 11230 |
| D. Sprite loop, spread check, larger strips | 2768 | 3902 | 3663 | 10333 | 11120 |

In the window at 1x: before 27129, after A 14758, after C 9341, after D 8888.

- A contains two changes that were not measured apart on the whole game. The table in section 2 and `display_bench` show them separately: OpenGL halves the time of a full picture, change tracking removes most of the pixels.
- In B the two changes act on different parts: SHA-1 runs only while loading, the pointer changes mainly while scrolling. The 7.3 s in "scroll" are therefore the pointer cache (*inferred*).
- D is within the noise between sessions as a sum. Its evidence is the profile of the one function.

## 6. The changes in detail

### 6.1 Change tracking (`SDLLIB/display.cpp`, `SDLLIB/include/gbuffer.h`)

- Each `GraphicBufferClass` has `Drawn[32]`, one `uint64_t` for each row of tiles, one bit for each tile of 16x16 pixels. 640x400 is 40x25 tiles. Buffers of more than 1024x512 pixels are not tracked and count as always changed.
- `Mark(x0, y0, x1, y1)` clips and sets bits. It is called once for each drawn shape, not for each pixel, and costs under 0.3 % of the profile.
- `Copy_To_Window` replaces the full-size `Blit` from `HidPage` to the window. It takes the union of the tiles drawn in both buffers and calls `Copy_Tiles`, which compares two `uint64_t` for each tile row and writes only if they differ. Tiles that really changed go into `Undisplayed[]`.
- `Changed_Rectangles` turns `Undisplayed[]` into rectangles: runs in a row, joined with an equal run above. `Present` hands them to the HAL and returns `false` without any work if nothing changed.
- With the map at rest a picture has about 170 of 1000 tiles to compare and about 14 that changed (counted on a PC, *before* the spread check below).

**Rule for all code that draws:**

| Call | Meaning |
|---|---|
| `Get_Offset()` | address for writing; reports the whole viewport |
| `Get_Pixels()` | address without a report: for reading, or together with `Mark_Drawn` |
| `Mark_Drawn(x0, y0, x1, y1)` | reports an area; `x1`, `y1` are the first pixels outside |

An address from `Get_Offset()` must not be kept for later pictures. The movie player does keep one, so `VQ_Call_Back` in `RA/conquer.cpp` and `TD/conquer.cpp` reports its buffer. This was the one place that the check below found.

**Two safety nets:**

- `-DCHECK_DRAWN` compares the whole picture after each copy and aborts at an unreported change. Run it after every change of drawing code.
- In normal builds each copy also compares one whole row of tiles, the next one each time (`check_row`). A missing report therefore disappears after at most 25 copies. An earlier version compared everything at each 16th copy, which made single pictures slow.

### 6.2 OpenGL in colour index mode (`hal/sdl3/sdl3_x11gl.c`, `sdl3_video.c`)

- The window gets an 8-bit PseudoColor visual that OpenGL can use (`x11gl_choose_visual`, through the SDL hint `SDL_HINT_VIDEO_X11_VISUALID`, before SDL opens the display). The palette goes into the colour map of the window with `XStoreColors`. A change of the palette needs no redrawing.
- `glDrawPixels(GL_COLOR_INDEX, GL_UNSIGNED_BYTE)` reads directly from the frame buffer of the game into the front buffer; `glPixelZoom` enlarges. No conversion, no copy, no X server.
- libGL and libX11 are loaded at run time. If anything is missing, the SDL surface is used.
- `Choose_Gl` draws three pictures each way when the window opens or changes its size, and takes the faster one. `HAL_VIDEO=gl|surface|renderer` overrides that.
- `x11gl_finish` (`glFinish`) at the end of a picture is needed, because the game writes into the same memory right afterwards. With it a call took the same time as with `glFlush`.

`display_bench`, ms per picture:

| | whole picture | scrolling map, 480x384 | 5 areas of 48x48 | 1 area of 48x48 |
|---|---|---|---|---|
| 1x, X11 / OpenGL | 9.7 / 4.6 | 7.1 / 3.6 | 2.2 / 1.9 | 1.0 / 0.5 |
| 1.5x, X11 / OpenGL | 21.8 / 19.6 | 16.0 / 14.2 | 3.0 / 2.2 | 1.1 / 0.5 |
| 2x, X11 / OpenGL | 36.9 / 16.2 | 26.5 / 11.9 | 4.0 / 2.6 | 1.3 / 0.7 |

**1.5x is a special case.** The hardware enlarges only by whole factors, so `Expand_Row_Half` does it on the CPU (`abcd efgh` to `abbc ddef fghh`, 32 bits at a time, big-endian only). It works in strips: 32 lines at a time took 20.4 ms, 64 took 19.0 and 128 took 18.5, because small `glDrawPixels` calls cost their fixed 0.25 ms. The code uses up to 128 lines, whose result still fits into the second-level cache. A variant with 64-bit words was slower.

### 6.3 Merging rectangles (`hal/common/rects.c`)

`hal_merge_rects` joins two rectangles if the surrounding one has fewer pixels than both plus an overhead. The overhead is the fixed cost of a call, as a number of pixels of the frame buffer: 15000 for OpenGL at 1x, a quarter of that at 2x (`Draw_Changes`), and 2000 for the surface. The first number is 0.25 ms at 58 million pixels per second. It was measured on this O2 only, so measure again on other graphics. More than 48 rectangles become one, because comparing all pairs would take longer.

### 6.4 Pointer cache (`hal/common/cursors.c`)

While scrolling the game changes the pointer several times per picture. Each change created a new X pointer (`Make_Cursor`, `X11_CreatePixmapCursor`): 3.5 s of CPU in the profile at 2x, plus the time of the X server. Two changes solve it:

- up to 32 pointers are kept, found by image, scale and colours. Only the colours that the image uses are compared, because water animates the palette all the time;
- `Update_Cursor` sets the pointer once for each picture, not for each request.

Scrolling at 2x went from 11.7 to 4.4 s. Both SDL backends use the cache.

### 6.5 SHA-1 (`RA/sha.cpp`)

The game checks its MIX files with SHA-1 while loading. The original loop chose the function and the constant for each of the 80 steps and moved five variables each time. Now there are four loops of 4 x 5 steps, in which the variables change their roles instead of their values. 5.19 to 2.57 s. `tests/test_tech.cpp` checks the result.

### 6.6 Sprites (`Do_Old_Blit` in `RA/2keyfbuf.cpp`, used by both games)

`Buffer_Frame_To_Page` went from 1279 to 1128 ms:

- Runs of transparent pixels are skipped four at a time, but this is tried **only after a transparent pixel** at an aligned address.
- The fading table is applied once without a loop, since `FadingNum` is nearly always 1. GCC had unrolled that inner loop inside the pixel loop.
- `FadingNum == 0` now selects the variant without fading.

### 6.7 Compiler flags (`cmake/toolchains/irix-n32.cmake`)

Release: `-march=mips3 -mtune=r5000 -fno-schedule-insns -ffp-contract=off -funroll-loops -mno-shared -flto=auto -fno-fat-lto-objects -O3`. Measured apart, in seconds:

| | `-O2` | `-O3 -funroll-loops -mno-shared` | the same with LTO |
|---|---|---|---|
| Window 1x | 10.47 | 10.31 | **9.13** |
| Whole screen 2x | 12.06 | 11.79 | **10.54** |
| Loading | 13.41 | 11.90 | **11.39** |

The columns with and without LTO are means of two runs in each mode, in both orders; `-O2` ran once in each mode. The rows for loading are means over both modes.

CPU time in the profile of the whole script at 1x, by kind of function:

| | without LTO | with LTO |
|---|---|---|
| loops over pixels and data | 10.6 s | 10.9 s |
| other C++ code, nearly all of it the game | 7.2 s | 5.5 s |
| other C functions (SDL, HAL, `SDLLIB`) | 1.0 s | 0.5 s |
| system libraries | 4.7 s | 4.7 s |

LTO inlines the many small functions that live in other source files. It does nothing for the hot loops, whose code is the same. Part of the shift between the first two rows is only inlining across the groups.

## 7. What did not help, so do not try it again without a new reason

| Attempt | Result |
|---|---|
| `-march=mips4` | No difference beyond the noise. Only 0.3 % of the instructions are new ones, nearly all `movn`/`movz`, and none are in SHA-1, `UnVQ_4x4` or `Asm_Interpolate`. The four `madd.d` show that the game has hardly any floating point. |
| Testing for four transparent pixels at every aligned position | Sprites got slower, 1279 to 1503 ms: opaque pixels pay for the test. |
| Textures, 24-bit visuals | Slower than colour index in every case, see section 2. |
| `glPixelZoom` 1.5 | 68 ms instead of 19 ms. |
| Drawing at 1x, then `glCopyPixels` with zoom 2 | 25 ms instead of 16 ms. |
| Copying the scrolled map on the display | *Inferred* to be useless: at 2x a copy of the map takes 13.7 ms, drawing it again 11.9 ms. |

Profile-guided optimisation is ruled out by a decision of the project owner, not by a measurement.

## 8. A fault that was found on the way

`RA/tevent.h` and `RA/taction.h` have unions of a 32-bit value and smaller members (house, speech, flag). On big-endian machines the small members read the wrong bytes, so missions could run differently. It was found because the two pictures of the battle from the O2 differed from those of the PC. The unions now have a layout for each byte order. For similar cases see "Portability" in [CLAUDE.md](../CLAUDE.md).

## 9. Where the time goes now

Whole script in the window at 1x, 21.6 s of CPU:

| Function | ms | % | Part of the script |
|---|---|---|---|
| `SHAEngine::Process_Block` | 2567 | 11.9 | loading |
| `Linear_Blit_To_Linear` with `Copy_To_Window` inlined | 1908 | 8.8 | all |
| `UnVQ_4x4` | 1573 | 7.3 | movies |
| `LCW_Uncompress` | 1179 | 5.5 | about half movies and loading, half sprites |
| `Buffer_Frame_To_Page` | 1140 | 5.3 | mostly sprites |
| `Asm_Interpolate` | 1049 | 4.9 | movies |
| `read` | 933 | 4.3 | loading |
| `memcpy` | 827 | 3.8 | |
| `Decode_IMA_ADPCM` | 640 | 3.0 | sound; the bench backend decodes, but plays nothing |
| `ioctl` | 630 | 2.9 | not examined |

Another 2.9 % fell outside all known code (not examined). The other 39 % are spread over some 460 functions with less than 2 % each.

## 10. What could come next

In the order of the expected gain. Everything here is *untested*.

1. **Keep unpacked sprites.** They are unpacked again on every draw. The original kept them (`UseBigShapeBuffer` in `RA/2keyfram.cpp`); the port switches that off, because the drawing code for it is not written. The buffer also stores flags for each line, so lines without visible pixels can be skipped. Upper limit: the half of `LCW_Uncompress` that is not movies, about 0.6 s of the 10 s while playing.
2. **`-mno-branch-likely`.** The documentation of the toolchain recommends it for Chocolate Doom on MIPS III. It needs only a build and a comparison.
3. **`ioctl`.** Find the caller first. If it is OpenGL, fewer and larger `glDrawPixels` calls could help.
4. **SHA-1** is still the largest single item, but only while loading. Dropping the check would change the behaviour, so ask first.

A change that saves less than 3 % cannot be shown with one run of the script. Use the profile, or several runs in both orders.

## 11. How it was checked

| Check | Result |
|---|---|
| 8 pictures of the bench script from the O2 against those from a PC | identical, byte for byte |
| 55 screenshots of 10 scripts: normal build, `CHECK_DRAWN`, AddressSanitizer, big-endian MIPS under qemu | identical, no errors |
| Window contents read back from the X server against the frame buffer, all modes, 8-bit and 24-bit desktop | no wrong pixel |
| Unit tests on the PC, under qemu and on the O2 | pass; new are `Test_Merge_Rects`, `Test_Cursors` and `Test_Copy_To_Window` |
| Resizing the window during the game, 640x400 to 1264x900 | works |

**Checked later, on 2026-12-31:**

- This version in the iris emulator (Indy, R4400, Newport graphics, 24 bits): window, 1.5x and whole screen, with X11 and with OpenGL, no faults in the picture. The speed says nothing there.
- Tiberian Dawn with the data of the DOS version in 320x200: 15 missions on x86-64, with `CHECK_DRAWN` and the sanitizers, and on big-endian MIPS under qemu, pictures identical.
- Network games of two players, both games: IRIX in the emulator with a PC, the O2 with a PC, the O2 with the emulator ([irix-port-networking.md](irix-port-networking.md)). On the O2 Red Alert needed 33 to 39 % of the processor, Tiberian Dawn (320x200, enlarged twice) about 30 %.
- A window enlarged twice from 320x200 shows wrong lines in the emulator when it is drawn with X11. It is right with OpenGL, and on the O2 with both.
- `Do_Old_Blit` (6.6) had lost a part of the effect of cloaked units when it was translated from assembly: a second table of offsets for the right half of the screen. It was wrong before the optimisation too. It is fixed and has a test (`Test_Predator`).

[hal-port-plan.md](hal-port-plan.md) has the details, in the section "Phases 4 and 5: what was done".

**Not checked:** Tiberian Dawn in 640x400; its sound on IRIX; R10000; graphics other than CRM and Newport; Windows and macOS after these changes (not planned).

## 12. How to work on it

```sh
# the version for measuring; IRIX_GCC_PREFIX must point to the toolchain
scripts/build-sdl3.sh irix <directory with SDL, SDL_net, SDL_mixer>
cmake -Bbuild.irix-bench -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/irix-n32.cmake \
      -DCMAKE_BUILD_TYPE=Release -DHAL_BACKEND=bench -DCMAKE_PREFIX_PATH=$PWD/build.sdl3-irix
cmake --build build.irix-bench -j8 --target rasdl display_bench

# the check for missing reports, on the PC, without a display
cmake -Bbuild.check -DHAL_BACKEND=null -DCMAKE_CXX_FLAGS=-DCHECK_DRAWN
cmake --build build.check -j8 --target rasdl

# a run, in a directory with the program and REDALERT.INI
HAL_SCRIPT=bench.script ./rasdl -SEED1234 -CD<directory with the data>                            # 1x
HAL_FULLSCREEN=1 HAL_SCRIPT=bench.script ./rasdl -SEED1234 -SCALE2 -CD<directory with the data>   # 2x
```

The bench script is not in the repository. This is all of it (`key` takes USB HID codes):

```
0 draw 0
25000 click 320 231
29000 key 40
33000 click 259 231
41000 key 41
45000 key 41
49000 move 240 200
50000 mark skipped
50000 draw 1
60000 mark still
60000 shot 1.bmp
60000 move 240 399
62000 shot 2.bmp
63000 move 0 200
64500 shot 3.bmp
66000 move 240 0
67500 shot 4.bmp
69000 move 479 0
70000 move 639 200
71500 shot 5.bmp
72000 move 240 200
72000 mark scroll
72000 shot 6.bmp
72000 draw 0
73000 key 4
75000 down 100 60
75200 move 300 200
75400 move 470 380
75600 up 470 380
76000 click 80 290
79000 mark skipped
79000 draw 1
84000 shot 7.bmp
89000 mark battle
89000 shot 8.bmp
89000 exit
```

**Traps:**

- Use a complete `REDALERT.INI`, the same one for all runs. Without it the picture counts change (for example 280 / 292 / 280). A valid run prints 280 / 331 / 280.
- Ignore the first run in a new directory. It creates files such as `SNOW_VTX.PAL`.
- Do not log in to the O2 while a run is timed. X programs cannot connect while the login screen is shown.
- `display` in the output is only `hal_video_present`. The copy from `HidPage` is part of the rest. The CPU time does not include the X server, so use the elapsed time to compare OpenGL with X11.
- Pictures taken with `xwd -root` have wrong colours, because they use the colour map of the root window. Take the window itself.
- Whole screen in another resolution: `Open_Fullscreen` moves the mouse into the window, grabs it, and switches off SDL's minimising when the focus is lost. 4Dwm gives the focus to the window under the mouse, so without this the game can lose it at once.
- The two games are separate forks. `RA/2keyfbuf.cpp` and `SDLLIB/` are shared, `conquer.cpp` and most others are not. A change of `hal/sdl3` usually belongs in `hal/sdl2` too.
