cmake_minimum_required(VERSION 3.20)

if(POLICY CMP0169)
    cmake_policy(SET CMP0169 OLD)
endif()

project(HorizonEngine VERSION 0.37.1 LANGUAGES C CXX)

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
# SHARED ENGINE SOURCES (HEADLESS)
# =====================================

set(HORIZON_CORE_SOURCES
    src/Core/Logger.cpp
    src/Core/Profiler.cpp
    src/Core/Benchmark.cpp
    src/Camera/Camera.cpp
    src/Input/InputMap.cpp
    src/Assets/ObjLoader.cpp
    src/Assets/GltfLoader.cpp
    src/Assets/AssetRegistry.cpp
    src/Assets/AssetManager.cpp
    src/Editor/EditorHistory.cpp
    src/Editor/EditorLayout.cpp
    src/Editor/EditorPreferences.cpp
    src/Renderer/Texture.cpp
    src/Scene/Transform.cpp
    src/Scene/MaterialAsset.cpp
    src/Scene/GameObject.cpp
    src/Scene/World.cpp
    src/Scene/Mesh.cpp
    src/Scene/SceneSerializer.cpp
    src/Scene/SceneStorage.cpp
    src/Scene/Prefab.cpp
    src/Physics/PhysicsWorld.cpp
    src/Audio/AudioEngine.cpp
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
    external/glad/src/gl.c
    ${HORIZON_CORE_SOURCES}
)

target_include_directories(Horizon PRIVATE include external/glad/include external/stb external/cgltf)
target_link_libraries(Horizon PRIVATE glfw OpenGL::GL imgui)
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
        DEPENDS
            "${CMAKE_SOURCE_DIR}/managed/Horizon.Core/Types.cs"
            "${CMAKE_SOURCE_DIR}/managed/Horizon.Core/EngineApi.cs"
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
target_link_libraries(WorldAndGameTest PRIVATE OpenGL::GL)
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
)
target_include_directories(ViewportInteractionTest PRIVATE include external/glad/include)

add_executable(EditorStabilityTest
    tests/EditorStabilityTest.cpp
    src/Editor/EditorHistory.cpp
    src/Scene/Transform.cpp
    src/Scene/GameObject.cpp
    src/Scene/World.cpp
    src/Scene/Mesh.cpp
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
    src/Editor/EditorHistory.cpp
    src/Core/Logger.cpp
    external/glad/src/gl.c
)
target_include_directories(MaterialAssetTest PRIVATE include external/glad/include external/stb external/cgltf)
target_link_libraries(MaterialAssetTest PRIVATE OpenGL::GL)

if(ROSLYN_CSC AND DOTNET_SHARED_DIRS)
    add_executable(ScriptingTest tests/ScriptingTest.cpp external/glad/src/gl.c ${HORIZON_CORE_SOURCES})
    target_include_directories(ScriptingTest PRIVATE include external/glad/include external/stb external/cgltf)
    target_link_libraries(ScriptingTest PRIVATE OpenGL::GL)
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
target_link_libraries(ProjectOpenHotfixTest PRIVATE OpenGL::GL)
if(WIN32)
    target_link_libraries(ProjectOpenHotfixTest PRIVATE winmm psapi)
endif()

add_executable(StabilityV37Test tests/StabilityV37Test.cpp external/glad/src/gl.c ${HORIZON_CORE_SOURCES})
target_include_directories(StabilityV37Test PRIVATE include external/glad/include external/stb external/cgltf)
target_link_libraries(StabilityV37Test PRIVATE OpenGL::GL)
if(WIN32)
    target_link_libraries(StabilityV37Test PRIVATE winmm psapi)
endif()

add_executable(ProjectAndSystemsTest tests/ProjectAndSystemsTest.cpp external/glad/src/gl.c ${HORIZON_CORE_SOURCES})
target_include_directories(ProjectAndSystemsTest PRIVATE include external/glad/include external/stb external/cgltf)
target_link_libraries(ProjectAndSystemsTest PRIVATE OpenGL::GL)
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
