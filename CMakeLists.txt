cmake_minimum_required(VERSION 3.20)
project(kolobok)

set(CMAKE_CXX_STANDARD 20)

enable_testing()

file(GLOB SRCS_G CONFIGURE_DEPENDS
        ${CMAKE_SOURCE_DIR}/src/*.cpp
        )

if(ANDROID)
    set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384")

    set(TP ${CMAKE_SOURCE_DIR}/third_party)

    set(SDL_SHARED ON CACHE BOOL "" FORCE)
    set(SDL_STATIC OFF CACHE BOOL "" FORCE)
    set(SDL_TEST OFF CACHE BOOL "" FORCE)
    add_subdirectory(${TP}/SDL EXCLUDE_FROM_ALL)

    set(SDL2IMAGE_VENDORED OFF CACHE BOOL "" FORCE)
    set(SDL2IMAGE_BACKEND_STB ON CACHE BOOL "" FORCE)
    foreach(fmt AVIF JXL TIF WEBP QOI XCF XPM XV LBM PCX PNM SVG TGA BMP GIF)
        set(SDL2IMAGE_${fmt} OFF CACHE BOOL "" FORCE)
    endforeach()
    set(SDL2IMAGE_SAMPLES OFF CACHE BOOL "" FORCE)
    add_subdirectory(${TP}/SDL_image EXCLUDE_FROM_ALL)

    set(SDL2MIXER_VENDORED OFF CACHE BOOL "" FORCE)
    set(SDL2MIXER_VORBIS STB CACHE STRING "" FORCE)
    set(SDL2MIXER_MP3 ON CACHE BOOL "" FORCE)
    set(SDL2MIXER_MP3_DRMP3 ON CACHE BOOL "" FORCE)
    set(SDL2MIXER_MP3_MPG123 OFF CACHE BOOL "" FORCE)
    foreach(fmt FLAC OPUS MOD MIDI WAVPACK GME)
        set(SDL2MIXER_${fmt} OFF CACHE BOOL "" FORCE)
    endforeach()
    set(SDL2MIXER_SAMPLES OFF CACHE BOOL "" FORCE)
    add_subdirectory(${TP}/SDL_mixer EXCLUDE_FROM_ALL)

    set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
    add_subdirectory(${TP}/json EXCLUDE_FROM_ALL)

    # sources include <SDL2/SDL_image.h> and <SDL2/SDL_mixer.h>; the subprojects keep them in include/
    set(SHIM ${CMAKE_BINARY_DIR}/sdl2-shim/SDL2)
    file(MAKE_DIRECTORY ${SHIM})
    configure_file(${TP}/SDL_image/include/SDL_image.h ${SHIM}/SDL_image.h COPYONLY)
    configure_file(${TP}/SDL_mixer/include/SDL_mixer.h ${SHIM}/SDL_mixer.h COPYONLY)

    add_library(main SHARED ${SRCS_G})
    target_include_directories(main PRIVATE ${CMAKE_BINARY_DIR}/sdl2-shim)
    target_link_libraries(main PRIVATE android log)
    set(GAME_TARGET main)
else()
    find_package(SDL2 REQUIRED)
    find_package(SDL2_image REQUIRED)
    find_package(SDL2_mixer REQUIRED)
    find_package(nlohmann_json REQUIRED)

    add_executable(kolobok ${SRCS_G})
    set(GAME_TARGET kolobok)
    if(WIN32)
        # SDL renames main() to SDL_main, its WinMain/main lives in SDL2main
        target_link_libraries(kolobok PRIVATE SDL2::SDL2main)
    endif()
    if(MSVC)
        # the sources are UTF-8 without BOM, the Russian literals must stay UTF-8
        target_compile_options(kolobok PRIVATE /utf-8)
    endif()

    # on every build, not only when the game relinks: new art alone must reach the exe too
    add_custom_target(kolobok_assets ALL
        COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/assets
        $<TARGET_FILE_DIR:kolobok>/assets
    )
    add_dependencies(kolobok_assets kolobok)

    # the pad mapping and hot plug, against a virtual SDL gamepad: tools/pad_test.sh
    add_executable(pad_test ${CMAKE_SOURCE_DIR}/tests/pad_test.cpp ${CMAKE_SOURCE_DIR}/src/Gamepad.cpp)
    target_include_directories(pad_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(pad_test PRIVATE SDL2::SDL2)
    if(MSVC)
        target_compile_options(pad_test PRIVATE /utf-8)
    endif()
    add_test(NAME pad_test COMMAND pad_test)
endif()

target_link_libraries(${GAME_TARGET} PRIVATE
    SDL2::SDL2
    SDL2_image::SDL2_image
    SDL2_mixer::SDL2_mixer
    nlohmann_json::nlohmann_json
)
