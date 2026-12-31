# Tests that need neither the data of the games nor a display:
#   ctest --test-dir build --output-on-failure
#   ctest --test-dir build -R sdllib       # one of them
function(add_game_test name)
    add_executable(test_${name} test_${name}.cpp check.h)
    target_link_libraries(test_${name} ${ARGN})
    add_test(NAME ${name} COMMAND test_${name})
endfunction()

add_game_test(hal hal)
add_game_test(sdllib sdllib)
# a window that nobody sees; the names are those of SDL2 and SDL3
set_tests_properties(sdllib PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_VIDEO_DRIVER=dummy")
add_game_test(tech tech)
# the decompression that both games and SDLLIB use
target_sources(test_sdllib PRIVATE ../RA/lcwuncmp.cpp ../RA/2keyfbuf.cpp)
target_sources(test_tech PRIVATE ../RA/lcwuncmp.cpp)
# the INI reader of Tiberian Dawn; its headers are those of the whole game
add_game_test(tdini port sdllib vqa32)
target_sources(test_tdini PRIVATE ../TD/profile.cpp ../TD/support.cpp)
target_compile_definitions(test_tdini PRIVATE PORTABLE=1 TD=1)
target_include_directories(test_tdini PRIVATE ../RA)

# Measures how long the backend takes to display pictures; needs a display.
add_executable(display_bench EXCLUDE_FROM_ALL display_bench.cpp)
target_link_libraries(display_bench hal)
