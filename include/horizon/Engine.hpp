/**
 * @file Engine.hpp
 * @brief Top-level Horizon Engine lifecycle, launch options, and initialization stages.
 */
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
    /// @brief Command-line and host launch configuration passed to Engine::initialize().
    struct EngineLaunchOptions
    {
        /// @brief Launch directly into standalone game mode without editor chrome when true.
        bool standaloneGameMode = false;
        /// @brief Path to a <c>.hproj</c> project configuration file.
        std::string projectPath;
        /// @brief Optional path to a <c>.hscene</c> scene file to load on startup.
        std::string scenePath;
        /// @brief Output directory for automated 5-scenario benchmark CSV/JSON exports.
        std::string benchmarkOutputDir; // v0.37+: headless/automated real-GPU 5-scenario runner
        /// @brief Active physics backend selected via <c>--physics horizon|jolt</c>.
        PhysicsBackendType physicsBackend = PhysicsBackendType::Horizon; // v0.39.2: --physics horizon|jolt
    };

    /// @brief Ordered initialization milestones reported by Engine::getInitStage().
    enum class EngineInitStage
    {
        Uninitialized = 0,  ///< Engine has not started initialization.
        WindowReady,        ///< GLFW window created.
        GladReady,          ///< OpenGL 3.3 Core loader initialized.
        InputReady,         ///< Input polling attached to window.
        AudioReady,         ///< Audio subsystem initialized.
        ScriptingReady,     ///< Managed scripting host initialized.
        ImGuiContextReady,  ///< Dear ImGui context created.
        ImGuiGlfwReady,     ///< ImGui GLFW backend attached.
        ImGuiGl3Ready,      ///< ImGui OpenGL 3 backend attached.
        RendererReady,      ///< Core PBR renderer initialized.
        ViewportFboReady,   ///< Editor viewport framebuffer allocated.
        FullyInitialized    ///< All subsystems ready to execute frames.
    };

    /// @brief Coordinates windowing, rendering, physics, audio, scripting, and editor subsystems.
    class Engine
    {
    public:
        Engine();
        ~Engine();

        Engine(const Engine&) = delete;
        Engine& operator=(const Engine&) = delete;

        /**
         * @brief Initializes window, graphics context, audio, physics, scripting, and editor state.
         * @param width Initial window width in pixels.
         * @param height Initial window height in pixels.
         * @param title Window title bar text.
         * @param options Launch options selecting project, scene, benchmarks, and physics backend.
         * @return true if initialization succeeded completely.
         */
        bool initialize(
            int width,
            int height,
            const std::string& title,
            const EngineLaunchOptions& options = {}
        );

        /// @brief Enters the main frame loop until exit is requested or the window closes.
        void run();
        /// @brief Tears down all initialized subsystems in reverse order.
        void shutdown();

        /// @brief Returns whether the main loop is currently running.
        bool isRunning() const;
        /// @brief Returns the last completed initialization stage.
        EngineInitStage getInitStage() const noexcept;

        /// @brief Returns mutable access to the engine frame profiler.
        Profiler& getProfiler() noexcept;
        /// @brief Returns read-only access to the engine frame profiler.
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
