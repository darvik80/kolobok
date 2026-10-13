cmake_minimum_required(VERSION 3.20)
project(kolobok)

set(CMAKE_CXX_STANDARD 20)

file(GLOB SRCS_G CONFIGURE_DEPENDS
        ${CMAKE_SOURCE_DIR}/src/*.cpp
        )

if(ANDROID)
    set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384")

    set(TP ${CMAKE_SOURCE_DIR}/third_party)

    set(SDL_SHARED ON CACHE BOOL "" FORCE)
    set(SDL_STATIC OFF CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    add_subdirectory(${TP}/SDL EXCLUDE_FROM_ALL)

    set(SDLIMAGE_VENDORED OFF CACHE BOOL "" FORCE)
    set(SDLIMAGE_BACKEND_STB ON CACHE BOOL "" FORCE)
    set(SDLIMAGE_PNG_LIBPNG OFF CACHE BOOL "" FORCE)
    set(SDLIMAGE_PNG_SAVE OFF CACHE BOOL "" FORCE)
    foreach(fmt AVIF JXL TIF WEBP QOI XCF XPM XV LBM PCX PNM SVG ANI TGA BMP GIF)
        set(SDLIMAGE_${fmt} OFF CACHE BOOL "" FORCE)
    endforeach()
    set(SDLIMAGE_SAMPLES OFF CACHE BOOL "" FORCE)
    add_subdirectory(${TP}/SDL_image EXCLUDE_FROM_ALL)

    set(SDLMIXER_VENDORED OFF CACHE BOOL "" FORCE)
    set(SDLMIXER_VORBISFILE OFF CACHE BOOL "" FORCE)
    set(SDLMIXER_MP3 ON CACHE BOOL "" FORCE)
    set(SDLMIXER_MP3_DRMP3 ON CACHE BOOL "" FORCE)
    set(SDLMIXER_MP3_MPG123 OFF CACHE BOOL "" FORCE)
    foreach(fmt FLAC OPUS MOD MIDI WAVPACK GME)
        set(SDLMIXER_${fmt} OFF CACHE BOOL "" FORCE)
    endforeach()
    add_subdirectory(${TP}/SDL_mixer EXCLUDE_FROM_ALL)

    set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
    add_subdirectory(${TP}/json EXCLUDE_FROM_ALL)

    # the in-tree mixer defines the umbrella alias; the Conan package only exports -static
    set(MIXER_LIB SDL3_mixer::SDL3_mixer)
    add_library(main SHARED ${SRCS_G})
    target_link_libraries(main PRIVATE android log)
    set(GAME_TARGET main)
else()
    find_package(SDL3 REQUIRED)
    find_package(SDL3_image REQUIRED)
    find_package(SDL3_mixer REQUIRED)
    find_package(nlohmann_json REQUIRED)

    add_executable(kolobok ${SRCS_G})
    set(GAME_TARGET kolobok)
    set(MIXER_LIB SDL3_mixer::SDL3_mixer-static)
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
endif()

target_link_libraries(${GAME_TARGET} PRIVATE
    SDL3::SDL3
    SDL3_image::SDL3_image
    ${MIXER_LIB}
    nlohmann_json::nlohmann_json
)
