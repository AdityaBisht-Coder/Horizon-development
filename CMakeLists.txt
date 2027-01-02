cmake_minimum_required(VERSION 3.20)

if(POLICY CMP0169)
    cmake_policy(SET CMP0169 OLD)
endif()

project(HorizonEngine VERSION 0.39.2 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
include(CTest)

# =====================================
# GLFW
# =====================================

set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
)
FetchContent_MakeAvailable(glfw)

find_package(OpenGL REQUIRED)

# =====================================
# DEAR IMGUI
# =====================================

FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.9b
)
FetchContent_GetProperties(imgui)
if(NOT imgui_POPULATED)
    FetchContent_Populate(imgui)
endif()

add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_link_libraries(imgui PUBLIC glfw OpenGL::GL)

# =====================================
# JOLT PHYSICS (EXPERIMENTAL v0.39.1)
# Pinned official release v5.7.0 (MIT License)
# Exact commit: cf16769bb0ede9c45d57d06068ff0689e9702f5c
# =====================================

option(HORIZON_ENABLE_JOLT "Build experimental Jolt Physics v5.7.0 backend" ON)

# =====================================
# FMOD STUDIO AUDIO BACKEND (OPTIONAL, PHASE 4.2)
# Proprietary middleware - NO SDK headers or runtime binaries are bundled or downloaded.
# See docs/audio/FMOD_LICENSING_REVIEW.md before enabling or redistributing.
# =====================================

option(HORIZON_ENABLE_FMOD "Enable optional FMOD Studio audio backend (requires local FMOD SDK)" OFF)
set(HORIZON_FMOD_SDK_ROOT "" CACHE PATH "Path to locally installed FMOD Studio API SDK root")

add_library(HorizonFmodDeps INTERFACE)
if(HORIZON_ENABLE_FMOD)
    if(NOT WIN32)
        message(FATAL_ERROR "HORIZON_ENABLE_FMOD is currently wired for Windows x64 only. Set HORIZON_ENABLE_FMOD=OFF or add platform rules.")
    endif()
    if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
        message(FATAL_ERROR "HORIZON_ENABLE_FMOD requires a 64-bit (x64) build configuration.")
    endif()
    if(NOT HORIZON_FMOD_SDK_ROOT)
        set(_HORIZON_FMOD_ENV "$ENV{HORIZON_FMOD_SDK_ROOT}")
        if(_HORIZON_FMOD_ENV)
            set(HORIZON_FMOD_SDK_ROOT "${_HORIZON_FMOD_ENV}" CACHE PATH "Path to locally installed FMOD Studio API SDK root" FORCE)
        endif()
    endif()
    if(NOT HORIZON_FMOD_SDK_ROOT OR NOT EXISTS "${HORIZON_FMOD_SDK_ROOT}")
        message(FATAL_ERROR
            "HORIZON_ENABLE_FMOD=ON but HORIZON_FMOD_SDK_ROOT is missing or invalid: '${HORIZON_FMOD_SDK_ROOT}'.\n"
            "Install the FMOD Engine SDK manually from https://www.fmod.com/download and pass:\n"
            "  -DHORIZON_FMOD_SDK_ROOT=\"<path to FMOD Studio API Windows>\"\n"
            "Or build with the default built-in AudioEngine (-DHORIZON_ENABLE_FMOD=OFF)."
        )
    endif()

    set(_FMOD_RESOLVED_ROOT "${HORIZON_FMOD_SDK_ROOT}")
    if(NOT EXISTS "${_FMOD_RESOLVED_ROOT}/api/studio/inc/fmod_studio.hpp" AND
       EXISTS "${_FMOD_RESOLVED_ROOT}/FMOD Studio API Windows/api/studio/inc/fmod_studio.hpp")
        set(_FMOD_RESOLVED_ROOT "${_FMOD_RESOLVED_ROOT}/FMOD Studio API Windows")
    endif()

    set(_FMOD_CORE_INC "${_FMOD_RESOLVED_ROOT}/api/core/inc")
    set(_FMOD_STUDIO_INC "${_FMOD_RESOLVED_ROOT}/api/studio/inc")
    set(_FMOD_CORE_LIB_DIR "${_FMOD_RESOLVED_ROOT}/api/core/lib/x64")
    set(_FMOD_STUDIO_LIB_DIR "${_FMOD_RESOLVED_ROOT}/api/studio/lib/x64")
    set(_FMOD_CORE_LIB_REL "${_FMOD_CORE_LIB_DIR}/fmod_vc.lib")
    set(_FMOD_CORE_LIB_DBG "${_FMOD_CORE_LIB_DIR}/fmodL_vc.lib")
    set(_FMOD_STUDIO_LIB_REL "${_FMOD_STUDIO_LIB_DIR}/fmodstudio_vc.lib")
    set(_FMOD_STUDIO_LIB_DBG "${_FMOD_STUDIO_LIB_DIR}/fmodstudioL_vc.lib")

    foreach(_req IN ITEMS
        "${_FMOD_CORE_INC}/fmod.hpp"
        "${_FMOD_STUDIO_INC}/fmod_studio.hpp"
        "${_FMOD_CORE_LIB_REL}"
        "${_FMOD_STUDIO_LIB_REL}"
    )
        if(NOT EXISTS "${_req}")
            message(FATAL_ERROR "HORIZON_ENABLE_FMOD=ON: required FMOD SDK file missing: ${_req}")
        endif()
    endforeach()

    if(NOT EXISTS "${_FMOD_CORE_LIB_DBG}")
        set(_FMOD_CORE_LIB_DBG "${_FMOD_CORE_LIB_REL}")
    endif()
    if(NOT EXISTS "${_FMOD_STUDIO_LIB_DBG}")
        set(_FMOD_STUDIO_LIB_DBG "${_FMOD_STUDIO_LIB_REL}")
    endif()

    set(_FMOD_VER_LINE "unknown")
    if(EXISTS "${_FMOD_CORE_INC}/fmod_common.h")
        file(STRINGS "${_FMOD_CORE_INC}/fmod_common.h" _FMOD_VER_MATCH REGEX "^#define[ \t]+FMOD_VERSION[ \t]+0x[0-9a-fA-F]+")
        if(_FMOD_VER_MATCH)
            list(GET _FMOD_VER_MATCH 0 _FMOD_VER_LINE)
        endif()
    endif()
    message(STATUS "FMOD Studio backend ENABLED (${_FMOD_VER_LINE}) from ${_FMOD_RESOLVED_ROOT}")
    message(STATUS "FMOD runtime DLLs are NOT copied into the repo/installer (see docs/audio/FMOD_LICENSING_REVIEW.md). Runtime PATH: ${_FMOD_CORE_LIB_DIR};${_FMOD_STUDIO_LIB_DIR}")

    target_compile_definitions(HorizonFmodDeps INTERFACE HORIZON_ENABLE_FMOD=1)
    target_include_directories(HorizonFmodDeps INTERFACE "${_FMOD_CORE_INC}" "${_FMOD_STUDIO_INC}")
    target_link_libraries(HorizonFmodDeps INTERFACE
        $<$<CONFIG:Debug>:${_FMOD_STUDIO_LIB_DBG}>
        $<$<CONFIG:Debug>:${_FMOD_CORE_LIB_DBG}>
        $<$<NOT:$<CONFIG:Debug>>:${_FMOD_STUDIO_LIB_REL}>
        $<$<NOT:$<CONFIG:Debug>>:${_FMOD_CORE_LIB_REL}>
    )
else()
    message(STATUS "FMOD Studio backend DISABLED (default built-in AudioEngine active).")
endif()

if(HORIZON_ENABLE_JOLT)
    set(USE_STATIC_MSVC_RUNTIME_LIBRARY OFF CACHE BOOL "" FORCE)
    set(OVERRIDE_CXX_FLAGS OFF CACHE BOOL "" FORCE)
    set(INTERPROCEDURAL_OPTIMIZATION OFF CACHE BOOL "" FORCE)
    set(ENABLE_ALL_WARNINGS OFF CACHE BOOL "" FORCE)
    set(FLOATING_POINT_EXCEPTIONS_ENABLED OFF CACHE BOOL "" FORCE)
    set(CPP_EXCEPTIONS_ENABLED OFF CACHE BOOL "" FORCE)
    set(CPP_RTTI_ENABLED OFF CACHE BOOL "" FORCE)
    set(DEBUG_RENDERER_IN_DEBUG_AND_RELEASE ON CACHE BOOL "" FORCE)
    set(PROFILER_IN_DEBUG_AND_RELEASE OFF CACHE BOOL "" FORCE)
    set(JPH_USE_DX12 OFF CACHE BOOL "" FORCE)
    set(JPH_USE_VK OFF CACHE BOOL "" FORCE)
    set(JPH_USE_MTL OFF CACHE BOOL "" FORCE)
    set(JPH_USE_CPU_COMPUTE OFF CACHE BOOL "" FORCE)
    set(ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
    set(TARGET_UNIT_TESTS OFF CACHE BOOL "" FORCE)
    set(TARGET_HELLO_WORLD OFF CACHE BOOL "" FORCE)
    set(TARGET_PERFORMANCE_TEST OFF CACHE BOOL "" FORCE)
    set(TARGET_SAMPLES OFF CACHE BOOL "" FORCE)
    set(TARGET_VIEWER OFF CACHE BOOL "" FORCE)

    set(_HORIZON_LOCAL_JOLT "${CMAKE_SOURCE_DIR}/build/_deps/jolt-src")
    if(EXISTS "${_HORIZON_LOCAL_JOLT}/Build/CMakeLists.txt")
        FetchContent_Declare(
            JoltPhysics
            SOURCE_DIR "${_HORIZON_LOCAL_JOLT}"
            SOURCE_SUBDIR Build
        )
    else()
        FetchContent_Declare(
            JoltPhysics
            GIT_REPOSITORY https://github.com/jrouwe/JoltPhysics.git
            GIT_TAG cf16769bb0ede9c45d57d06068ff0689e9702f5c
            SOURCE_SUBDIR Build
        )
    endif()
    FetchContent_MakeAvailable(JoltPhysics)

    add_library(HorizonJolt STATIC
        src/Physics/Jolt/JoltPhysicsBackend.cpp
        src/Physics/Jolt/JoltPhysicsWorld.cpp
        src/Physics/Jolt/JoltVehicle.cpp
        src/Physics/Jolt/JoltPhysicsAdapter.cpp
    )
    target_include_directories(HorizonJolt PUBLIC include PRIVATE "${joltphysics_SOURCE_DIR}")
    target_link_libraries(HorizonJolt PUBLIC Jolt)
    target_compile_definitions(HorizonJolt PUBLIC HORIZON_ENABLE_JOLT=1)
    if(MSVC)
        target_compile_options(HorizonJolt PRIVATE /W4)
    endif()
endif()

# =====================================
# SHARED ENGINE SOURCES (HEADLESS)
# =====================================

set(HORIZON_CORE_SOURCES
    src/Core/Logger.cpp
    src/Core/Profiler.cpp
    src/Core/Benchmark.cpp
    src/Camera/Camera.cpp
    src/Camera/VehicleCameraController.cpp
    src/UI/VehicleHUD.cpp
    src/UI/VehicleHudImGui.cpp
    src/UI/WorldSelectionMenu.cpp
    src/Vehicle/VehicleAssetConfig.cpp
    src/WorldGen/NoiseAndBiomes.cpp
    src/WorldGen/RoadNetwork.cpp
    src/WorldGen/ChunkGenerator.cpp
    src/WorldGen/ProceduralWorldManager.cpp
    src/WorldGen/MapRegistry.cpp
    src/WorldGen/CityMapLoader.cpp
    src/Input/InputMap.cpp
    src/Assets/ObjLoader.cpp
    src/Assets/GltfLoader.cpp
    src/Assets/AssetRegistry.cpp
    src/Assets/AssetManager.cpp
    src/Animation/AnimationSystem.cpp
    src/Animation/VehicleAnimation.cpp
    src/Animation/VehicleLighting.cpp
    src/Editor/EditorHistory.cpp
    src/Editor/EditorLayout.cpp
    src/Editor/EditorPreferences.cpp
    src/Renderer/Texture.cpp
    src/Renderer/EnvironmentSystems.cpp
    src/VFX/VehicleVFX.cpp
    src/Scene/Transform.cpp
    src/Scene/MaterialAsset.cpp
    src/Scene/GameObject.cpp
    src/Scene/World.cpp
    src/Scene/Mesh.cpp
    src/Scene/SceneSerializer.cpp
    src/Scene/SceneStorage.cpp
    src/Scene/Prefab.cpp
    src/Physics/PhysicsWorld.cpp
    src/Physics/VehiclePhysics/VehicleConfig.cpp
    src/Physics/VehiclePhysics/VehicleBody.cpp
    src/Physics/VehiclePhysics/VehicleWheel.cpp
    src/Physics/VehiclePhysics/VehicleSuspension.cpp
    src/Physics/VehiclePhysics/VehicleTire.cpp
    src/Physics/VehiclePhysics/VehicleDrivetrain.cpp
    src/Physics/VehiclePhysics/VehiclePhysics.cpp
    src/Audio/AudioEngine.cpp
    src/Audio/BuiltInAudioBackend.cpp
    src/Audio/FmodAudioBackend.cpp
    src/Audio/AudioBackendFactory.cpp
    src/Audio/VehicleAudio.cpp
    src/Scripting/DotNetHost.cpp
    src/Scripting/ScriptCompiler.cpp
    src/Scripting/ScriptEngine.cpp
    src/Game/PlayableGame.cpp
    src/Project/Project.cpp
    src/Project/BuildPipeline.cpp
)

# =====================================
# HORIZON ENGINE
# =====================================

add_executable(Horizon
    src/main.cpp
    src/Core/Engine.cpp
    src/Editor/EditorTheme.cpp
    src/Editor/Editor.cpp
    src/Editor/ViewportInteraction.cpp
    src/Platform/Window.cpp
    src/Input/Input.cpp
    src/Renderer/Framebuffer.cpp
    src/Renderer/GpuTimer.cpp
    src/Renderer/Shader.cpp
    src/Renderer/Renderer.cpp
    src/VFX/VehicleVfxRenderer.cpp
    external/glad/src/gl.c
    ${HORIZON_CORE_SOURCES}
)

target_include_directories(Horizon PRIVATE include external/glad/include external/stb external/cgltf)
target_link_libraries(Horizon PRIVATE glfw OpenGL::GL imgui)
if(HORIZON_ENABLE_JOLT)
    target_link_libraries(Horizon PRIVATE HorizonJolt)
endif()
target_link_libraries(Horizon PRIVATE HorizonFmodDeps)
if(WIN32)
    target_link_libraries(Horizon PRIVATE winmm shell32 comdlg32 psapi)
else()
    target_link_libraries(Horizon PRIVATE ${CMAKE_DL_LIBS})
endif()
if(MSVC)
    target_compile_options(Horizon PRIVATE /W4)
endif()

# =====================================
# MANAGED C# ASSEMBLIES (ROSLYN CSC)
# =====================================

find_program(ROSLYN_CSC
    NAMES csc.exe csc
    PATHS
        "C:/Program Files (x86)/Microsoft Visual Studio/18/BuildTools/MSBuild/Current/Bin/Roslyn"
        "C:/Program Files/Microsoft Visual Studio/2022/Community/MSBuild/Current/Bin/Roslyn"
        "C:/Program Files/Microsoft Visual Studio/2022/Professional/MSBuild/Current/Bin/Roslyn"
        "C:/Program Files/Microsoft Visual Studio/2022/Enterprise/MSBuild/Current/Bin/Roslyn"
        "C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/MSBuild/Current/Bin/Roslyn"
)

file(GLOB DOTNET_SHARED_DIRS
    "C:/Program Files/dotnet/shared/Microsoft.NETCore.App/8.*"
    "C:/Program Files/dotnet/shared/Microsoft.NETCore.App/9.*"
    "C:/Program Files/dotnet/shared/Microsoft.NETCore.App/10.*"
)
list(SORT DOTNET_SHARED_DIRS ORDER DESCENDING)

set(HORIZON_MANAGED_DIR "${CMAKE_BINARY_DIR}/managed")
set(HORIZON_SCRIPTS_DIR "${CMAKE_BINARY_DIR}/scripts")

if(ROSLYN_CSC AND DOTNET_SHARED_DIRS)
    list(GET DOTNET_SHARED_DIRS 0 DOTNET_REF_DIR)
    message(STATUS "C# Roslyn compiler: ${ROSLYN_CSC}")
    message(STATUS ".NET shared runtime refs: ${DOTNET_REF_DIR}")

    set(DOTNET_CORE_REFS
        "/reference:${DOTNET_REF_DIR}/System.Private.CoreLib.dll"
        "/reference:${DOTNET_REF_DIR}/System.Runtime.dll"
        "/reference:${DOTNET_REF_DIR}/System.Collections.dll"
        "/reference:${DOTNET_REF_DIR}/System.Console.dll"
        "/reference:${DOTNET_REF_DIR}/System.Linq.dll"
        "/reference:${DOTNET_REF_DIR}/System.Runtime.InteropServices.dll"
        "/reference:${DOTNET_REF_DIR}/System.Runtime.Loader.dll"
        "/reference:${DOTNET_REF_DIR}/System.Memory.dll"
        "/reference:${DOTNET_REF_DIR}/System.Threading.dll"
        "/reference:${DOTNET_REF_DIR}/netstandard.dll"
    )

    set(HORIZON_CORE_DLL "${HORIZON_MANAGED_DIR}/Horizon.Core.dll")
    set(HORIZON_RUNTIME_DLL "${HORIZON_MANAGED_DIR}/Horizon.Runtime.dll")
    set(SKYCOLLECTOR_CS_DLL "${HORIZON_SCRIPTS_DIR}/SkyCollectorCS.Scripts.dll")

    add_custom_command(
        OUTPUT "${HORIZON_CORE_DLL}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${HORIZON_MANAGED_DIR}"
        COMMAND "${ROSLYN_CSC}" /target:library /nologo /nostdlib+ /noconfig /optimize+ /nullable:disable
            "/out:${HORIZON_CORE_DLL}"
            ${DOTNET_CORE_REFS}
            "${CMAKE_SOURCE_DIR}/managed/Horizon.Core/Types.cs"
            "${CMAKE_SOURCE_DIR}/managed/Horizon.Core/EngineApi.cs"
            "${CMAKE_SOURCE_DIR}/managed/Horizon.Core/VehicleAnimation.cs"
        DEPENDS
            "${CMAKE_SOURCE_DIR}/managed/Horizon.Core/Types.cs"
            "${CMAKE_SOURCE_DIR}/managed/Horizon.Core/EngineApi.cs"
            "${CMAKE_SOURCE_DIR}/managed/Horizon.Core/VehicleAnimation.cs"
        COMMENT "Compiling C# SDK: Horizon.Core.dll"
        VERBATIM
    )

    add_custom_command(
        OUTPUT "${HORIZON_RUNTIME_DLL}" "${HORIZON_MANAGED_DIR}/Horizon.runtimeconfig.json"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${HORIZON_MANAGED_DIR}"
        COMMAND "${ROSLYN_CSC}" /target:library /nologo /nostdlib+ /noconfig /optimize+ /unsafe+ /nullable:disable
            "/out:${HORIZON_RUNTIME_DLL}"
            ${DOTNET_CORE_REFS}
            "/reference:${HORIZON_CORE_DLL}"
            "${CMAKE_SOURCE_DIR}/managed/Horizon.Runtime/ScriptHost.cs"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/managed/Horizon.runtimeconfig.json"
            "${HORIZON_MANAGED_DIR}/Horizon.runtimeconfig.json"
        DEPENDS
            "${HORIZON_CORE_DLL}"
            "${CMAKE_SOURCE_DIR}/managed/Horizon.Runtime/ScriptHost.cs"
            "${CMAKE_SOURCE_DIR}/managed/Horizon.runtimeconfig.json"
        COMMENT "Compiling C# Runtime Host: Horizon.Runtime.dll"
        VERBATIM
    )

    add_custom_command(
        OUTPUT "${SKYCOLLECTOR_CS_DLL}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${HORIZON_SCRIPTS_DIR}"
        COMMAND "${ROSLYN_CSC}" /target:library /nologo /nostdlib+ /noconfig /optimize+ /nullable:disable
            "/out:${SKYCOLLECTOR_CS_DLL}"
            ${DOTNET_CORE_REFS}
            "/reference:${HORIZON_CORE_DLL}"
            "${CMAKE_SOURCE_DIR}/examples/SkyCollectorCS/GameManager.cs"
            "${CMAKE_SOURCE_DIR}/examples/SkyCollectorCS/PlayerController.cs"
            "${CMAKE_SOURCE_DIR}/examples/SkyCollectorCS/CoinSpinner.cs"
            "${CMAKE_SOURCE_DIR}/examples/SkyCollectorCS/HazardPatrol.cs"
        DEPENDS
            "${HORIZON_CORE_DLL}"
            "${CMAKE_SOURCE_DIR}/examples/SkyCollectorCS/GameManager.cs"
            "${CMAKE_SOURCE_DIR}/examples/SkyCollectorCS/PlayerController.cs"
            "${CMAKE_SOURCE_DIR}/examples/SkyCollectorCS/CoinSpinner.cs"
            "${CMAKE_SOURCE_DIR}/examples/SkyCollectorCS/HazardPatrol.cs"
        COMMENT "Compiling C# Example Game: SkyCollectorCS.Scripts.dll"
        VERBATIM
    )

    add_custom_target(HorizonManaged ALL
        DEPENDS
            "${HORIZON_CORE_DLL}"
            "${HORIZON_RUNTIME_DLL}"
            "${HORIZON_MANAGED_DIR}/Horizon.runtimeconfig.json"
            "${SKYCOLLECTOR_CS_DLL}"
    )
    add_dependencies(Horizon HorizonManaged)
endif()

# =====================================
# INTERACTIVE TESTS (WINDOW / OPENGL)
# =====================================

add_executable(WindowTest tests/WindowTest.cpp src/Platform/Window.cpp)
target_include_directories(WindowTest PRIVATE include)
target_link_libraries(WindowTest PRIVATE glfw OpenGL::GL)

add_executable(ShaderTest tests/ShaderTest.cpp src/Platform/Window.cpp src/Renderer/Shader.cpp external/glad/src/gl.c)
target_include_directories(ShaderTest PRIVATE include external/glad/include)
target_link_libraries(ShaderTest PRIVATE glfw OpenGL::GL)

add_executable(InputTest tests/InputTest.cpp src/Platform/Window.cpp src/Input/Input.cpp)
target_include_directories(InputTest PRIVATE include)
target_link_libraries(InputTest PRIVATE glfw OpenGL::GL)

# =====================================
# AUTOMATED HEADLESS TESTS (CTEST)
# =====================================

add_executable(CameraTest tests/CameraTest.cpp src/Camera/Camera.cpp)
target_include_directories(CameraTest PRIVATE include)

add_executable(ProfilerTest tests/ProfilerTest.cpp src/Core/Profiler.cpp)
target_include_directories(ProfilerTest PRIVATE include)
if(WIN32)
    target_link_libraries(ProfilerTest PRIVATE psapi)
endif()

add_executable(ProfilerAdvancedTest
    tests/ProfilerAdvancedTest.cpp
    src/Core/Profiler.cpp
    src/Core/Benchmark.cpp
    src/Editor/EditorPreferences.cpp
)
target_include_directories(ProfilerAdvancedTest PRIVATE include)
if(WIN32)
    target_link_libraries(ProfilerAdvancedTest PRIVATE psapi)
endif()

add_executable(SceneSerializerTest
    tests/SceneSerializerTest.cpp
    src/Assets/ObjLoader.cpp
    src/Assets/GltfLoader.cpp
    src/Assets/AssetRegistry.cpp
    src/Assets/AssetManager.cpp
    src/Renderer/Texture.cpp
    src/Renderer/EnvironmentSystems.cpp
    src/Core/Logger.cpp
    src/Scene/Transform.cpp
    src/Scene/MaterialAsset.cpp
    src/Scene/GameObject.cpp
    src/Scene/World.cpp
    src/Scene/Mesh.cpp
    src/Scene/SceneSerializer.cpp
    external/glad/src/gl.c
)
target_include_directories(SceneSerializerTest PRIVATE include external/glad/include external/stb external/cgltf)
target_link_libraries(SceneSerializerTest PRIVATE OpenGL::GL)

add_executable(SceneStorageTest tests/SceneStorageTest.cpp src/Scene/SceneStorage.cpp)
target_include_directories(SceneStorageTest PRIVATE include)

add_executable(MathTest tests/MathTest.cpp)
target_include_directories(MathTest PRIVATE include)

add_executable(AssetsTest
    tests/AssetsTest.cpp
    src/Scene/Mesh.cpp
    src/Scene/Transform.cpp
    src/Scene/MaterialAsset.cpp
    src/Scene/GameObject.cpp
    src/Scene/World.cpp
    src/Assets/ObjLoader.cpp
    src/Assets/GltfLoader.cpp
    src/Assets/AssetRegistry.cpp
    src/Renderer/Texture.cpp
    src/Renderer/EnvironmentSystems.cpp
    src/Assets/AssetManager.cpp
    src/Core/Logger.cpp
    external/glad/src/gl.c
)
target_include_directories(AssetsTest PRIVATE include external/glad/include external/stb external/cgltf)
target_link_libraries(AssetsTest PRIVATE OpenGL::GL)

add_executable(PhysicsTest
    tests/PhysicsTest.cpp
    src/Scene/Transform.cpp
    src/Scene/GameObject.cpp
    src/Scene/World.cpp
    src/Scene/Mesh.cpp
    src/Renderer/EnvironmentSystems.cpp
    src/Physics/PhysicsWorld.cpp
)
target_include_directories(PhysicsTest PRIVATE include)

add_executable(AudioTest tests/AudioTest.cpp src/Audio/AudioEngine.cpp)
target_include_directories(AudioTest PRIVATE include)
if(WIN32)
    target_link_libraries(AudioTest PRIVATE winmm)
endif()

add_executable(WorldAndGameTest tests/WorldAndGameTest.cpp external/glad/src/gl.c ${HORIZON_CORE_SOURCES})
target_include_directories(WorldAndGameTest PRIVATE include external/glad/include external/stb external/cgltf)
target_link_libraries(WorldAndGameTest PRIVATE OpenGL::GL imgui)
if(HORIZON_ENABLE_JOLT)
    target_link_libraries(WorldAndGameTest PRIVATE HorizonJolt)
endif()
if(WIN32)
    target_link_libraries(WorldAndGameTest PRIVATE winmm psapi)
endif()

add_executable(ViewportInteractionTest
    tests/ViewportInteractionTest.cpp
    src/Editor/ViewportInteraction.cpp
    src/Editor/EditorHistory.cpp
    src/Camera/Camera.cpp
    src/Scene/Transform.cpp
    src/Scene/GameObject.cpp
    src/Scene/World.cpp
    src/Scene/Mesh.cpp
    src/Renderer/EnvironmentSystems.cpp
)
target_include_directories(ViewportInteractionTest PRIVATE include external/glad/include)

add_executable(EditorStabilityTest
    tests/EditorStabilityTest.cpp
    src/Editor/EditorHistory.cpp
    src/Scene/Transform.cpp
    src/Scene/GameObject.cpp
    src/Scene/World.cpp
    src/Scene/Mesh.cpp
    src/Renderer/EnvironmentSystems.cpp
)
target_include_directories(EditorStabilityTest PRIVATE include)

add_executable(EditorRefinementTest
    tests/EditorRefinementTest.cpp
    src/Editor/EditorHistory.cpp
    src/Editor/EditorLayout.cpp
    src/Editor/EditorPreferences.cpp
    src/Scene/Transform.cpp
    src/Scene/MaterialAsset.cpp
    src/Scene/GameObject.cpp
    src/Scene/World.cpp
    src/Scene/Mesh.cpp
    src/Scene/SceneSerializer.cpp
    src/Assets/AssetRegistry.cpp
    src/Assets/AssetManager.cpp
    src/Assets/ObjLoader.cpp
    src/Assets/GltfLoader.cpp
    src/Renderer/Texture.cpp
    src/Renderer/EnvironmentSystems.cpp
    src/Core/Logger.cpp
    external/glad/src/gl.c
)
target_include_directories(EditorRefinementTest PRIVATE include external/glad/include external/stb external/cgltf)
target_link_libraries(EditorRefinementTest PRIVATE OpenGL::GL)

add_executable(AssetPipelineTest
    tests/AssetPipelineTest.cpp
    src/Assets/AssetRegistry.cpp
    src/Assets/AssetManager.cpp
    src/Assets/ObjLoader.cpp
    src/Assets/GltfLoader.cpp
    src/Renderer/Texture.cpp
    src/Renderer/EnvironmentSystems.cpp
    src/VFX/VehicleVFX.cpp
    src/Scene/Transform.cpp
    src/Scene/MaterialAsset.cpp
    src/Scene/GameObject.cpp
    src/Scene/World.cpp
    src/Scene/Mesh.cpp
    src/Scene/SceneSerializer.cpp
    src/Core/Logger.cpp
    external/glad/src/gl.c
)
target_include_directories(AssetPipelineTest PRIVATE include external/glad/include external/stb external/cgltf)
target_link_libraries(AssetPipelineTest PRIVATE OpenGL::GL)

add_executable(MaterialAssetTest
    tests/MaterialAssetTest.cpp
    src/Scene/MaterialAsset.cpp
    src/Scene/Transform.cpp
    src/Scene/GameObject.cpp
    src/Scene/World.cpp
    src/Scene/Mesh.cpp
    src/Scene/SceneSerializer.cpp
    src/Assets/AssetRegistry.cpp
    src/Assets/AssetManager.cpp
    src/Assets/ObjLoader.cpp
    src/Assets/GltfLoader.cpp
    src/Renderer/Texture.cpp
    src/Renderer/EnvironmentSystems.cpp
    src/Editor/EditorHistory.cpp
    src/Core/Logger.cpp
    external/glad/src/gl.c
)
target_include_directories(MaterialAssetTest PRIVATE include external/glad/include external/stb external/cgltf)
target_link_libraries(MaterialAssetTest PRIVATE OpenGL::GL)

if(ROSLYN_CSC AND DOTNET_SHARED_DIRS)
    add_executable(ScriptingTest tests/ScriptingTest.cpp external/glad/src/gl.c ${HORIZON_CORE_SOURCES})
    target_include_directories(ScriptingTest PRIVATE include external/glad/include external/stb external/cgltf)
    target_link_libraries(ScriptingTest PRIVATE OpenGL::GL imgui)
    if(HORIZON_ENABLE_JOLT)
        target_link_libraries(ScriptingTest PRIVATE HorizonJolt)
    endif()
    if(WIN32)
        target_link_libraries(ScriptingTest PRIVATE winmm psapi)
    endif()
    add_dependencies(ScriptingTest HorizonManaged)
    target_compile_definitions(ScriptingTest PRIVATE
        HORIZON_MANAGED_DIR="${HORIZON_MANAGED_DIR}"
        HORIZON_SCRIPTS_DIR="${HORIZON_SCRIPTS_DIR}"
    )
    if(MSVC)
        target_compile_options(ScriptingTest PRIVATE /W4)
    endif()
else()
    message(STATUS "ScriptingTest skipped: Roslyn csc or .NET 8+ shared runtime not found.")
endif()

add_executable(ProjectOpenHotfixTest tests/ProjectOpenHotfixTest.cpp external/glad/src/gl.c ${HORIZON_CORE_SOURCES})
target_include_directories(ProjectOpenHotfixTest PRIVATE include external/glad/include external/stb external/cgltf)
target_link_libraries(ProjectOpenHotfixTest PRIVATE OpenGL::GL imgui)
if(HORIZON_ENABLE_JOLT)
    target_link_libraries(ProjectOpenHotfixTest PRIVATE HorizonJolt)
endif()
if(WIN32)
    target_link_libraries(ProjectOpenHotfixTest PRIVATE winmm psapi)
endif()

add_executable(StabilityV37Test tests/StabilityV37Test.cpp external/glad/src/gl.c ${HORIZON_CORE_SOURCES})
target_include_directories(StabilityV37Test PRIVATE include external/glad/include external/stb external/cgltf)
target_link_libraries(StabilityV37Test PRIVATE OpenGL::GL imgui)
if(HORIZON_ENABLE_JOLT)
    target_link_libraries(StabilityV37Test PRIVATE HorizonJolt)
endif()
if(WIN32)
    target_link_libraries(StabilityV37Test PRIVATE winmm psapi)
endif()

add_executable(ProjectAndSystemsTest tests/ProjectAndSystemsTest.cpp external/glad/src/gl.c ${HORIZON_CORE_SOURCES})
target_include_directories(ProjectAndSystemsTest PRIVATE include external/glad/include external/stb external/cgltf)
target_link_libraries(ProjectAndSystemsTest PRIVATE OpenGL::GL imgui)
if(HORIZON_ENABLE_JOLT)
    target_link_libraries(ProjectAndSystemsTest PRIVATE HorizonJolt)
endif()
if(WIN32)
    target_link_libraries(ProjectAndSystemsTest PRIVATE winmm psapi)
endif()
if(TARGET HorizonManaged)
    add_dependencies(ProjectAndSystemsTest HorizonManaged)
endif()
target_compile_definitions(ProjectAndSystemsTest PRIVATE
    HORIZON_BUILD_DIR="${CMAKE_BINARY_DIR}"
)

if(MSVC)
    foreach(t
        CameraTest ProfilerTest ProfilerAdvancedTest StabilityV37Test ProjectOpenHotfixTest SceneSerializerTest SceneStorageTest MathTest
        AssetsTest PhysicsTest AudioTest WorldAndGameTest ProjectAndSystemsTest
        EditorStabilityTest AssetPipelineTest ViewportInteractionTest EditorRefinementTest MaterialAssetTest
    )
        target_compile_options(${t} PRIVATE /W4)
    endforeach()
endif()

if(BUILD_TESTING)
    add_test(NAME CameraTest COMMAND CameraTest)
    add_test(NAME ProfilerTest COMMAND ProfilerTest)
    add_test(NAME ProfilerAdvancedTest COMMAND ProfilerAdvancedTest)
    add_test(NAME StabilityV37Test COMMAND StabilityV37Test)
    add_test(NAME ProjectOpenHotfixTest COMMAND ProjectOpenHotfixTest)

add_executable(GltfV372Test
    tests/GltfV372Test.cpp
    src/Assets/ObjLoader.cpp
    src/Assets/GltfLoader.cpp
    src/Assets/AssetRegistry.cpp
    src/Assets/AssetManager.cpp
    src/Renderer/Texture.cpp
    src/Renderer/EnvironmentSystems.cpp
    src/Core/Logger.cpp
    src/Scene/Transform.cpp
    src/Scene/MaterialAsset.cpp
    src/Scene/GameObject.cpp
    src/Scene/World.cpp
    src/Scene/Mesh.cpp
    src/Scene/SceneSerializer.cpp
    external/glad/src/gl.c
)
target_include_directories(GltfV372Test PRIVATE include external/glad/include external/stb external/cgltf)
target_link_libraries(GltfV372Test PRIVATE OpenGL::GL)
if(MSVC)
    target_compile_options(GltfV372Test PRIVATE /W4)
endif()
add_test(NAME GltfV372Test COMMAND GltfV372Test)

add_executable(AnimationAndCameraV373Test
    tests/AnimationAndCameraV373Test.cpp
    external/glad/src/gl.c
    ${HORIZON_CORE_SOURCES}
)
target_include_directories(AnimationAndCameraV373Test PRIVATE include external/glad/include external/stb external/cgltf)
target_link_libraries(AnimationAndCameraV373Test PRIVATE OpenGL::GL imgui)
if(HORIZON_ENABLE_JOLT)
    target_link_libraries(AnimationAndCameraV373Test PRIVATE HorizonJolt)
endif()
if(WIN32)
    target_link_libraries(AnimationAndCameraV373Test PRIVATE winmm psapi)
endif()
if(TARGET HorizonManaged)
    add_dependencies(AnimationAndCameraV373Test HorizonManaged)
    target_compile_definitions(AnimationAndCameraV373Test PRIVATE
        HORIZON_MANAGED_DIR="${HORIZON_MANAGED_DIR}"
        HORIZON_ROSLYN_CSC="${ROSLYN_CSC}"
    )
endif()
if(MSVC)
    target_compile_options(AnimationAndCameraV373Test PRIVATE /W4)
endif()
add_test(NAME AnimationAndCameraV373Test COMMAND AnimationAndCameraV373Test)

add_executable(VehicleAnimationTest
    tests/VehicleAnimationTest.cpp
    src/Animation/AnimationSystem.cpp
    src/Animation/VehicleAnimation.cpp
    src/Animation/VehicleLighting.cpp
    src/Assets/GltfLoader.cpp
    src/Renderer/Texture.cpp
    src/Scene/Transform.cpp
    src/Scene/GameObject.cpp
    src/Scene/World.cpp
    src/Scene/Mesh.cpp
    src/Renderer/EnvironmentSystems.cpp
    external/glad/src/gl.c
)
target_include_directories(VehicleAnimationTest PRIVATE include external/glad/include external/stb external/cgltf)
target_link_libraries(VehicleAnimationTest PRIVATE OpenGL::GL)
if(MSVC)
    target_compile_options(VehicleAnimationTest PRIVATE /W4)
endif()
add_test(NAME VehicleAnimationTest COMMAND VehicleAnimationTest)

add_executable(AudioAndMemoryV374Test
    tests/AudioAndMemoryV374Test.cpp
    src/Audio/AudioEngine.cpp
    src/Audio/BuiltInAudioBackend.cpp
    src/Audio/FmodAudioBackend.cpp
    src/Audio/AudioBackendFactory.cpp
    src/Audio/VehicleAudio.cpp
    src/Scene/Mesh.cpp
    src/Renderer/Texture.cpp
    external/glad/src/gl.c
)
target_include_directories(AudioAndMemoryV374Test PRIVATE include external/glad/include external/stb)
target_link_libraries(AudioAndMemoryV374Test PRIVATE OpenGL::GL)
if(WIN32)
    target_link_libraries(AudioAndMemoryV374Test PRIVATE winmm mfplat mfreadwrite mfuuid ole32)
endif()
if(MSVC)
    target_compile_options(AudioAndMemoryV374Test PRIVATE /W4)
endif()
add_test(NAME AudioAndMemoryV374Test COMMAND AudioAndMemoryV374Test)

add_executable(EnvV375Test
    tests/EnvV375Test.cpp
    src/Renderer/Texture.cpp
    src/Assets/AssetRegistry.cpp
    external/glad/src/gl.c
)
target_include_directories(EnvV375Test PRIVATE include external/glad/include external/stb)
target_link_libraries(EnvV375Test PRIVATE OpenGL::GL)
if(MSVC)
    target_compile_options(EnvV375Test PRIVATE /W4)
endif()
add_test(NAME EnvV375Test COMMAND EnvV375Test)

add_executable(RenderingV380Test
    tests/RenderingV380Test.cpp
    src/Renderer/EnvironmentSystems.cpp
    src/Scene/Transform.cpp
    src/Scene/GameObject.cpp
    src/Scene/World.cpp
    src/Scene/Mesh.cpp
)
target_include_directories(RenderingV380Test PRIVATE include)
if(MSVC)
    target_compile_options(RenderingV380Test PRIVATE /W4)
endif()
add_test(NAME RenderingV380Test COMMAND RenderingV380Test)

add_executable(VehiclePhysicsV390Test
    tests/VehiclePhysicsV390Test.cpp
    src/Physics/PhysicsWorld.cpp
    src/Physics/VehiclePhysics/VehicleConfig.cpp
    src/Physics/VehiclePhysics/VehicleBody.cpp
    src/Physics/VehiclePhysics/VehicleWheel.cpp
    src/Physics/VehiclePhysics/VehicleSuspension.cpp
    src/Physics/VehiclePhysics/VehicleTire.cpp
    src/Physics/VehiclePhysics/VehicleDrivetrain.cpp
    src/Physics/VehiclePhysics/VehiclePhysics.cpp
    src/Animation/AnimationSystem.cpp
    src/Animation/VehicleAnimation.cpp
    src/Animation/VehicleLighting.cpp
    src/Assets/GltfLoader.cpp
    src/Renderer/Texture.cpp
    src/Renderer/EnvironmentSystems.cpp
    src/VFX/VehicleVFX.cpp
    src/Scene/Transform.cpp
    src/Scene/GameObject.cpp
    src/Scene/World.cpp
    src/Scene/Mesh.cpp
    external/glad/src/gl.c
)
target_include_directories(VehiclePhysicsV390Test PRIVATE include external/glad/include external/stb external/cgltf)
target_link_libraries(VehiclePhysicsV390Test PRIVATE OpenGL::GL)
if(MSVC)
    target_compile_options(VehiclePhysicsV390Test PRIVATE /W4)
endif()
add_test(NAME VehiclePhysicsV390Test COMMAND VehiclePhysicsV390Test)

if(HORIZON_ENABLE_JOLT)
    add_executable(JoltPhysicsTest
        tests/Physics/Jolt/JoltPhysicsTest.cpp
        src/Physics/PhysicsWorld.cpp
        src/Physics/VehiclePhysics/VehicleConfig.cpp
        src/Physics/VehiclePhysics/VehicleBody.cpp
        src/Physics/VehiclePhysics/VehicleWheel.cpp
        src/Physics/VehiclePhysics/VehicleSuspension.cpp
        src/Physics/VehiclePhysics/VehicleTire.cpp
        src/Physics/VehiclePhysics/VehicleDrivetrain.cpp
        src/Physics/VehiclePhysics/VehiclePhysics.cpp
        src/Animation/AnimationSystem.cpp
    src/Animation/VehicleAnimation.cpp
    src/Animation/VehicleLighting.cpp
        src/Assets/GltfLoader.cpp
        src/Renderer/Texture.cpp
        src/Renderer/EnvironmentSystems.cpp
        src/Scene/Transform.cpp
        src/Scene/GameObject.cpp
        src/Scene/World.cpp
        src/Scene/Mesh.cpp
        external/glad/src/gl.c
    )
    target_include_directories(JoltPhysicsTest PRIVATE include external/glad/include external/stb external/cgltf)
    target_link_libraries(JoltPhysicsTest PRIVATE HorizonJolt OpenGL::GL)
    if(MSVC)
        target_compile_options(JoltPhysicsTest PRIVATE /W4)
    endif()
    add_test(NAME JoltPhysicsTest COMMAND JoltPhysicsTest)

    add_executable(JoltRuntimeTest
        tests/Physics/Jolt/JoltRuntimeTest.cpp
        external/glad/src/gl.c
        ${HORIZON_CORE_SOURCES}
    )
    target_include_directories(JoltRuntimeTest PRIVATE include external/glad/include external/stb external/cgltf)
    target_link_libraries(JoltRuntimeTest PRIVATE HorizonJolt OpenGL::GL imgui)
    if(WIN32)
        target_link_libraries(JoltRuntimeTest PRIVATE winmm psapi)
    endif()
    if(MSVC)
        target_compile_options(JoltRuntimeTest PRIVATE /W4)
    endif()
    add_test(NAME JoltRuntimeTest COMMAND JoltRuntimeTest)

    add_executable(JoltTractionTest
        tests/Physics/Jolt/JoltTractionTest.cpp
        src/Physics/PhysicsWorld.cpp
        src/Physics/VehiclePhysics/VehicleConfig.cpp
        src/Physics/VehiclePhysics/VehicleBody.cpp
        src/Physics/VehiclePhysics/VehicleSuspension.cpp
        src/Physics/VehiclePhysics/VehicleTire.cpp
        src/Physics/VehiclePhysics/VehicleDrivetrain.cpp
        src/Physics/VehiclePhysics/VehicleWheel.cpp
        src/Physics/VehiclePhysics/VehiclePhysics.cpp
        src/Animation/AnimationSystem.cpp
        src/Assets/GltfLoader.cpp
        src/Renderer/Texture.cpp
        src/Renderer/EnvironmentSystems.cpp
        src/Scene/Transform.cpp
        src/Scene/Mesh.cpp
        src/Scene/GameObject.cpp
        src/Scene/World.cpp
        external/glad/src/gl.c
    )
    target_include_directories(JoltTractionTest PRIVATE include external/glad/include external/stb external/cgltf)
    target_link_libraries(JoltTractionTest PRIVATE HorizonJolt OpenGL::GL)
    if(MSVC)
        target_compile_options(JoltTractionTest PRIVATE /W4)
    endif()
    add_test(NAME JoltTractionTest COMMAND JoltTractionTest)

    add_executable(JoltSuspensionDynamicsTest
        tests/Physics/Jolt/JoltSuspensionDynamicsTest.cpp
        src/Physics/PhysicsWorld.cpp
        src/Physics/VehiclePhysics/VehicleConfig.cpp
        src/Physics/VehiclePhysics/VehicleBody.cpp
        src/Physics/VehiclePhysics/VehicleSuspension.cpp
        src/Physics/VehiclePhysics/VehicleTire.cpp
        src/Physics/VehiclePhysics/VehicleDrivetrain.cpp
        src/Physics/VehiclePhysics/VehicleWheel.cpp
        src/Physics/VehiclePhysics/VehiclePhysics.cpp
        src/Animation/AnimationSystem.cpp
        src/Assets/GltfLoader.cpp
        src/Renderer/Texture.cpp
        src/Renderer/EnvironmentSystems.cpp
        src/Scene/Transform.cpp
        src/Scene/Mesh.cpp
        src/Scene/GameObject.cpp
        src/Scene/World.cpp
        external/glad/src/gl.c
    )
    target_include_directories(JoltSuspensionDynamicsTest PRIVATE include external/glad/include external/stb external/cgltf)
    target_link_libraries(JoltSuspensionDynamicsTest PRIVATE HorizonJolt OpenGL::GL)
    if(MSVC)
        target_compile_options(JoltSuspensionDynamicsTest PRIVATE /W4)
    endif()
    add_test(NAME JoltSuspensionDynamicsTest COMMAND JoltSuspensionDynamicsTest)

    add_executable(VehicleLightingTest
        tests/VehicleLightingTest.cpp
        src/Animation/VehicleLighting.cpp
        src/Animation/VehicleAnimation.cpp
        src/Animation/AnimationSystem.cpp
        src/Assets/GltfLoader.cpp
        src/Assets/ObjLoader.cpp
        src/Assets/AssetManager.cpp
        src/Assets/AssetRegistry.cpp
        src/Camera/Camera.cpp
        src/Core/Logger.cpp
        src/Core/Profiler.cpp
        src/Renderer/EnvironmentSystems.cpp
        src/Renderer/Framebuffer.cpp
        src/Renderer/GpuTimer.cpp
        src/Renderer/Renderer.cpp
        src/Renderer/Shader.cpp
        src/Renderer/Texture.cpp
        src/Scene/Transform.cpp
        src/Scene/Mesh.cpp
        src/Scene/GameObject.cpp
        src/Scene/MaterialAsset.cpp
        src/Scene/World.cpp
        src/Platform/Window.cpp
        external/glad/src/gl.c
    )
    target_include_directories(VehicleLightingTest PRIVATE include external/glad/include external/stb external/cgltf)
    target_link_libraries(VehicleLightingTest PRIVATE glfw OpenGL::GL)
    if(WIN32)
        target_link_libraries(VehicleLightingTest PRIVATE winmm psapi)
    endif()
    if(MSVC)
        target_compile_options(VehicleLightingTest PRIVATE /W4)
    endif()
    add_test(NAME VehicleLightingTest COMMAND VehicleLightingTest)

    add_executable(VehicleAudioTest
        tests/VehicleAudioTest.cpp
        src/Audio/AudioEngine.cpp
        src/Audio/VehicleAudio.cpp
    )
    target_include_directories(VehicleAudioTest PRIVATE include)
    if(WIN32)
        target_link_libraries(VehicleAudioTest PRIVATE winmm mfplat mfreadwrite mfuuid ole32)
    endif()
    if(MSVC)
        target_compile_options(VehicleAudioTest PRIVATE /W4)
    endif()
    add_test(NAME VehicleAudioTest COMMAND VehicleAudioTest)
    add_executable(VehicleVfxTest
        tests/VehicleVfxTest.cpp
        src/VFX/VehicleVFX.cpp
        src/Physics/VehiclePhysics/VehicleConfig.cpp
        src/Renderer/EnvironmentSystems.cpp
        src/Scene/Mesh.cpp
    )
    target_include_directories(VehicleVfxTest PRIVATE include)
    if(MSVC)
        target_compile_options(VehicleVfxTest PRIVATE /W4)
    endif()
    add_test(NAME VehicleVfxTest COMMAND VehicleVfxTest)
    add_executable(Phase6CameraAndV05Test
        tests/Phase6CameraAndV05Test.cpp
        src/Camera/Camera.cpp
        src/Camera/VehicleCameraController.cpp
        src/Vehicle/VehicleAssetConfig.cpp
        src/Assets/AssetManager.cpp
        src/Assets/AssetRegistry.cpp
        src/Assets/GltfLoader.cpp
        src/Assets/ObjLoader.cpp
        src/Animation/AnimationSystem.cpp
        src/Renderer/Texture.cpp
        src/Renderer/EnvironmentSystems.cpp
        src/Core/Logger.cpp
        src/Scene/Transform.cpp
        src/Scene/MaterialAsset.cpp
        src/Scene/GameObject.cpp
        src/Scene/World.cpp
        src/Scene/Mesh.cpp
        src/Scene/SceneSerializer.cpp
        src/Physics/VehiclePhysics/VehicleConfig.cpp
        external/glad/src/gl.c
    )
    target_include_directories(Phase6CameraAndV05Test PRIVATE include external/glad/include external/stb external/cgltf)
    target_link_libraries(Phase6CameraAndV05Test PRIVATE OpenGL::GL)
    if(MSVC)
        target_compile_options(Phase6CameraAndV05Test PRIVATE /W4)
    endif()
    add_test(NAME Phase6CameraAndV05Test COMMAND Phase6CameraAndV05Test)

    add_executable(VehicleHudTest
        tests/VehicleHudTest.cpp
        src/UI/VehicleHUD.cpp
        src/Camera/Camera.cpp
        src/Camera/VehicleCameraController.cpp
        src/Vehicle/VehicleAssetConfig.cpp
        src/Assets/AssetManager.cpp
        src/Assets/AssetRegistry.cpp
        src/Assets/GltfLoader.cpp
        src/Assets/ObjLoader.cpp
        src/Animation/AnimationSystem.cpp
        src/Renderer/Texture.cpp
        src/Renderer/EnvironmentSystems.cpp
        src/Core/Logger.cpp
        src/Scene/Transform.cpp
        src/Scene/MaterialAsset.cpp
        src/Scene/GameObject.cpp
        src/Scene/World.cpp
        src/Scene/Mesh.cpp
        src/Scene/SceneSerializer.cpp
        src/Physics/VehiclePhysics/VehicleConfig.cpp
        external/glad/src/gl.c
    )
    target_include_directories(VehicleHudTest PRIVATE include external/glad/include external/stb external/cgltf)
    target_link_libraries(VehicleHudTest PRIVATE OpenGL::GL)
    if(MSVC)
        target_compile_options(VehicleHudTest PRIVATE /W4)
    endif()
    add_test(NAME VehicleHudTest COMMAND VehicleHudTest WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

    add_executable(ProceduralWorldTest
        tests/ProceduralWorldTest.cpp
        src/WorldGen/NoiseAndBiomes.cpp
        src/WorldGen/RoadNetwork.cpp
        src/WorldGen/ChunkGenerator.cpp
        src/WorldGen/ProceduralWorldManager.cpp
        src/Assets/AssetManager.cpp
        src/Assets/AssetRegistry.cpp
        src/Assets/GltfLoader.cpp
        src/Assets/ObjLoader.cpp
        src/Animation/AnimationSystem.cpp
        src/Renderer/Texture.cpp
        src/Renderer/EnvironmentSystems.cpp
        src/Core/Logger.cpp
        src/Scene/Transform.cpp
        src/Scene/MaterialAsset.cpp
        src/Scene/GameObject.cpp
        src/Scene/World.cpp
        src/Scene/Mesh.cpp
        src/Scene/SceneSerializer.cpp
        external/glad/src/gl.c
    )
    target_include_directories(ProceduralWorldTest PRIVATE include external/glad/include external/stb external/cgltf)
    target_link_libraries(ProceduralWorldTest PRIVATE OpenGL::GL)
    if(MSVC)
        target_compile_options(ProceduralWorldTest PRIVATE /W4)
    endif()
    add_test(NAME ProceduralWorldTest COMMAND ProceduralWorldTest WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

    add_executable(MapRegistryAndCityTest
        tests/MapRegistryAndCityTest.cpp
        src/WorldGen/MapRegistry.cpp
        src/WorldGen/CityMapLoader.cpp
        src/Assets/AssetManager.cpp
        src/Assets/AssetRegistry.cpp
        src/Assets/GltfLoader.cpp
        src/Assets/ObjLoader.cpp
        src/Animation/AnimationSystem.cpp
        src/Renderer/Texture.cpp
        src/Renderer/EnvironmentSystems.cpp
        src/Core/Logger.cpp
        src/Scene/Transform.cpp
        src/Scene/MaterialAsset.cpp
        src/Scene/GameObject.cpp
        src/Scene/World.cpp
        src/Scene/Mesh.cpp
        src/Scene/SceneSerializer.cpp
        external/glad/src/gl.c
    )
    target_include_directories(MapRegistryAndCityTest PRIVATE include external/glad/include external/stb external/cgltf)
    target_link_libraries(MapRegistryAndCityTest PRIVATE OpenGL::GL)
    if(MSVC)
        target_compile_options(MapRegistryAndCityTest PRIVATE /W4)
    endif()
    add_test(NAME MapRegistryAndCityTest COMMAND MapRegistryAndCityTest WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

    add_executable(Phase11AudioAndPhysicsTest
        tests/Phase11AudioAndPhysicsTest.cpp
        src/Audio/AudioEngine.cpp
        src/Audio/VehicleAudio.cpp
        src/VFX/VehicleVFX.cpp
        src/Physics/PhysicsWorld.cpp
        src/Physics/VehiclePhysics/VehicleConfig.cpp
        src/Physics/VehiclePhysics/VehicleBody.cpp
        src/Physics/VehiclePhysics/VehicleSuspension.cpp
        src/Physics/VehiclePhysics/VehicleTire.cpp
        src/Physics/VehiclePhysics/VehicleDrivetrain.cpp
        src/Physics/VehiclePhysics/VehicleWheel.cpp
        src/Physics/VehiclePhysics/VehiclePhysics.cpp
        src/Animation/AnimationSystem.cpp
        src/Assets/GltfLoader.cpp
        src/Renderer/Texture.cpp
        src/Renderer/EnvironmentSystems.cpp
        src/Core/Logger.cpp
        src/Scene/Transform.cpp
        src/Scene/Mesh.cpp
        src/Scene/GameObject.cpp
        src/Scene/World.cpp
        external/glad/src/gl.c
    )
    target_include_directories(Phase11AudioAndPhysicsTest PRIVATE include external/glad/include external/stb external/cgltf)
    target_link_libraries(Phase11AudioAndPhysicsTest PRIVATE HorizonJolt OpenGL::GL)
    if(WIN32)
        target_link_libraries(Phase11AudioAndPhysicsTest PRIVATE winmm mfplat mfreadwrite mfuuid ole32)
    endif()
    if(MSVC)
        target_compile_options(Phase11AudioAndPhysicsTest PRIVATE /W4)
    endif()
    add_test(NAME Phase11AudioAndPhysicsTest COMMAND Phase11AudioAndPhysicsTest WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
    option(HORIZON_BUILD_AUDIO_PROBES "Build optional interactive audio device probe tools when sources are present" OFF)
    if(WIN32 AND HORIZON_BUILD_AUDIO_PROBES AND EXISTS "${CMAKE_SOURCE_DIR}/tools/AudioDeviceProbe/AudioDeviceProbe.cpp")
        add_executable(AudioDeviceProbe
            tools/AudioDeviceProbe/AudioDeviceProbe.cpp
            src/Audio/AudioEngine.cpp
            src/Audio/VehicleAudio.cpp
        )
        target_include_directories(AudioDeviceProbe PRIVATE include)
        target_link_libraries(AudioDeviceProbe PRIVATE winmm mfplat mfreadwrite mfuuid ole32)
        if(MSVC)
            target_compile_options(AudioDeviceProbe PRIVATE /W4)
        endif()
    endif()

    add_executable(HybridAudioBackendTest
        tests/HybridAudioBackendTest.cpp
        src/Audio/AudioEngine.cpp
        src/Audio/BuiltInAudioBackend.cpp
        src/Audio/FmodAudioBackend.cpp
        src/Audio/AudioBackendFactory.cpp
        src/Audio/VehicleAudio.cpp
    )
    target_include_directories(HybridAudioBackendTest PRIVATE include)
    target_link_libraries(HybridAudioBackendTest PRIVATE HorizonFmodDeps)
    if(WIN32)
        target_link_libraries(HybridAudioBackendTest PRIVATE winmm mfplat mfreadwrite mfuuid ole32)
    endif()
    if(MSVC)
        target_compile_options(HybridAudioBackendTest PRIVATE /W4)
    endif()
    add_test(NAME HybridAudioBackendTest COMMAND HybridAudioBackendTest)

    if(WIN32 AND HORIZON_ENABLE_FMOD)
        set_tests_properties(HybridAudioBackendTest PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${_FMOD_CORE_LIB_DIR};PATH=path_list_prepend:${_FMOD_STUDIO_LIB_DIR}"
        )
        if(HORIZON_BUILD_AUDIO_PROBES AND EXISTS "${CMAKE_SOURCE_DIR}/tools/FmodDeviceProbe/FmodDeviceProbe.cpp")
            add_executable(FmodDeviceProbe
                tools/FmodDeviceProbe/FmodDeviceProbe.cpp
                src/Audio/AudioEngine.cpp
                src/Audio/BuiltInAudioBackend.cpp
                src/Audio/FmodAudioBackend.cpp
                src/Audio/AudioBackendFactory.cpp
                src/Audio/VehicleAudio.cpp
            )
            target_include_directories(FmodDeviceProbe PRIVATE include)
            target_link_libraries(FmodDeviceProbe PRIVATE HorizonFmodDeps winmm mfplat mfreadwrite mfuuid ole32)
            if(MSVC)
                target_compile_options(FmodDeviceProbe PRIVATE /W4)
            endif()
        endif()
    endif()
endif()
    add_test(NAME SceneSerializerTest COMMAND SceneSerializerTest)
    add_test(NAME SceneStorageTest COMMAND SceneStorageTest)
    add_test(NAME MathTest COMMAND MathTest)
    add_test(NAME AssetsTest COMMAND AssetsTest)
    add_test(NAME PhysicsTest COMMAND PhysicsTest)
    add_test(NAME AudioTest COMMAND AudioTest)
    add_test(NAME WorldAndGameTest COMMAND WorldAndGameTest)
    add_test(NAME EditorStabilityTest COMMAND EditorStabilityTest)
    add_test(NAME EditorRefinementTest COMMAND EditorRefinementTest)
    add_test(NAME AssetPipelineTest COMMAND AssetPipelineTest)
    add_test(NAME MaterialAssetTest COMMAND MaterialAssetTest)
    add_test(NAME ViewportInteractionTest COMMAND ViewportInteractionTest)
    if(TARGET ScriptingTest)
        add_test(NAME ScriptingTest COMMAND ScriptingTest)
    endif()
    add_test(NAME ProjectAndSystemsTest COMMAND ProjectAndSystemsTest)
endif()

message(STATUS "Horizon Engine ${PROJECT_VERSION} configuration complete!")
