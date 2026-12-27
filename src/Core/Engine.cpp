#include "horizon/Engine.hpp"

#include "horizon/Core/Logger.hpp"
#include "horizon/Core/Version.hpp"
#include "horizon/Editor/EditorTheme.hpp"
#include "horizon/Scene/SceneSerializer.hpp"

#include <glad/gl.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <string>
#include <vector>

namespace horizon
{
    namespace
    {
        std::vector<std::string> gPendingDrops;

        void dropCallback(GLFWwindow*, int count, const char** paths)
        {
            for (int i = 0; i < count; ++i)
            {
                if (paths[i]) gPendingDrops.emplace_back(paths[i]);
            }
        }
    }

    Engine::Engine()
        : running(false),
          initialized(false),
          imguiInitialized(false),
          previousTabPressed(false)
    {
    }

    Engine::~Engine()
    {
        shutdown();
    }

    bool Engine::initialize(
        int width,
        int height,
        const std::string& title,
        const EngineLaunchOptions& options
    )
    {
        if (initialized) return true;

        standaloneMode = options.standaloneGameMode;
        profiler.reset();
        Logger::instance().info(std::string("Initializing ") + kEngineTitle + "...");

        if (!window.create(width, height, title))
        {
            Logger::instance().error("Engine: Window initialization failed!");
            return false;
        }
        glfwSetDropCallback(window.nativeHandle(), dropCallback);

        if (!gladLoadGL((GLADloadfunc)glfwGetProcAddress))
        {
            Logger::instance().error("Engine: GLAD initialization failed!");
            return false;
        }

        if (!input.initialize(window.nativeHandle()))
        {
            Logger::instance().error("Engine: Input initialization failed!");
            return false;
        }

        audio.initialize(false);

        // Initialize .NET CoreCLR C# runtime host.
        {
            const auto rtConfig = ScriptEngine::findManagedFile("Horizon.runtimeconfig.json");
            const auto rtDll = ScriptEngine::findManagedFile("Horizon.Runtime.dll");
            if (!rtConfig.empty() && !rtDll.empty())
            {
                std::string err;
                if (scriptEngine.initialize(rtConfig, rtDll, &err))
                {
                    scriptEngine.bindContext(&world, &audio, &scriptInput);
                    const auto demoScripts = ScriptEngine::findManagedFile("../scripts/SkyCollectorCS.Scripts.dll");
                    if (!demoScripts.empty()) scriptEngine.loadAssembly(demoScripts, &err);
                }
            }
        }

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        EditorTheme::apply();

        if (!ImGui_ImplGlfw_InitForOpenGL(window.nativeHandle(), true) ||
            !ImGui_ImplOpenGL3_Init("#version 330"))
        {
            Logger::instance().error("Engine: ImGui initialization failed!");
            return false;
        }
        imguiInitialized = true;

        // Load requested project / scene, otherwise default showcase demo.
        bool sceneLoaded = false;
        if (!options.projectPath.empty())
        {
            std::string err;
            if (ProjectManager::load(options.projectPath, project, &err))
            {
                const auto sceneFile = ProjectManager::resolvePath(project, project.startupScene);
                sceneLoaded = SceneSerializer::load(sceneFile.string(), world, &err);
                renderer.getGraphicsSettings().applyPreset(project.defaultQuality);
                window.setTitle(project.name + " — " + kEngineTitle);
                if (!project.scriptAssembly.empty() && scriptEngine.isInitialized())
                {
                    const auto sdll = ProjectManager::resolvePath(project, project.scriptAssembly);
                    scriptEngine.loadAssembly(sdll, &err);
                }
            }
        }
        else if (!options.scenePath.empty())
        {
            std::string err;
            sceneLoaded = SceneSerializer::load(options.scenePath, world, &err);
        }

        if (!sceneLoaded)
        {
            PlayableGame::buildDemoScene(world, assets);
            project.name = "SkyCollectorCS";
            project.startupScene = "scenes/sky_collector_cs.hscene";
        }

        camera.setPosition(0.0f, 7.5f, 14.5f);
        camera.lookAt(0.0f, 1.0f, -1.5f);

        if (!renderer.create())
        {
            Logger::instance().error("Engine: Renderer initialization failed!");
            return false;
        }

        viewportFbo.createColorDepth(800, 500);

        if (standaloneMode)
        {
            game.startSession(world, assets, camera, audio, true);
            scriptEngine.startScripts(world);
        }

        initialized = true;
        running = true;
        exitRequested = false;
        Logger::instance().info(std::string(kEngineTitle) + " ready!");
        return true;
    }

    void Engine::run()
    {
        if (!initialized) return;

        using Clock = std::chrono::steady_clock;
        auto prevTime = Clock::now();

        while (running && !exitRequested && !window.shouldClose())
        {
            const auto now = Clock::now();
            const float rawDt = std::chrono::duration<float>(now - prevTime).count();
            prevTime = now;

            profiler.recordFrame(static_cast<double>(rawDt));
            const float dt = std::min(rawDt, 0.1f);

            window.pollEvents();
            input.update();

            if (vsyncSetting != window.isVSyncEnabled()) window.setVSync(vsyncSetting);

            if (input.isKeyPressed(GLFW_KEY_ESCAPE))
            {
                if (game.isActive() && !standaloneMode) game.stopSession(world, camera);
                else { running = false; break; }
            }

            EditorContext editorCtx{
                world, assets, renderer, camera, profiler, audio, game, scriptEngine,
                viewportFbo, project, vsyncSetting, exitRequested, window.width(), window.height()
            };

            if (!gPendingDrops.empty())
            {
                editor.handleDroppedFiles(gPendingDrops, editorCtx);
                gPendingDrops.clear();
            }

            if (!standaloneMode)
            {
                const bool f5 = input.isKeyPressed(GLFW_KEY_F5);
                if (f5 && !previousF5Pressed)
                {
                    if (game.isActive()) { scriptEngine.stopScripts(world); game.stopSession(world, camera); }
                    else { input.setCursorCaptured(false); game.startSession(world, assets, camera, audio, true); scriptEngine.startScripts(world); }
                }
                previousF5Pressed = f5;
            }

            if (game.isActive())
            {
                const bool pKey = input.isKeyPressed(GLFW_KEY_P);
                if (pKey && !previousPausePressed) game.togglePause();
                previousPausePressed = pKey;

                const bool rKey = input.isKeyPressed(GLFW_KEY_R);
                if (rKey && !previousRestartPressed) game.restartSession(world, assets, camera, audio);
                previousRestartPressed = rKey;

                scriptInput.beginFrame();
                const int keys[] = { GLFW_KEY_W, GLFW_KEY_A, GLFW_KEY_S, GLFW_KEY_D,
                                     GLFW_KEY_UP, GLFW_KEY_DOWN, GLFW_KEY_LEFT, GLFW_KEY_RIGHT, GLFW_KEY_SPACE };
                for (int k : keys) scriptInput.setKey(k, input.isKeyPressed(k));

                PlayerInputState pInput;
                pInput.moveForward = input.isKeyPressed(GLFW_KEY_W) || input.isKeyPressed(GLFW_KEY_UP);
                pInput.moveBackward = input.isKeyPressed(GLFW_KEY_S) || input.isKeyPressed(GLFW_KEY_DOWN);
                pInput.moveLeft = input.isKeyPressed(GLFW_KEY_A) || input.isKeyPressed(GLFW_KEY_LEFT);
                pInput.moveRight = input.isKeyPressed(GLFW_KEY_D) || input.isKeyPressed(GLFW_KEY_RIGHT);
                pInput.jumpPressed = input.isKeyPressed(GLFW_KEY_SPACE);

                double physMs = 0.0;
                {
                    ScopedTimerMs t(physMs);
                    game.update(world, physics, camera, audio, pInput, dt);
                    if (scriptEngine.isAssemblyLoaded())
                    {
                        scriptEngine.bindContext(&world, &audio, &scriptInput);
                        scriptEngine.updateScripts(world, dt);
                        scriptEngine.dispatchPhysicsEvents(world, physics.getLastEvents());
                    }
                }
                profiler.setPhysicsTimeMs(physMs);
                input.consumeScrollDeltaY();
            }
            else
            {
                profiler.setPhysicsTimeMs(0.0);
                const bool ctrl = input.isKeyPressed(GLFW_KEY_LEFT_CONTROL) || input.isKeyPressed(GLFW_KEY_RIGHT_CONTROL);
                const bool sKey = ctrl && input.isKeyPressed(GLFW_KEY_S);
                if (sKey && !previousSavePressed) editor.triggerSave(editorCtx);
                previousSavePressed = sKey;

                const bool zKey = ctrl && input.isKeyPressed(GLFW_KEY_Z);
                if (zKey && !previousUndoPressed) editor.triggerUndo(world);
                previousUndoPressed = zKey;

                const bool yKey = ctrl && input.isKeyPressed(GLFW_KEY_Y);
                if (yKey && !previousRedoPressed) editor.triggerRedo(world);
                previousRedoPressed = yKey;

                const bool dKey = ctrl && input.isKeyPressed(GLFW_KEY_D);
                if (dKey && !previousDuplicatePressed) editor.triggerDuplicate(world);
                previousDuplicatePressed = dKey;

                const bool delKey = input.isKeyPressed(GLFW_KEY_DELETE) && !ImGui::GetIO().WantTextInput;
                if (delKey && !previousDeletePressed) editor.triggerDelete(world);
                previousDeletePressed = delKey;

                const bool tabKey = input.isKeyPressed(GLFW_KEY_TAB);
                if (tabKey && !previousTabPressed) input.setCursorCaptured(!input.isCursorCaptured());
                previousTabPressed = tabKey;

                if (input.isCursorCaptured())
                {
                    if (input.isKeyPressed(GLFW_KEY_W)) camera.processKeyboard(CameraDirection::Forward, dt);
                    if (input.isKeyPressed(GLFW_KEY_S)) camera.processKeyboard(CameraDirection::Backward, dt);
                    if (input.isKeyPressed(GLFW_KEY_A)) camera.processKeyboard(CameraDirection::Left, dt);
                    if (input.isKeyPressed(GLFW_KEY_D)) camera.processKeyboard(CameraDirection::Right, dt);
                    if (input.isKeyPressed(GLFW_KEY_E)) camera.processKeyboard(CameraDirection::Up, dt);
                    if (input.isKeyPressed(GLFW_KEY_Q)) camera.processKeyboard(CameraDirection::Down, dt);
                    camera.processMouseMovement(input.mouseDeltaX(), input.mouseDeltaY());
                    const float scroll = input.consumeScrollDeltaY();
                    if (scroll != 0.0f) camera.processMouseScroll(scroll);
                }
                else
                {
                    input.consumeScrollDeltaY();
                }
            }

            // Render 3D scene into offscreen Viewport FBO in Editor Mode, or full window in Play/Standalone Mode.
            double renderMs = 0.0;
            {
                ScopedTimerMs t(renderMs);
                if (!game.isActive() && !standaloneMode)
                {
                    int vw = 640, vh = 400;
                    editor.getViewportTargetSize(vw, vh);
                    viewportFbo.resize(vw, vh);
                    const GizmoRenderState gizmo = editor.getGizmoState();
                    renderer.renderToFramebuffer(camera, world, viewportFbo, &assets, &gizmo);
                }
                else
                {
                    renderer.render(camera, world, window.width(), window.height(), &assets, nullptr);
                }
            }
            profiler.setRenderTimeMs(renderMs);
            profiler.setRenderStats(renderer.getLastRenderStats());

            double uiMs = 0.0;
            {
                ScopedTimerMs t(uiMs);
                ImGui_ImplOpenGL3_NewFrame();
                ImGui_ImplGlfw_NewFrame();
                ImGui::NewFrame();
                if (!standaloneMode) editor.render(editorCtx);
                ImGui::Render();
                ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
            }
            profiler.setUiTimeMs(uiMs);

            window.swapBuffers();
        }

        shutdown();
    }

    void Engine::shutdown()
    {
        if (!initialized && !imguiInitialized) return;
        running = false;

        if (initialized)
        {
            editor.saveWorkspaceLayout();
            scriptEngine.stopScripts(world);
            scriptEngine.shutdown();
            audio.shutdown();
            viewportFbo.destroy();
            renderer.destroy();
            world.clear();
            assets.clear();
        }

        if (imguiInitialized)
        {
            ImGui_ImplOpenGL3_Shutdown();
            ImGui_ImplGlfw_Shutdown();
            ImGui::DestroyContext();
            imguiInitialized = false;
        }
        initialized = false;
    }

    bool Engine::isRunning() const { return running; }
    Profiler& Engine::getProfiler() noexcept { return profiler; }
    const Profiler& Engine::getProfiler() const noexcept { return profiler; }
}
