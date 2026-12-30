cmake_minimum_required(VERSION 3.12)
project(CnCRedAlert)

set(HAL_BACKEND "sdl2" CACHE STRING "Platform backend: sdl2, sdl3, null for a build without display, sound and network, or bench to time the display")
set_property(CACHE HAL_BACKEND PROPERTY STRINGS sdl2 sdl3 null bench)
option(LORES "Build for a 320x200 screen instead of 640x400" OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 99)

if(MSVC)
    add_compile_options(
        /wd4996 # yes, this code is old and uses "unsafe" functions
        /wd4068 /wd4081 # old #pragmas for another compiler
        /wd4661 # missing template definitions, 10000s of these
    )
else()
    # The original compiler had signed characters, let signed integers wrap and
    # did not assume anything about pointers of different types.
    add_compile_options(-fsigned-char -fwrapv -fno-strict-aliasing)
    # operator new of the game objects sets IsActive before the constructor runs,
    # and the code tests it after "delete this". GCC would remove such stores.
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-fno-lifetime-dse>)
    endif()
    # for noise
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-Wno-write-strings>)
    # workarounds
    add_compile_definitions(__cdecl= __far= __stdcall= cdecl= far=)
endif()

add_compile_definitions(WIN32) # hopefully easier than DOS

if(LORES)
    add_compile_definitions(LORES=1)
endif()

enable_testing()

add_subdirectory(hal)
add_subdirectory(port)
add_subdirectory(SDLLIB)
add_subdirectory(WINVQ)

add_subdirectory(RA)
add_subdirectory(TD)
add_subdirectory(tests)
