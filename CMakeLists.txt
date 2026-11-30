cmake_minimum_required(VERSION 3.24)
project(EngineCross LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# O executável e a DLL da SDL3 saem no mesmo diretório.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

include(FetchContent)
find_package(OpenGL REQUIRED)

set(SDL_SHARED ON)
set(SDL_STATIC OFF)
set(SDL_TEST_LIBRARY OFF)
set(GLM_BUILD_LIBRARY OFF)

FetchContent_Declare(SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-3.4.20
    GIT_SHALLOW TRUE
)
FetchContent_Declare(glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 1.0.3
    GIT_SHALLOW TRUE
)
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.92.8-docking
    GIT_SHALLOW TRUE
)
FetchContent_Declare(imguizmo
    GIT_REPOSITORY https://github.com/CedricGuillemet/ImGuizmo.git
    GIT_TAG 1.10
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR src
)
FetchContent_Declare(cgltf
    GIT_REPOSITORY https://github.com/jkuhlmann/cgltf.git
    GIT_TAG v1.15
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(SDL3 glm imgui imguizmo cgltf)

if(MINGW)
    # O windres divide caminhos de inclusão com espaços. O recurso da SDL3
    # usa apenas winresrc.h, fornecido pelo MinGW.
    get_target_property(sdl_include_directories SDL3-shared INCLUDE_DIRECTORIES)
    set_property(TARGET SDL3-shared PROPERTY INCLUDE_DIRECTORIES
        "$<$<NOT:$<COMPILE_LANGUAGE:RC>>:${sdl_include_directories}>")
    get_target_property(sdl_header_directories SDL3_Headers INTERFACE_INCLUDE_DIRECTORIES)
    set_property(TARGET SDL3_Headers PROPERTY INTERFACE_INCLUDE_DIRECTORIES
        "$<$<NOT:$<COMPILE_LANGUAGE:RC>>:${sdl_header_directories}>")
endif()

add_library(imgui STATIC
    "${imgui_SOURCE_DIR}/imgui.cpp"
    "${imgui_SOURCE_DIR}/imgui_draw.cpp"
    "${imgui_SOURCE_DIR}/imgui_tables.cpp"
    "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_opengl2.cpp"
)
target_include_directories(imgui PUBLIC "${imgui_SOURCE_DIR}")
target_link_libraries(imgui PRIVATE SDL3::SDL3 OpenGL::GL)

# Compila o gizmo 3D com a mesma versão do ImGui.
add_library(imguizmo STATIC "${imguizmo_SOURCE_DIR}/src/ImGuizmo.cpp")
target_include_directories(imguizmo PUBLIC "${imguizmo_SOURCE_DIR}/src")
target_link_libraries(imguizmo PUBLIC imgui)

add_library(glad STATIC third_party/glad/src/gl.c)
target_include_directories(glad PUBLIC third_party/glad/include)

add_library(engine_cross_skeleton STATIC src/skeleton.cpp)
target_include_directories(engine_cross_skeleton PUBLIC src)
target_link_libraries(engine_cross_skeleton PUBLIC glm::glm)

add_library(engine_cross_document STATIC
    src/animation.cpp
    src/bone_overlay.cpp
    src/glb_import.cpp
    src/native_rig.cpp
    src/pose_history.cpp
    src/pose_tools.cpp
    src/skinning.cpp
    src/two_bone_ik.cpp
)
target_include_directories(engine_cross_document PRIVATE "${cgltf_SOURCE_DIR}")
target_link_libraries(engine_cross_document PUBLIC engine_cross_skeleton)

add_library(engine_cross_editor STATIC
    src/editor.cpp
    src/fly_camera.cpp
    src/ik_editor.cpp
    src/native_editor.cpp
    src/scene.cpp
    src/viewport_target.cpp
)
target_link_libraries(engine_cross_editor PUBLIC SDL3::SDL3 glm::glm imguizmo glad engine_cross_document)

add_executable(EngineCross src/main.cpp src/benchmark.cpp)
target_compile_definitions(EngineCross PRIVATE $<$<CONFIG:Release>:ENGINE_CROSS_RELEASE>)
target_link_libraries(EngineCross PRIVATE engine_cross_editor)

include(CTest)
if(BUILD_TESTING)
    add_executable(skeleton_tests tests/skeleton_tests.cpp)
    target_link_libraries(skeleton_tests PRIVATE engine_cross_skeleton)
    add_test(NAME skeleton_pose COMMAND skeleton_tests)
    add_executable(glb_tests tests/glb_tests.cpp)
    target_link_libraries(glb_tests PRIVATE engine_cross_document)
    add_test(NAME glb_import COMMAND glb_tests "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/ribbon.glb")
    add_executable(native_rig_tests tests/native_rig_tests.cpp)
    target_link_libraries(native_rig_tests PRIVATE engine_cross_document)
    add_test(NAME native_rig COMMAND native_rig_tests)
    add_executable(two_bone_ik_tests tests/two_bone_ik_tests.cpp)
    target_link_libraries(two_bone_ik_tests PRIVATE engine_cross_document)
    add_test(NAME two_bone_ik COMMAND two_bone_ik_tests)
    add_executable(pose_tools_tests tests/pose_tools_tests.cpp)
    target_link_libraries(pose_tools_tests PRIVATE engine_cross_document)
    add_test(NAME pose_tools COMMAND pose_tools_tests)
    add_executable(editor_integration tests/editor_integration.cpp)
    target_link_libraries(editor_integration PRIVATE engine_cross_editor)
    add_test(NAME editor_integration COMMAND editor_integration
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/ribbon.glb"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/invalid.glb")
    set_tests_properties(editor_integration PROPERTIES LABELS graphics)
endif()
