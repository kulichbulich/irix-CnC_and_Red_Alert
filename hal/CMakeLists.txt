# Hardware abstraction layer. The backend is selected with HAL_BACKEND.
add_library(hal STATIC
    common/cursors.c
    common/cursors.h
    common/rects.c
    common/rects.h
    common/text.c
    common/wildcard.c
    common/wildcard.h
)
target_include_directories(hal PUBLIC ${CMAKE_CURRENT_LIST_DIR}/include)

if(WIN32)
    target_sources(hal PRIVATE win32/win32_file.c)
else()
    target_sources(hal PRIVATE posix/posix_file.c)
endif()

# The games define WIN32 on every system; the headers of SDL must not see that.
if(MSVC)
    target_compile_options(hal PRIVATE /UWIN32)
else()
    target_compile_options(hal PRIVATE -UWIN32 -Wall -Wextra)
endif()

if(HAL_BACKEND STREQUAL "sdl2")
    target_sources(hal PRIVATE
        sdl2/sdl2_audio.c
        sdl2/sdl2_input.c
        sdl2/sdl2_internal.h
        sdl2/sdl2_time.c
        sdl2/sdl2_video.c
    )

    # Older versions (and those for IRIX) come without a CMake package.
    function(hal_link_sdl package module)
        find_package(${package} QUIET)
        if(TARGET ${package}::${package})
            target_link_libraries(hal PRIVATE ${package}::${package})
        elseif(TARGET ${package}::${package}-static)
            target_link_libraries(hal PRIVATE ${package}::${package}-static)
        else()
            find_package(PkgConfig REQUIRED)
            pkg_check_modules(${package} REQUIRED IMPORTED_TARGET ${module})
            target_link_libraries(hal PRIVATE PkgConfig::${package})
        endif()
    endfunction()

    hal_link_sdl(SDL2_mixer SDL2_mixer)
    if(EMSCRIPTEN)
        # Browsers have no UDP.
        target_sources(hal PRIVATE null/null_net.c)
    else()
        target_sources(hal PRIVATE sdl2/sdl2_net.c)
        hal_link_sdl(SDL2_net SDL2_net)
    endif()
    hal_link_sdl(SDL2 sdl2)
elseif(HAL_BACKEND STREQUAL "sdl3" OR HAL_BACKEND STREQUAL "bench")
    target_sources(hal PRIVATE sdl3/sdl3_internal.h sdl3/sdl3_video.c)
    if(HAL_BACKEND STREQUAL "sdl3")
        target_sources(hal PRIVATE
            sdl3/sdl3_audio.c
            sdl3/sdl3_input.c
            sdl3/sdl3_net.c
            sdl3/sdl3_time.c
        )
    else()
        # The video of sdl3 with the clock, the input and the sound of null.
        target_sources(hal PRIVATE
            bench/bench_video.c
            null/null_audio.c
            null/null_bmp.c
            null/null_input.c
            null/null_internal.h
            null/null_net.c
            null/null_time.c
        )
        set_source_files_properties(sdl3/sdl3_video.c PROPERTIES COMPILE_DEFINITIONS "HAL_BENCH=1")
    endif()

    # OpenGL in colour index mode: only the X server of IRIX has visuals for it.
    if(CMAKE_SYSTEM_NAME STREQUAL "IRIX")
        target_sources(hal PRIVATE sdl3/sdl3_x11gl.c sdl3/sdl3_x11gl.h)
        target_compile_definitions(hal PRIVATE HAL_X11GL=1)
    endif()

    # Shared or static, whichever the package has. The libraries that use SDL3
    # come first, for linkers that read static libraries only once.
    foreach(package SDL3_mixer SDL3_net SDL3)
        find_package(${package} REQUIRED CONFIG)
        if(TARGET ${package}::${package})
            target_link_libraries(hal PRIVATE ${package}::${package})
        elseif(TARGET ${package}::${package}-shared)
            target_link_libraries(hal PRIVATE ${package}::${package}-shared)
        elseif(TARGET ${package}::${package}-static)
            target_link_libraries(hal PRIVATE ${package}::${package}-static)
        else()
            message(FATAL_ERROR "The package ${package} has no library target")
        endif()
    endforeach()

    # A static SDL3 uses threads, but its package does not always say so (the
    # IRIX port names only libm and libaudio).
    set(THREADS_PREFER_PTHREAD_FLAG OFF)
    find_package(Threads)
    if(Threads_FOUND)
        target_link_libraries(hal PRIVATE Threads::Threads)
    endif()
elseif(HAL_BACKEND STREQUAL "null")
    target_sources(hal PRIVATE
        null/null_audio.c
        null/null_bmp.c
        null/null_input.c
        null/null_internal.h
        null/null_net.c
        null/null_time.c
        null/null_video.c
    )
else()
    message(FATAL_ERROR "Unknown HAL_BACKEND '${HAL_BACKEND}', use sdl2, sdl3, null or bench")
endif()
