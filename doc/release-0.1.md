An unofficial port to SGI IRIX 6.5 of the source code that Electronic Arts published for Tiberian Dawn and Red Alert. This is the first release of a modified version; it is not made or endorsed by Electronic Arts.

**You must own the original games**, for example on Steam, or use the discs that Electronic Arts later released as freeware for personal use. The [overview of CNCNZ](https://cncnz.com/features/freeware-classic-command-conquer-games/) has these discs. The data is not part of this release.

**Use [release 0.2](https://github.com/kulichbulich/irix-CnC_and_Red_Alert/releases/tag/0.2) with the freeware discs.** Red Alert of release 0.1 crashes with them, because the expansions are missing there.

### Installing

IRIX unpacks the archive with its own tools, and there is nothing else to install:

```sh
gzcat cnc-ra-irix-0.1.tar.gz | tar xf -
```

Install the game in Steam on a PC, open its directory with *Manage → Browse local files*, and copy these files to IRIX (with FTP in binary mode):

| game | in Steam | files | to | start |
| --- | --- | --- | --- | --- |
| Red Alert | [Command & Conquer Red Alert, Counterstrike and The Aftermath](https://store.steampowered.com/app/2229840/) | `REDALERT.MIX`, `MAIN1.MIX`, `EXPAND.MIX`, `EXPAND2.MIX`, `HIRES1.MIX`, `REDALERT.INI` (480 MB) | `redalert` | `./rasdl -SCALE2` |
| Tiberian Dawn | [Command & Conquer and The Covert Operations](https://store.steampowered.com/app/2229830/) | all `*.MIX`, `CONQUER.INI` | `tiberiandawn` | `./tdsdl -SCALE2` |

- Red Alert also takes `MAIN2.MIX` (Soviet movies), `MAIN3.MIX` (Counterstrike) and `MAIN4.MIX` (The Aftermath). The first start with them shows a black window for up to a minute, while the game unpacks 142 MB.
- Do not mix the data of the two games in one directory: the files have the same names.
- With the data of the DOS version of Tiberian Dawn start `tdsdl-dos` instead of `tdsdl`.

The [README](https://github.com/kulichbulich/irix-CnC_and_Red_Alert/blob/0.1/README.md#sgi-irix) describes every step, the sizes of the picture and what to do if something does not work.

### What works

- campaigns, skirmish, saved games, sound, music and movies
- in a window and on the whole screen; one binary for every machine from MIPS III on
- network games between IRIX and a Linux PC, and between an O2 and the iris emulator ([how to set them up](https://github.com/kulichbulich/irix-CnC_and_Red_Alert/blob/0.1/doc/irix-port-networking.md)); all players need the same version

**Not tried:** Tiberian Dawn with the data from Steam, because we did not have it. `tdsdl` is so far only known to start and to report missing data; the same game was played as `tdsdl-dos` with the data of the DOS version.

### Tested on

| | SGI O2, real hardware | SGI Indy, emulated by [iris](https://github.com/techomancer/iris) |
| --- | --- | --- |
| processor | R5000, 200 MHz | R4400 |
| system | IRIX 6.5.22 | IRIX 6.5.22 |
| desktop | 1280x1024, 8 bits | 1280x1024, 24 bits |
| Red Alert | version from Steam | version from Steam |
| Tiberian Dawn | DOS version | DOS version |

A network game of Red Alert between the O2 and a Linux PC, with four computer players, ran for about four minutes and stayed in step. In the emulator the sound was recorded and checked; on the O2 a player listened to Red Alert and found the sound and the picture in order. Nobody listened to Tiberian Dawn there. Other machines, for example with an R10000, were not tried.

### Checksum

| file | SHA-256 |
| --- | --- |
| `cnc-ra-irix-0.1.tar.gz` | `8dc896e01ce42fc6494903a53b5258a6c557f3124b03dd54ec5cea72326f4706` |

### Rebuilding this release

GCC 16.2.0 from [SGI_Toolchain](https://github.com/kulichbulich/SGI_Toolchain) (16.2.0-3); SDL at `dfa2e49` of the branch `SDL3-irix`, SDL_net at `0616014` and SDL_mixer at `f5926e7` of the branches `irix` in kulichbulich's forks:

```sh
git clone --branch 0.1 https://github.com/kulichbulich/irix-CnC_and_Red_Alert.git
cd irix-CnC_and_Red_Alert
export IRIX_GCC_PREFIX=<directory of the toolchain>
scripts/build-sdl3.sh irix <directory with SDL, SDL_net and SDL_mixer>
scripts/make-release.sh 0.1
```

The branch of SDL was called `irix` when this version was released. The README in the archive and in the tag `0.1` still uses that name; get SDL with this command instead:

```sh
git clone -b SDL3-irix --recurse-submodules https://github.com/kulichbulich/SDL
```

The programs are under the GPL version 3 with additional terms, see `LICENSE.md` in the archive; the source code is the tag `0.1` of this repository. Command & Conquer and Red Alert are trademarks of Electronic Arts Inc.
