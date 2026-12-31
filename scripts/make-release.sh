#!/bin/sh
# Build the release for SGI IRIX: one archive with the programs, the README and
# the licence.
#
#   export IRIX_GCC_PREFIX=<directory of the toolchain>
#   scripts/build-sdl3.sh irix <directory with SDL, SDL_net and SDL_mixer>
#   scripts/make-release.sh <version>
#
# The result is build.release/cnc-ra-irix-<version>.tar.gz and its SHA-256 in
# build.release/SHA256SUMS. The archive holds
#
#   redalert/rasdl          Red Alert in 640x400
#   tiberiandawn/tdsdl      Tiberian Dawn in 640x400, for the data of the Windows version
#   tiberiandawn/tdsdl-dos  Tiberian Dawn in 320x200, for the data of the DOS version
#
# Each game has a directory of its own, because the data files of the two have
# the same names.
#
# SDL3_PREFIX names the SDL3 libraries (default build.sdl3-irix in this tree),
# JOBS sets the number of compile jobs (default 8).
set -e

if [ $# -ne 1 ]; then
    echo "usage: $0 <version>" >&2
    exit 2
fi
name=cnc-ra-irix-$1
root=$(cd "$(dirname "$0")/.." && pwd)
libs=${SDL3_PREFIX:-$root/build.sdl3-irix}
jobs=${JOBS:-8}
out=$root/build.release

if [ ! -f "$libs/lib/libSDL3.a" ]; then
    echo "$0: no SDL3 libraries in $libs, see scripts/build-sdl3.sh" >&2
    exit 2
fi

build() {
    dir=$1
    lores=$2
    shift 2
    cmake -S "$root" -B "$dir" -DCMAKE_TOOLCHAIN_FILE="$root/cmake/toolchains/irix-n32.cmake" \
        -DCMAKE_BUILD_TYPE=Release -DHAL_BACKEND=sdl3 -DLORES="$lores" -DCMAKE_PREFIX_PATH="$libs"
    cmake --build "$dir" -j "$jobs" --target "$@"
}

build "$out/hires" OFF rasdl tdsdl
build "$out/lores" ON tdsdl

strip=$(sed -n 's/^CMAKE_STRIP:[A-Z]*=//p' "$out/hires/CMakeCache.txt")
rm -rf "${out:?}/$name"
mkdir "$out/$name" "$out/$name/redalert" "$out/$name/tiberiandawn"
"$strip" -o "$out/$name/redalert/rasdl" "$out/hires/RA/rasdl"
"$strip" -o "$out/$name/tiberiandawn/tdsdl" "$out/hires/TD/tdsdl"
"$strip" -o "$out/$name/tiberiandawn/tdsdl-dos" "$out/lores/TD/tdsdl"
cp "$root/README.md" "$root/LICENSE.md" "$out/$name"
chmod 755 "$out/$name" "$out/$name"/*/ "$out/$name"/*/*
chmod 644 "$out/$name"/*.md

# ustar: the tar of IRIX does not know the formats of GNU tar
cd "$out"
tar --format=ustar --sort=name --owner=0 --group=0 --numeric-owner -cf - "$name" | gzip -9n > "$name.tar.gz"
sha256sum "$name.tar.gz" > SHA256SUMS
ls -lR "$name"
ls -l "$name.tar.gz"
cat SHA256SUMS
