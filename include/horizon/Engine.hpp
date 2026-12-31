#pragma once

#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Audio/AudioEngine.hpp"
#include "horizon/Camera.hpp"
#include "horizon/Core/Profiler.hpp"
#include "horizon/Editor/Editor.hpp"
#include "horizon/Game/PlayableGame.hpp"
#include "horizon/Input.hpp"
#include "horizon/Physics/PhysicsWorld.hpp"
#include "horizon/Project/Project.hpp"
#include "horizon/Renderer.hpp"
#include "horizon/Renderer/Framebuffer.hpp"
#include "horizon/Scene/World.hpp"
#include "horizon/Scripting/ScriptEngine.hpp"
#include "horizon/Window.hpp"

#include <string>

namespace horizon
{
    struct EngineLaunchOptions
    {
        bool standaloneGameMode = false;
        std::string projectPath;
        std::string scenePath;
        std::string benchmarkOutputDir; // v0.37+: headless/automated real-GPU 5-scenario runner
        PhysicsBackendType physicsBackend = PhysicsBackendType::Horizon; // v0.39.2: --physics horizon|jolt
    };

    enum class EngineInitStage
    {
        Uninitialized = 0,
        WindowReady,
        GladReady,
        InputReady,
        AudioReady,
        ScriptingReady,
        ImGuiContextReady,
        ImGuiGlfwReady,
        ImGuiGl3Ready,
        RendererReady,
        ViewportFboReady,
        FullyInitialized
    };

    class Engine
    {
    public:
        Engine();
        ~Engine();

        Engine(const Engine&) = delete;
        Engine& operator=(const Engine&) = delete;

        bool initialize(
            int width,
            int height,
            const std::string& title,
            const EngineLaunchOptions& options = {}
        );

        void run();
        void shutdown();

        bool isRunning() const;
        EngineInitStage getInitStage() const noexcept;

        Profiler& getProfiler() noexcept;
        const Profiler& getProfiler() const noexcept;

    private:
        Window window;
        Input input;
        Camera camera;
        AssetManager assets;
        ProjectConfig project;
        World world;
        PhysicsWorld physics;
        AudioEngine audio;
        ScriptEngine scriptEngine;
        ScriptInputSnapshot scriptInput;
        PlayableGame game;
        Framebuffer viewportFbo;
        Renderer renderer;
        Editor editor;
        Profiler profiler;

        EngineInitStage initStage = EngineInitStage::Uninitialized;
        bool standaloneMode = false;
        std::string benchmarkOutputDir;
        bool running = false;
        bool vsyncSetting = true;
        bool exitRequested = false;

        bool previousTabPressed = false;
        bool previousF5Pressed = false;
        bool previousFocusPressed = false;
        bool previousHomePressed = false;
        bool previousEscapePressed = false;
        bool previousSavePressed = false;
        bool previousUndoPressed = false;
        bool previousRedoPressed = false;
        bool previousDuplicatePressed = false;
        bool previousDeletePressed = false;
        bool previousPausePressed = false;
        bool previousRestartPressed = false;
    };
}
