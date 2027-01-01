An unofficial port to SGI IRIX 6.5 of the source code that Electronic Arts published for Tiberian Dawn and Red Alert. This is a modified version; it is not made or endorsed by Electronic Arts.

**You must own the original games**, for example on Steam, or use the discs that Electronic Arts later released as freeware for personal use. The [overview of CNCNZ](https://cncnz.com/features/freeware-classic-command-conquer-games/) has these discs. The data is not part of this release.

### What is new

- **Red Alert runs without its expansions.** Release 0.1 crashed at the start of a mission if `EXPAND.MIX` and `EXPAND2.MIX` were missing, as they are on the original discs.
- **No more gaps in the sound.** Release 0.1 kept only 46 ms of sound in store on IRIX. On an O2 that was not enough when a mission started, and music and speech broke up. The new store is four times as large; sounds can start up to 0.2 seconds after their cause.
- **Tiberian Dawn in 640x400 was played on an O2**, with the data of the freeware discs. Release 0.1 had `tdsdl` without a test with data.
- **"Bonus Missions" of Tiberian Dawn** no longer crashes: the button appears only if the data has these missions.
- A script, [`td-disc-data.py`](https://github.com/kulichbulich/irix-CnC_and_Red_Alert/blob/0.2/scripts/td-disc-data.py), collects the data of Tiberian Dawn from the discs.

Changed on 2027-01-01, in a new `cnc-ra-irix-0.2.tar.gz`:

- **Tiberian Dawn no longer hangs without `SCORES.MIX`.** The screen stayed black at the start of a mission if this file with the music was missing.
- **Tiberian Dawn reads `CONQUER.INI` with Unix line ends too.** Lines that were added with `vi` on IRIX had no effect.
- A newer SDL. The speed on an O2 is the same.

In a network game all players need the same version.

### Installing

IRIX unpacks the archive with its own tools, and there is nothing else to install:

```sh
gzcat cnc-ra-irix-0.2.tar.gz | tar xf -
```

Then copy the data of the games to IRIX, with FTP in binary mode.

**From Steam:** install the game on a PC and open its directory with *Manage → Browse local files*.

| game | in Steam | files | to | start |
| --- | --- | --- | --- | --- |
| Red Alert | [Command & Conquer Red Alert, Counterstrike and The Aftermath](https://store.steampowered.com/app/2229840/) | `REDALERT.MIX`, `MAIN1.MIX`, `EXPAND.MIX`, `EXPAND2.MIX`, `HIRES1.MIX`, `REDALERT.INI` (480 MB) | `redalert` | `./rasdl -SCALE2` |
| Tiberian Dawn | [Command & Conquer and The Covert Operations](https://store.steampowered.com/app/2229830/) | all `*.MIX`, `CONQUER.INI` | `tiberiandawn` | `./tdsdl -SCALE2` |

Red Alert also takes `MAIN2.MIX` (Soviet movies), `MAIN3.MIX` (Counterstrike) and `MAIN4.MIX` (The Aftermath). The first start with the last two shows a black window for up to a minute, while the game unpacks 142 MB.

**From the freeware discs:** unpack both discs of a game on a PC.

- Red Alert: `INSTALL/REDALERT.MIX`, `INSTALL/REDALERT.INI` and `MAIN.MIX` of the Allied disc, renamed to `MAIN1.MIX`, and `MAIN.MIX` of the Soviet disc, renamed to `MAIN2.MIX` (980 MB).
- Tiberian Dawn: `python3 td-disc-data.py tiberiandawn <directory of the GDI disc> <directory of the Nod disc>` writes all files into the directory `tiberiandawn` (840 MB).

Do not mix the data of the two games in one directory: the files have the same names. With the data of the DOS version of Tiberian Dawn start `tdsdl-dos` instead of `tdsdl`.

The [README](https://github.com/kulichbulich/irix-CnC_and_Red_Alert/blob/0.2/README.md#sgi-irix) describes every step, the sizes of the picture and what to do if something does not work.

### Tested on

| | SGI O2, real hardware | SGI Indy, emulated by [iris](https://github.com/techomancer/iris) |
| --- | --- | --- |
| processor | R5000, 200 MHz | R4400 |
| system | IRIX 6.5.22 | IRIX 6.5.22 |
| desktop | 1280x1024, 8 bits | 1280x1024, 24 bits |
| Red Alert | freeware discs, version from Steam | freeware discs |
| Tiberian Dawn | freeware discs of the Windows 95 version, DOS version | the same |

The programs of 2027-01-01 were tested on the O2 only: both games, Tiberian Dawn also without `SCORES.MIX` and with the data of the DOS version.

On the O2 a player listened to both games: the sound of Red Alert and the speech of Tiberian Dawn, which had been broken, were in order. Recordings of the output of the O2 show no gaps in music or speech any more. Network games were tried with release 0.1, between the O2 and a Linux PC; the code for them has not changed since. Tiberian Dawn from Steam and other machines were not tried.

The first archive of this release also ran on an O2 with an R10000 (195 MHz, IRIX 6.5.22, 1024x768, 8 bits): both games with the data of the freeware discs, and network games with a Linux PC, which stayed in step. This machine has no working sound hardware, so the sound was not tested there.

### Checksum

| file | SHA-256 |
| --- | --- |
| `cnc-ra-irix-0.2.tar.gz` | `f47c438b12f0bd0b646a1ba289fd4a6295e40eba115fbc247e8f7a46de4a2ac7` |

### Rebuilding this release

GCC 16.2.0 from [SGI_Toolchain](https://github.com/kulichbulich/SGI_Toolchain) (16.2.0-3); SDL at `040a4fe` of the branch `SDL3-irix`, SDL_net at `0616014` and SDL_mixer at `f5926e7` of the branches `irix` in kulichbulich's forks:

```sh
git clone --branch 0.2 https://github.com/kulichbulich/irix-CnC_and_Red_Alert.git
cd irix-CnC_and_Red_Alert
export IRIX_GCC_PREFIX=<directory of the toolchain>
scripts/build-sdl3.sh irix <directory with SDL, SDL_net and SDL_mixer>
scripts/make-release.sh 0.2
```

The programs are under the GPL version 3 with additional terms, see `LICENSE.md` in the archive; the source code is the tag `0.2` of this repository. Command & Conquer and Red Alert are trademarks of Electronic Arts Inc.
