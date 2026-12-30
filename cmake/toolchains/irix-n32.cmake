# Cross-compile for SGI IRIX 6.5 (MIPS, n32 ABI, big-endian) with GCC.
#
# Compiler and sysroot: https://github.com/kulichbulich/SGI_Toolchain
# Libraries: the IRIX ports of SDL3, SDL3_net and SDL3_mixer, built as static
# libraries by scripts/build-sdl3.sh.
#
#   export IRIX_GCC_PREFIX=<directory of the toolchain>       # or source its env.sh
#   scripts/build-sdl3.sh irix <directory with SDL, SDL_net, SDL_mixer>
#   cmake -Bbuild.irix -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/irix-n32.cmake \
#         -DCMAKE_BUILD_TYPE=Release -DHAL_BACKEND=sdl3 \
#         -DCMAKE_PREFIX_PATH=$PWD/build.sdl3-irix
#   cmake --build build.irix -j8
#
# Use the build type Release for playing: it has the options below that were
# measured on an O2, and link time optimisation.
#
# -DHAL_BACKEND=null needs no libraries.
#
# IRIX_ARCH   mips3 (default): every machine that runs IRIX 6.5
#             mips4: R5000, R8000, R10000 and newer; not on an R4400. The games
#             are not faster with it.
# IRIX_TUNE   r5000 (default): also the best choice for the R10000

set(CMAKE_SYSTEM_NAME IRIX)
set(CMAKE_SYSTEM_VERSION 6.5)
set(CMAKE_SYSTEM_PROCESSOR mips)

# CMake no longer has a Platform/IRIX.cmake
list(PREPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/irix")
list(REMOVE_DUPLICATES CMAKE_MODULE_PATH)

if(NOT IRIX_GCC_PREFIX AND DEFINED ENV{IRIX_GCC_PREFIX})
    set(IRIX_GCC_PREFIX "$ENV{IRIX_GCC_PREFIX}")
endif()
if(IRIX_GCC_PREFIX)
    set(IRIX_GCC_PREFIX "${IRIX_GCC_PREFIX}" CACHE PATH "Directory of the IRIX cross toolchain")
    set(_irix_hints NO_DEFAULT_PATH PATHS "${IRIX_GCC_PREFIX}/bin")
else()
    set(_irix_hints)
endif()
set(IRIX_ARCH "mips3" CACHE STRING "Instruction set: mips3 or mips4")
set(IRIX_TUNE "r5000" CACHE STRING "Processor to schedule for (-mtune)")

# The files of a try_compile() project read this file again
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES IRIX_GCC_PREFIX IRIX_ARCH IRIX_TUNE)

set(_irix_target mips-sgi-irix6n32)
find_program(CMAKE_C_COMPILER NAMES ${_irix_target}-gcc ${_irix_hints})
if(NOT CMAKE_C_COMPILER)
    message(FATAL_ERROR "${_irix_target}-gcc not found. Source env.sh of the toolchain or set IRIX_GCC_PREFIX.")
endif()
find_program(CMAKE_CXX_COMPILER NAMES ${_irix_target}-g++ ${_irix_hints})
find_program(CMAKE_AR NAMES ${_irix_target}-gcc-ar ${_irix_hints})
find_program(CMAKE_RANLIB NAMES ${_irix_target}-gcc-ranlib ${_irix_hints})
find_program(CMAKE_NM NAMES ${_irix_target}-gcc-nm ${_irix_hints})
find_program(CMAKE_STRIP NAMES ${_irix_target}-strip ${_irix_hints})
find_program(CMAKE_OBJCOPY NAMES ${_irix_target}-objcopy ${_irix_hints})
find_program(CMAKE_OBJDUMP NAMES ${_irix_target}-objdump ${_irix_hints})

if(NOT CMAKE_SYSROOT)
    execute_process(
        COMMAND "${CMAKE_C_COMPILER}" -print-sysroot
        OUTPUT_VARIABLE _irix_sysroot
        OUTPUT_STRIP_TRAILING_WHITESPACE)
    get_filename_component(CMAKE_SYSROOT "${_irix_sysroot}" ABSOLUTE)
endif()

# -ffp-contract=off: the same floating point results with every instruction set
set(_irix_flags "-march=${IRIX_ARCH} -mtune=${IRIX_TUNE} -fno-schedule-insns -ffp-contract=off")
set(CMAKE_C_FLAGS_INIT "${_irix_flags}")
set(CMAKE_CXX_FLAGS_INIT "${_irix_flags}")

# For an executable without shared libraries of its own. CMake adds -O3 -DNDEBUG.
set(_irix_release_flags "-funroll-loops -mno-shared -flto=auto -fno-fat-lto-objects")
set(CMAKE_C_FLAGS_RELEASE_INIT "${_irix_release_flags}")
set(CMAKE_CXX_FLAGS_RELEASE_INIT "${_irix_release_flags}")

# The machine has no libraries of GCC.
set(CMAKE_EXE_LINKER_FLAGS_INIT "-static-libstdc++ -static-libgcc")

# Programs come from this machine, everything else from the sysroot or from the
# directories in CMAKE_PREFIX_PATH, which hold the libraries built for IRIX.
list(APPEND CMAKE_FIND_ROOT_PATH ${CMAKE_PREFIX_PATH})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Keep pkg-config from offering the libraries of this machine
if(NOT DEFINED ENV{PKG_CONFIG_LIBDIR})
    set(ENV{PKG_CONFIG_LIBDIR} "${CMAKE_SYSROOT}/usr/lib32/pkgconfig")
endif()
