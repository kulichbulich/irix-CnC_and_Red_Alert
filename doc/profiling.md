# Where the time goes in Red Alert

Measured on 2026-12-28 with `rasdl` at 640x400, GCC 14.3 `-O2`, on a Ryzen 9 9900X with a Radeon RX 9070. Tiberian Dawn could not be measured without its data.

**Summary:** on a PC the Linux version is far from any limit. It uses 1 to 2 % of one CPU core, and about half of that is spent on bringing the finished picture to the screen. The game itself has no single hot spot; the largest avoidable cost is unpacking the same sprites on every draw.

## The Linux version (SDL backend)

A skirmish with 7 computer players, minutes 10 to 11, when most units are on the map, with the whole map visible. The movie is the first Allied briefing. Drawn through OpenGL without a window (`SDL_VIDEODRIVER=offscreen`), so without vertical sync and without a compositor.

| Situation | CPU, one core | pictures per second | CPU per picture, mean | 99 % |
|---|---|---|---|---|
| Battle, camera at rest | 1.2 - 1.5 % | 28 | 0.4 - 0.5 ms | 0.8 - 1.0 ms |
| Battle, camera moving all the time | 1.9 - 2.1 % | 64 - 68 | 0.3 ms | 0.7 - 0.8 ms |
| the same with the software renderer of SDL | 2.4 % | 62 | 0.4 ms | 0.9 ms |
| Movie | 0.7 % | 15.1 | 0.4 ms | 0.7 ms |

The game runs 20 logic frames per second at the default speed, so a frame may take 50 ms. The longest time between two looks at the event queue, that is the longest stall, was 1.4 ms in battle and 2.4 ms in a movie.

Share of the CPU time of the main thread, without called functions:

| | at rest | moving | movie |
|---|---|---|---|
| C library, mostly `memcpy` (texture upload in the driver, `HidPage` to screen) | 23 % | 27 % | 37 % |
| `hal_video_present`: 8-bit picture to 32 bits | 15 % | 21 % | 19 % |
| OpenGL driver | 10 % | 11 % | 11 % |
| SDL | 3 % | 2 % | 2 % |
| `LCW_Uncompress`: sprites, movie data | 4 % | 4 % | 4 % |
| `Buffer_Frame_To_Page`: draws sprites | 3 % | 1 % | |
| `Asm_Interpolate`: enlarges movies | | | 16 % |
| `UnVQ_4x2`: unpacks movie frames | | | 3 % |
| `TechnoClass::AI` with everything it calls | 11 % | 6 % | |

**Found and fixed on the way:** the map scrolled in every pass of the wait loop (`Sync_Delay`), so the speed depended on the refresh rate of the monitor. Without vertical sync the map jumped to its edge, and the game sent several pictures within a fraction of a millisecond. `ScrollClass::AI` now makes at most one step per 12 ms in both games.

## The game alone (null backend)

Without display and driver the game's own work becomes visible. This is the part that matters for a slow machine.

CPU time per 1/15 s in a battle of 30 minutes. The load is highest around minutes 8 to 12, about twice the mean.

| Situation | mean | median | 99 % | 99.9 % | max |
|---|---|---|---|---|---|
| camera at rest | 0.08 ms | 0.06 ms | 0.23 ms | 0.31 ms | 0.9 ms |
| camera moving all the time | 0.16 ms | 0.07 ms | 1.5 ms | 2.8 ms | 5.7 ms |
| movie | 0.05 ms | | | | |

These values were taken before the scrolling was limited, so the second line is an upper bound. They are lower than those of the SDL version also because the CPU is busy all the time and runs at its full clock.

One-off work: program start 36 ms, start of a mission 15 ms, start of a skirmish 8 ms.

With the moving camera, drawing takes 60 % of the time, game logic 24 %, and the rest (input, sidebar, cursor, sound) 16 %.

- **Drawing** (`GScreenClass::Render`): `memcpy`/`memset` 26 %, `Buffer_Frame_To_Page` 21 %, `LCW_Uncompress` 17 %, `Buffer_Draw_Stamp_Clip` 4 %. The sprites are unpacked again on **every** draw.
- **Game logic** (`LogicClass::AI`): spread evenly. The largest are the search for targets, `TechnoClass::Greatest_Threat`, with 13 % including calls, and `Coord_Spillage_List` with 3 %.
- **The rest of `Main_Loop`**: `WWMouseClass::Set_Cursor` 16 %, sidebar gadgets 15 %, sound decoding (IMA ADPCM) 14 %.
- **Movies** (`VQA_Play`): `Asm_Interpolate` 39 %, `LCW_Uncompress` 34 %, `UnVQ_4x2` and `UnVQ_4x4` 16 %.
- **Program start** (`Init_Game`): the SHA-1 check of the encrypted MIX files, `SHAEngine::Process_Block`, 71 %. **Start of a scenario**: the same check 42 %, `Build_Fading_Table` 19 %.

## What could be done

Written before the work on the O2, in the order of the expected gain on a slow machine. Points 1, 3, 4 and a faster SHA-1 are done now; [o2-performance.md](o2-performance.md) has the results.

1. **Show the 8-bit picture without conversion** where the display allows it. Conversion, upload and driver are half of the work of the SDL version.
2. **Keep unpacked sprites.** The original did that (`UseBigShapeBuffer` in `RA/2keyfram.cpp`); the port has it switched off.
3. **Send only the changed rectangles** to the screen.
4. **Do not set an unchanged cursor.** While scrolling, `Set_Cursor` is called again and again with the same picture.
5. **Build with `-DLORES=ON`.** A quarter of the pixels, and movies need no enlarging.
6. **Faster SHA-1**, or no check of the MIX files. Affects only the start.

## How to repeat it

`tests/profile` holds a sampling profiler that needs neither special rights nor changes in the program.

```sh
cmake -Bbuild.prof -DCMAKE_CXX_FLAGS=-fno-omit-frame-pointer -DCMAKE_C_FLAGS=-fno-omit-frame-pointer   # add -DHAL_BACKEND=null for the game alone
cmake --build build.prof -j --target rasdl
gcc -O2 -fPIC -shared -o sampler.so tests/profile/sampler.c -ldl

# SDL backend: play, start the measurement with "kill -USR2 <pid>", end the game normally
SAMPLER_WAIT=1 SAMPLER_OUT=samples.txt LD_PRELOAD=./sampler.so ./rasdl

# null backend: runs on a virtual clock and reads the input from a script,
# with lines like "4000 click 321 279", "1800000 exit"
HAL_SCRIPT=script.txt HAL_LOAD=load.txt SAMPLER_OUT=samples.txt LD_PRELOAD=./sampler.so ./rasdl

tests/profile/report.py rasdl samples.txt
tests/profile/report.py --in GScreenClass::Render rasdl samples.txt     # one phase only
```

`load.txt` lists the virtual time in ms and the CPU time in µs of every 1/15 s. Measure the load without the profiler, which rounds the CPU time to 1 ms.

The battles needed two temporary changes, because an idle player loses after four minutes and sees only a small part of the map: `HouseClass::MPlayer_Defeated` returned at once for the human player, and the map was drawn without the shroud. The frame statistics of the SDL version came from a temporary `LD_PRELOAD` library that also sent the input and passed the first ten minutes quickly.
