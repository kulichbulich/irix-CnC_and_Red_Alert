add_library(sdllib STATIC
    audio.cpp
    auddecode.cpp
    buffer.cpp
    dipthong.cpp
    display.cpp
    drawbuff.cpp
    file.cpp
    font.cpp
    iconcach.cpp
    iff.cpp
    keyboard.cpp
    lcwcomp.cpp
    mem.cpp
    misc.cpp
    mouse.cpp
    netpoll.cpp
    palette.cpp
    playcd.cpp
    shape.cpp
    timer.cpp
    wincomm.cpp
    window.cpp
    wsa.cpp
)
target_include_directories(sdllib PUBLIC ${CMAKE_CURRENT_LIST_DIR}/include)

target_link_libraries(sdllib PUBLIC hal)

# optional serial port support
find_library(LIBSERIALPORT_LIBRARIES serialport)
find_path(LIBSERIALPORT_INCLUDE_DIR libserialport.h)
if (LIBSERIALPORT_LIBRARIES AND LIBSERIALPORT_INCLUDE_DIR)
    message("Found libserialport")
    message("[MODEM NOISES]")

    target_compile_definitions(sdllib PRIVATE LIBSERIALPORT)
    target_include_directories(sdllib PRIVATE ${LIBSERIALPORT_INCLUDE_DIR})
    target_link_libraries(sdllib PRIVATE ${LIBSERIALPORT_LIBRARIES})
endif()
