cmake_minimum_required(VERSION 3.20)
project(kubus LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT UNIX OR APPLE)
    message(FATAL_ERROR "kubus targets Linux only.")
endif()

find_package(Vulkan REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(XCB REQUIRED xcb xcb-keysyms)
find_program(GLSLANG_VALIDATOR glslangValidator REQUIRED)

set(KUBUS_SOURCES
    src/app/main.cpp
    src/app/kubus_app.cpp
    src/render/render_targets.cpp
    src/render/shepard_pipeline.cpp
    src/render/hud_overlay.cpp
    src/world/terrain.cpp
    src/world/world_props.cpp
    src/world/water.cpp
    src/world/bear_mesh.cpp
    src/world/particles.cpp
    src/game/game_state.cpp
    src/game/player_controller.cpp
    src/game/camera_rig.cpp
    src/game/collectibles.cpp
)

add_executable(kubus ${KUBUS_SOURCES})

target_include_directories(kubus PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/external/glm
    ${XCB_INCLUDE_DIRS}
)

target_compile_definitions(kubus PRIVATE
    VK_USE_PLATFORM_XCB_KHR
    GLM_FORCE_RADIANS
    GLM_FORCE_DEPTH_ZERO_TO_ONE
)

target_compile_options(kubus PRIVATE
    -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers
)

target_link_libraries(kubus PRIVATE
    Vulkan::Vulkan
    ${XCB_LIBRARIES}
)

set(SHADER_SRC_DIR "${CMAKE_SOURCE_DIR}/shaders/glsl/kubus")
set(SHADER_OUT_DIR "${CMAKE_BINARY_DIR}/shaders/kubus")
file(MAKE_DIRECTORY "${SHADER_OUT_DIR}")

set(KUBUS_SHADERS
    shadow.vert
    shadow.frag
    scene.vert
    scene.frag
    water.vert
    water.frag
    shepard_composite.vert
    shepard_composite.frag
    hud.vert
    hud.frag
)

set(SPV_OUTPUTS "")
foreach(SHADER_FILE ${KUBUS_SHADERS})
    set(IN_SHADER "${SHADER_SRC_DIR}/${SHADER_FILE}")
    set(OUT_SPV "${SHADER_OUT_DIR}/${SHADER_FILE}.spv")
    add_custom_command(
        OUTPUT "${OUT_SPV}"
        COMMAND "${GLSLANG_VALIDATOR}" -V "${IN_SHADER}" -o "${OUT_SPV}"
        DEPENDS "${IN_SHADER}"
        COMMENT "Compiling shader ${SHADER_FILE} -> SPIR-V"
        VERBATIM
    )
    list(APPEND SPV_OUTPUTS "${OUT_SPV}")
endforeach()

add_custom_target(kubus_shaders ALL DEPENDS ${SPV_OUTPUTS})
add_dependencies(kubus kubus_shaders)
