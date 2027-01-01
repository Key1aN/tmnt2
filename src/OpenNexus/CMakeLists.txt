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

FetchContent_Declare(
    ogg_src
    GIT_REPOSITORY https://github.com/xiph/ogg.git
    GIT_TAG v1.3.5
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    vorbis_src
    GIT_REPOSITORY https://github.com/xiph/vorbis.git
    GIT_TAG v1.3.7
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

FetchContent_Declare(
    stb_src
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG master
    GIT_SHALLOW TRUE
)

set(LUAU_BUILD_CLI OFF CACHE BOOL "" FORCE)
set(LUAU_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(LUAU_BUILD_WEB OFF CACHE BOOL "" FORCE)
set(LUAU_EXTERN_C OFF CACHE BOOL "" FORCE)
set(LUAU_WERROR OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    luau_src
    GIT_REPOSITORY https://github.com/luau-lang/luau.git
    GIT_TAG 0.751
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    enet_src
    GIT_REPOSITORY https://github.com/lsalzman/enet.git
    GIT_TAG v1.3.18
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    pl_mpeg_src
    GIT_REPOSITORY https://github.com/phoboslab/pl_mpeg.git
    GIT_TAG c871f2be022ece7ef4f64230b4fb8e1fb9eb6023
)

FetchContent_MakeAvailable(nlohmann_json SDL3 luau_src)

FetchContent_GetProperties(pl_mpeg_src)
if(NOT pl_mpeg_src_POPULATED)
    FetchContent_Populate(pl_mpeg_src)
endif()

FetchContent_GetProperties(enet_src)
if(NOT enet_src_POPULATED)
    FetchContent_Populate(enet_src)
endif()

set(ENET_SOURCES
    "${enet_src_SOURCE_DIR}/callbacks.c"
    "${enet_src_SOURCE_DIR}/compress.c"
    "${enet_src_SOURCE_DIR}/host.c"
    "${enet_src_SOURCE_DIR}/list.c"
    "${enet_src_SOURCE_DIR}/packet.c"
    "${enet_src_SOURCE_DIR}/peer.c"
    "${enet_src_SOURCE_DIR}/protocol.c"
)
if(WIN32)
    list(APPEND ENET_SOURCES "${enet_src_SOURCE_DIR}/win32.c")
else()
    list(APPEND ENET_SOURCES "${enet_src_SOURCE_DIR}/unix.c")
endif()
add_library(enet STATIC ${ENET_SOURCES})
target_include_directories(enet PUBLIC "${enet_src_SOURCE_DIR}/include")
if(WIN32)
    target_compile_options(enet PRIVATE /W0)
    target_compile_definitions(enet PRIVATE _WINSOCK_DEPRECATED_NO_WARNINGS)
    target_link_libraries(enet PUBLIC ws2_32 winmm)
else()
    target_compile_options(enet PRIVATE -w)
    target_compile_definitions(enet PRIVATE
        HAS_SOCKLEN_T=1
        HAS_FCNTL=1
        HAS_POLL=1
        HAS_GETADDRINFO=1
        HAS_GETNAMEINFO=1
        HAS_INET_PTON=1
        HAS_INET_NTOP=1
    )
endif()

FetchContent_GetProperties(stb_src)
if(NOT stb_src_POPULATED)
    FetchContent_Populate(stb_src)
endif()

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
else()
    target_compile_options(miniz PRIVATE -w)
endif()

FetchContent_GetProperties(ogg_src)
if(NOT ogg_src_POPULATED)
    FetchContent_Populate(ogg_src)
endif()

set(OGG_GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/ogg_gen")
file(MAKE_DIRECTORY "${OGG_GEN_DIR}/ogg")
file(WRITE "${OGG_GEN_DIR}/ogg/config_types.h"
"#ifndef __CONFIG_TYPES_H__\n"
"#define __CONFIG_TYPES_H__\n"
"#include <stdint.h>\n"
"typedef int16_t  ogg_int16_t;\n"
"typedef uint16_t ogg_uint16_t;\n"
"typedef int32_t  ogg_int32_t;\n"
"typedef uint32_t ogg_uint32_t;\n"
"typedef int64_t  ogg_int64_t;\n"
"typedef uint64_t ogg_uint64_t;\n"
"#endif\n"
)

add_library(ogg STATIC
    "${ogg_src_SOURCE_DIR}/src/bitwise.c"
    "${ogg_src_SOURCE_DIR}/src/framing.c"
)
target_include_directories(ogg PUBLIC
    "${ogg_src_SOURCE_DIR}/include"
    "${OGG_GEN_DIR}"
)
if(MSVC)
    target_compile_options(ogg PRIVATE /W0)
else()
    target_compile_options(ogg PRIVATE -w)
endif()

FetchContent_GetProperties(vorbis_src)
if(NOT vorbis_src_POPULATED)
    FetchContent_Populate(vorbis_src)
endif()

add_library(vorbis STATIC
    "${vorbis_src_SOURCE_DIR}/lib/analysis.c"
    "${vorbis_src_SOURCE_DIR}/lib/bitrate.c"
    "${vorbis_src_SOURCE_DIR}/lib/block.c"
    "${vorbis_src_SOURCE_DIR}/lib/codebook.c"
    "${vorbis_src_SOURCE_DIR}/lib/envelope.c"
    "${vorbis_src_SOURCE_DIR}/lib/floor0.c"
    "${vorbis_src_SOURCE_DIR}/lib/floor1.c"
    "${vorbis_src_SOURCE_DIR}/lib/info.c"
    "${vorbis_src_SOURCE_DIR}/lib/lookup.c"
    "${vorbis_src_SOURCE_DIR}/lib/lpc.c"
    "${vorbis_src_SOURCE_DIR}/lib/lsp.c"
    "${vorbis_src_SOURCE_DIR}/lib/mapping0.c"
    "${vorbis_src_SOURCE_DIR}/lib/mdct.c"
    "${vorbis_src_SOURCE_DIR}/lib/psy.c"
    "${vorbis_src_SOURCE_DIR}/lib/registry.c"
    "${vorbis_src_SOURCE_DIR}/lib/res0.c"
    "${vorbis_src_SOURCE_DIR}/lib/sharedbook.c"
    "${vorbis_src_SOURCE_DIR}/lib/smallft.c"
    "${vorbis_src_SOURCE_DIR}/lib/synthesis.c"
    "${vorbis_src_SOURCE_DIR}/lib/vorbisenc.c"
    "${vorbis_src_SOURCE_DIR}/lib/vorbisfile.c"
    "${vorbis_src_SOURCE_DIR}/lib/window.c"
)
target_include_directories(vorbis PUBLIC
    "${vorbis_src_SOURCE_DIR}/include"
    PRIVATE "${vorbis_src_SOURCE_DIR}/lib"
)
target_link_libraries(vorbis PUBLIC ogg)
if(UNIX)
    target_link_libraries(vorbis PUBLIC m)
endif()
if(MSVC)
    target_compile_options(vorbis PRIVATE /W0)
    target_compile_definitions(vorbis PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(vorbis PRIVATE -w)
endif()

add_library(opennexus_core STATIC
    Core/Sha256.cpp
    Core/StoragePaths.cpp
    Core/SemVer.cpp
    Math/DetMath.cpp
    Compat/RwMathOps.cpp
    Compat/RwCompatCore.cpp
    Compat/RwCompatWorld.cpp
    Compat/RwCompatHAnim.cpp
    Compat/RwCompatRt2d.cpp
    Video/OnxMoviePlayer.cpp
    Mod/ModManifest.cpp
    Mod/ModRegistry.cpp
    Vfs/VirtualFileSystem.cpp
    Modkit/ModkitExporter.cpp
    Assets/AfsExtractor.cpp
    Assets/IsoCabExtractor.cpp
    Assets/WavOggWriter.cpp
    Assets/AudioBankExtractor.cpp
    Assets/SfdRemuxer.cpp
    Assets/RetailUsaInstaller.cpp
    Assets/LpacReader.cpp
    Assets/RwTextureToPng.cpp
    Assets/RwMeshToGlb.cpp
    Assets/UiTimeline.cpp
    Audio/AudioEngine.cpp
    Collision/BvhCollider.cpp
    Render/GraphicsOptions.cpp
    Render/RenderBackend.cpp
    Render/GlRenderBackend.cpp
    Render/GpuRenderBackend.cpp
    Text/FontEngine.cpp
    Save/SaveConverter.cpp
    Save/SaveProfileManager.cpp
    Script/OnxApiReflection.cpp
    Script/LuauRuntime.cpp
    Mod/JsonPatcher.cpp
    Mod/ContentRegistries.cpp
    Mod/ModConfigSchema.cpp
    Mod/ModProfileManager.cpp
    Mod/ModPackager.cpp
    Modkit/ModValidator.cpp
    Modkit/AiContextPack.cpp
    Modkit/AiClientConfigurator.cpp
    Mcp/McpBridgeCore.cpp
    Mcp/McpHttpServer.cpp
    Browser/HttpClient.cpp
    Browser/ModCatalog.cpp
    Browser/UriHandler.cpp
    Studio/FileWatcher.cpp
    Studio/StudioSession.cpp
    Studio/AssetStudioTools.cpp
    LevelBuilder/LevelBuilder.cpp
    Social/AchievementManager.cpp
    Social/DiscordPresence.cpp
    Net/CoopProtocol.cpp
    Net/CoopTransport.cpp
    Converter/LegacyModConverter.cpp
    Assets/RetailEuInstaller.cpp
    Assets/Ps2DvdImporter.cpp
    Android/AndroidPlatform.cpp
)
target_include_directories(opennexus_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${stb_src_SOURCE_DIR}"
    "${pl_mpeg_src_SOURCE_DIR}"
)
target_compile_definitions(opennexus_core PUBLIC
    OPENNEXUS_REPO_SCHEMAS_DIR="${CMAKE_SOURCE_DIR}/schemas"
    OPENNEXUS_REPO_OFFICIAL_MODS_DIR="${CMAKE_SOURCE_DIR}/official_mods"
)
target_link_libraries(opennexus_core PUBLIC
    nlohmann_json::nlohmann_json
    miniz
    ogg
    vorbis
    enet
    Luau.Compiler
    Luau.VM
    SDL3::SDL3-static
)
if(WIN32)
    target_link_libraries(opennexus_core PUBLIC ws2_32 winhttp)
endif()
if(MSVC)
    target_compile_options(opennexus_core PRIVATE /W4 /utf-8 /EHsc /fp:precise)
    target_compile_definitions(opennexus_core PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
else()
    target_compile_options(opennexus_core PRIVATE -Wall -Wextra -ffp-contract=off -fno-fast-math)
endif()

# Dedicated 64-bit RenderWare-free gameplay math verification object.
add_library(opennexus_gamemath64 OBJECT
    "${CMAKE_SOURCE_DIR}/src/Game/System/Utils/MathFunction.cpp"
)
target_include_directories(opennexus_gamemath64 PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/Compat"
    "${CMAKE_SOURCE_DIR}/src"
)
target_compile_definitions(opennexus_gamemath64 PRIVATE
    OPENNEXUS_NO_RWSDK
    TARGET_PC_NONE
)
if(MSVC)
    target_compile_options(opennexus_gamemath64 PRIVATE /W3 /utf-8 /EHsc /fp:precise)
    target_compile_definitions(opennexus_gamemath64 PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
else()
    target_compile_options(opennexus_gamemath64 PRIVATE -ffp-contract=off -fno-fast-math)
endif()

if(ANDROID)
    add_library(OpenNexus SHARED
        Android/android_entry.cpp
    )
    target_link_libraries(OpenNexus PRIVATE
        opennexus_core
        SDL3::SDL3-static
        log
    )
else()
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

    file(GLOB_RECURSE ONX_GAME_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/src/Game/*.cpp"
    )
    list(FILTER ONX_GAME_SOURCES EXCLUDE REGEX "/Game/Sequence/Test/")

    file(GLOB_RECURSE ONX_SYS_COMMON_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/src/System/Common/*.cpp"
    )
    list(FILTER ONX_SYS_COMMON_SOURCES EXCLUDE REGEX "/System/Common/Sound/")

    file(GLOB_RECURSE ONX_SYS_ONX_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/src/System/OpenNexus/*.cpp"
    )

    add_executable(OpenNexus
        Runtime/OnxMain.cpp
        Runtime/OnxRuntime.cpp
        ${ONX_GAME_SOURCES}
        ${ONX_SYS_COMMON_SOURCES}
        ${ONX_SYS_ONX_SOURCES}
    )
    target_include_directories(OpenNexus PRIVATE
        "${CMAKE_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_SOURCE_DIR}/Compat/RwCompat"
        "${CMAKE_CURRENT_SOURCE_DIR}"
    )
    target_compile_definitions(OpenNexus PRIVATE
        TARGET_OPENNEXUS
        OPENNEXUS_NO_RWSDK
    )
    target_link_libraries(OpenNexus PRIVATE
        opennexus_core
        SDL3::SDL3-static
    )
    if(MSVC)
        target_compile_options(OpenNexus PRIVATE /W1 /Zc:strictStrings- /utf-8 /EHsc /fp:precise /Zi)
        target_link_options(OpenNexus PRIVATE /DEBUG)
        target_compile_definitions(OpenNexus PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
    else()
        target_compile_options(OpenNexus PRIVATE -w -fpermissive -ffp-contract=off -fno-fast-math)
    endif()
    target_precompile_headers(OpenNexus PRIVATE "${CMAKE_SOURCE_DIR}/src/Game/pch.hpp")
    set_source_files_properties(
        Runtime/OnxMain.cpp
        Runtime/OnxRuntime.cpp
        ${ONX_SYS_ONX_SOURCES}
        PROPERTIES SKIP_PRECOMPILE_HEADERS TRUE
    )

    add_executable(OpenNexus-Launcher
        Launcher/main.cpp
        Launcher/LauncherApp.cpp
        Studio/StudioDashboardUi.cpp
        LevelBuilder/LevelBuilderUi.cpp
    )
    target_link_libraries(OpenNexus-Launcher PRIVATE
        opennexus_core
        imgui
        SDL3::SDL3-static
    )

    add_executable(opennexus-check
        Tools/opennexus_check_main.cpp
    )
    target_link_libraries(opennexus-check PRIVATE opennexus_core)
    if(MSVC)
        target_compile_options(opennexus-check PRIVATE /W4 /utf-8 /EHsc)
        target_compile_definitions(opennexus-check PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
    endif()

    add_executable(opennexus-mcp
        Tools/opennexus_mcp_main.cpp
    )
    target_link_libraries(opennexus-mcp PRIVATE opennexus_core)
    if(MSVC)
        target_compile_options(opennexus-mcp PRIVATE /W4 /utf-8 /EHsc)
        target_compile_definitions(opennexus-mcp PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
    endif()

    add_executable(opennexus-convert
        Tools/opennexus_convert_main.cpp
    )
    target_link_libraries(opennexus-convert PRIVATE opennexus_core)
    if(MSVC)
        target_compile_options(opennexus-convert PRIVATE /W4 /utf-8 /EHsc)
        target_compile_definitions(opennexus-convert PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
    endif()
    if(WIN32)
        set_target_properties(OpenNexus-Launcher PROPERTIES WIN32_EXECUTABLE TRUE)
        target_compile_definitions(OpenNexus-Launcher PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
        if(MSVC)
            target_compile_options(OpenNexus-Launcher PRIVATE /W4 /utf-8 /EHsc)
            target_link_options(OpenNexus-Launcher PRIVATE /ENTRY:mainCRTStartup)
        endif()
    endif()

    if(BUILD_TESTING)
        add_executable(opennexus_tests
            Tests/main_tests.cpp
            $<TARGET_OBJECTS:opennexus_gamemath64>
        )
        target_include_directories(opennexus_tests PRIVATE
            "${CMAKE_SOURCE_DIR}/src"
        )
        target_compile_definitions(opennexus_tests PRIVATE
            OPENNEXUS_NO_RWSDK
        )
        target_link_libraries(opennexus_tests PRIVATE opennexus_core)
        if(MSVC)
            target_compile_options(opennexus_tests PRIVATE /W4 /utf-8 /EHsc /fp:precise)
            target_compile_definitions(opennexus_tests PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
        else()
            target_compile_options(opennexus_tests PRIVATE -Wall -Wextra -ffp-contract=off -fno-fast-math)
        endif()
        add_test(NAME opennexus_unit_tests COMMAND opennexus_tests)
    endif()
endif()
