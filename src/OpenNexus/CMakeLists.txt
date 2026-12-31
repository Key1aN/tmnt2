cmake_minimum_required(VERSION 3.26)
if(POLICY CMP0169)
    cmake_policy(SET CMP0169 OLD)
endif()

include(FetchContent)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
set(JSON_Install OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.12.0
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    miniz_src
    GIT_REPOSITORY https://github.com/richgel999/miniz.git
    GIT_TAG 3.0.2
    GIT_SHALLOW TRUE
)

set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-3.2.10
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    imgui_src
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.9
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(nlohmann_json SDL3)

FetchContent_GetProperties(miniz_src)
if(NOT miniz_src_POPULATED)
    FetchContent_Populate(miniz_src)
endif()

set(MINIZ_GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/miniz_gen")
file(MAKE_DIRECTORY "${MINIZ_GEN_DIR}")
file(WRITE "${MINIZ_GEN_DIR}/miniz_export.h" "#ifndef MINIZ_EXPORT_H\n#define MINIZ_EXPORT_H\n#define MINIZ_EXPORT\n#endif\n")

add_library(miniz STATIC
    "${miniz_src_SOURCE_DIR}/miniz.c"
    "${miniz_src_SOURCE_DIR}/miniz_tdef.c"
    "${miniz_src_SOURCE_DIR}/miniz_tinfl.c"
    "${miniz_src_SOURCE_DIR}/miniz_zip.c"
)
target_include_directories(miniz PUBLIC
    "${miniz_src_SOURCE_DIR}"
    "${MINIZ_GEN_DIR}"
)
if(MSVC)
    target_compile_options(miniz PRIVATE /W0)
endif()

FetchContent_GetProperties(imgui_src)
if(NOT imgui_src_POPULATED)
    FetchContent_Populate(imgui_src)
endif()

add_library(imgui STATIC
    "${imgui_src_SOURCE_DIR}/imgui.cpp"
    "${imgui_src_SOURCE_DIR}/imgui_draw.cpp"
    "${imgui_src_SOURCE_DIR}/imgui_tables.cpp"
    "${imgui_src_SOURCE_DIR}/imgui_widgets.cpp"
    "${imgui_src_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp"
    "${imgui_src_SOURCE_DIR}/backends/imgui_impl_sdlrenderer3.cpp"
)
target_include_directories(imgui PUBLIC
    "${imgui_src_SOURCE_DIR}"
    "${imgui_src_SOURCE_DIR}/backends"
)
target_link_libraries(imgui PUBLIC SDL3::SDL3-static)

add_library(opennexus_core STATIC
    Core/Sha256.cpp
    Core/StoragePaths.cpp
    Core/SemVer.cpp
    Mod/ModManifest.cpp
    Mod/ModRegistry.cpp
    Vfs/VirtualFileSystem.cpp
    Modkit/ModkitExporter.cpp
    Assets/AfsExtractor.cpp
    Assets/IsoCabExtractor.cpp
    Assets/RetailUsaInstaller.cpp
    Save/SaveConverter.cpp
    Save/SaveProfileManager.cpp
)
target_include_directories(opennexus_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
)
target_compile_definitions(opennexus_core PUBLIC
    OPENNEXUS_REPO_SCHEMAS_DIR="${CMAKE_SOURCE_DIR}/schemas"
)
target_link_libraries(opennexus_core PUBLIC
    nlohmann_json::nlohmann_json
    miniz
)
if(MSVC)
    target_compile_options(opennexus_core PRIVATE /W4 /utf-8 /EHsc)
    target_compile_definitions(opennexus_core PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
else()
    target_compile_options(opennexus_core PRIVATE -Wall -Wextra)
endif()

add_executable(OpenNexus-Launcher
    Launcher/main.cpp
    Launcher/LauncherApp.cpp
)
target_link_libraries(OpenNexus-Launcher PRIVATE
    opennexus_core
    imgui
    SDL3::SDL3-static
)
if(WIN32)
    set_target_properties(OpenNexus-Launcher PROPERTIES WIN32_EXECUTABLE TRUE)
    target_compile_definitions(OpenNexus-Launcher PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
    if(MSVC)
        target_compile_options(OpenNexus-Launcher PRIVATE /W4 /utf-8 /EHsc)
        target_link_options(OpenNexus-Launcher PRIVATE /ENTRY:mainCRTStartup)
    endif()
endif()

if(BUILD_TESTING)
    enable_testing()
    add_executable(opennexus_tests
        Tests/main_tests.cpp
    )
    target_link_libraries(opennexus_tests PRIVATE opennexus_core)
    if(MSVC)
        target_compile_options(opennexus_tests PRIVATE /W4 /utf-8 /EHsc)
        target_compile_definitions(opennexus_tests PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
    endif()
    add_test(NAME opennexus_unit_tests COMMAND opennexus_tests)
endif()
