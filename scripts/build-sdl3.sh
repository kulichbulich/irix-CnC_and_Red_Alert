#!/bin/sh
# Build SDL3, SDL3_net and SDL3_mixer as static libraries for the games.
#
#   scripts/build-sdl3.sh irix <sources> [<prefix>]
#   scripts/build-sdl3.sh host <sources> [<prefix>]
#
# <sources> is a directory with the checkouts SDL, SDL_net and SDL_mixer.
# For IRIX they have to be the forks with the IRIX port from github.com/kulichbulich
# (branch "SDL3-irix" of SDL, "irix" of SDL_net and SDL_mixer), and the cross
# compiler must be in PATH or named by IRIX_GCC_PREFIX.
#
# The libraries go to <prefix>, by default build.sdl3-irix or build.sdl3-host
# in this tree. Give that directory to the build of the games:
#
#   cmake -Bbuild.irix -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/irix-n32.cmake \
#         -DHAL_BACKEND=sdl3 -DCMAKE_PREFIX_PATH=$PWD/build.sdl3-irix
#
# JOBS sets the number of compile jobs (default 8).
set -e

target=$1
sources=$2
root=$(cd "$(dirname "$0")/.." && pwd)
prefix=${3:-$root/build.sdl3-$target}
jobs=${JOBS:-8}

case "$target" in
    irix|host) ;;
    *) echo "usage: $0 irix|host <directory with SDL, SDL_net and SDL_mixer> [<prefix>]" >&2; exit 2 ;;
esac
for name in SDL SDL_net SDL_mixer; do
    if [ ! -f "$sources/$name/CMakeLists.txt" ]; then
        echo "$0: $sources/$name is not a checkout of $name" >&2
        exit 2
    fi
done
sources=$(cd "$sources" && pwd)
mkdir -p "$prefix"
prefix=$(cd "$prefix" && pwd)
work=$prefix/build

sdl=
common="-DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=$prefix -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_PREFIX_PATH=$prefix"
if [ "$target" = irix ]; then
    toolchain=$sources/SDL/build-scripts/cmake-toolchain-irix.cmake
    if [ ! -f "$toolchain" ]; then
        echo "$0: $sources/SDL has no IRIX port (build-scripts/cmake-toolchain-irix.cmake)" >&2
        exit 2
    fi
    # Without it SDL builds too, but with slower loops
    if [ -z "$(ls "$sources/SDL/external/mips-pseudo-simd" 2>/dev/null)" ]; then
        echo "$0: $sources/SDL lacks a submodule, run: git submodule update --init external/mips-pseudo-simd" >&2
        exit 2
    fi
    common="$common -DCMAKE_TOOLCHAIN_FILE=$toolchain"
    # The message window of SDL uses the double buffer extension without asking
    # whether the visual has it. On IRIX it has not, and the program would stop
    # with an X error instead of showing the message.
    sdl="-DSDL_X11_XDBE=OFF"
fi

build() {
    name=$1
    shift
    echo "== $name"
    cmake -S "$sources/$name" -B "$work/$name" $common "$@"
    cmake --build "$work/$name" -j "$jobs"
    cmake --install "$work/$name"
}

build SDL $sdl -DSDL_SHARED=OFF -DSDL_STATIC=ON \
    -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF -DSDL_TEST_LIBRARY=OFF -DSDL_INSTALL_DOCS=OFF

build SDL_net -DBUILD_SHARED_LIBS=OFF -DSDLNET_SAMPLES=OFF

# The games decode their own sound formats and give the mixer plain samples.
build SDL_mixer -DBUILD_SHARED_LIBS=OFF -DSDLMIXER_VENDORED=OFF -DSDLMIXER_DEPS_SHARED=OFF \
    -DSDLMIXER_FLAC_LIBFLAC=OFF -DSDLMIXER_FLAC_DRFLAC=OFF -DSDLMIXER_GME=OFF \
    -DSDLMIXER_MOD_XMP=OFF -DSDLMIXER_MP3_DRMP3=OFF -DSDLMIXER_MP3_MPG123=OFF \
    -DSDLMIXER_MIDI_FLUIDSYNTH=OFF -DSDLMIXER_MIDI_TIMIDITY=OFF -DSDLMIXER_OPUS=OFF \
    -DSDLMIXER_VORBIS_STB=OFF -DSDLMIXER_VORBIS_VORBISFILE=OFF -DSDLMIXER_WAVPACK=OFF

echo "SDL3 libraries for $target are in $prefix"
