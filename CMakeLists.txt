cmake_minimum_required(VERSION 3.20)
project(dizzy)

set(CMAKE_CXX_STANDARD 20)

# Find dependencies
find_package(SDL2 REQUIRED)
find_package(SDL2_image REQUIRED)
find_package(SDL2_mixer REQUIRED)
find_package(nlohmann_json REQUIRED)

file(GLOB SRCS_G CONFIGURE_DEPENDS
        ${CMAKE_SOURCE_DIR}/src/*.cpp
        )

add_executable(dizzy ${SRCS_G})

target_link_libraries(${PROJECT_NAME}
    SDL2::SDL2
    SDL2_image::SDL2_image
    SDL2_mixer::SDL2_mixer
    nlohmann_json::nlohmann_json
)

# Copy assets to build directory
add_custom_command(TARGET dizzy POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_SOURCE_DIR}/assets
    $<TARGET_FILE_DIR:dizzy>/assets
)
