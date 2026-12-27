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

    Engine::Engine() = default;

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
        if (initStage == EngineInitStage::FullyInitialized) return true;

        standaloneMode = options.standaloneGameMode;
        profiler.reset();
        Logger::instance().info(std::string("Initializing ") + kEngineTitle + "...");

        // 1. Window
        if (!window.create(width, height, title))
        {
            Logger::instance().error("Engine: Window initialization failed!");
            return false;
        }
        initStage = EngineInitStage::WindowReady;
        glfwSetDropCallback(window.nativeHandle(), dropCallback);

        // 2. GLAD
        if (!gladLoadGL((GLADloadfunc)glfwGetProcAddress))
        {
            Logger::instance().error("Engine: GLAD initialization failed!");
            shutdown();
            return false;
        }
        initStage = EngineInitStage::GladReady;

        // 3. Input
        if (!input.initialize(window.nativeHandle()))
        {
            Logger::instance().error("Engine: Input initialization failed!");
            shutdown();
            return false;
        }
        initStage = EngineInitStage::InputReady;

        // 4. Audio (non-fatal on headless systems)
        audio.initialize(false);
        initStage = EngineInitStage::AudioReady;

        // 5. .NET CoreCLR Scripting Host (optional when managed runtime files absent)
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
                    if (!demoScripts.empty())
                    {
                        scriptEngine.loadAssembly(demoScripts, &err);
                    }
                }
                else
                {
                    Logger::instance().warn("C# scripting unavailable: " + err);
                }
            }
        }
        initStage = EngineInitStage::ScriptingReady;

        // 6. Dear ImGui context + backends with explicit rollback on partial failure.
        IMGUI_CHECKVERSION();
        if (ImGui::CreateContext() == nullptr)
        {
            Logger::instance().error("Engine: ImGui::CreateContext failed!");
            shutdown();
            return false;
        }
        initStage = EngineInitStage::ImGuiContextReady;

        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        EditorTheme::apply();

        if (!ImGui_ImplGlfw_InitForOpenGL(window.nativeHandle(), true))
        {
            Logger::instance().error("Engine: ImGui GLFW backend initialization failed!");
            shutdown();
            return false;
        }
        initStage = EngineInitStage::ImGuiGlfwReady;

        if (!ImGui_ImplOpenGL3_Init("#version 330"))
        {
            Logger::instance().error("Engine: ImGui OpenGL3 backend initialization failed!");
            shutdown();
            return false;
        }
        initStage = EngineInitStage::ImGuiGl3Ready;

        // 7. Load requested project / scene explicitly. Never silently replace a failed load with the demo!
        if (!options.projectPath.empty())
        {
            std::string err;
            if (!ProjectManager::load(options.projectPath, project, &err))
            {
                Logger::instance().error("Failed to open project '" + options.projectPath + "': " + err);
                editor.reportLoadFailure("Failed to open project: " + options.projectPath, err);
                if (standaloneMode)
                {
                    shutdown();
                    return false;
                }
            }
            else
            {
                assets.setProjectRoot(project.projectRoot);
                const auto regPath = ProjectManager::getAssetRegistryPath(project);
                assets.getRegistry().load(regPath);
                const auto scan = assets.importProjectAssets(project.assetsDir);
                assets.getRegistry().save(regPath);
                Logger::instance().info(
                    "Project assets scanned: " + std::to_string(scan.discovered) +
                    " found, " + std::to_string(scan.missing) + " missing."
                );

                const auto sceneFile = ProjectManager::resolvePath(project, project.startupScene);
                if (!SceneSerializer::load(sceneFile.string(), world, &err, project.projectRoot, &assets))
                {
                    Logger::instance().error("Failed to load startup scene '" + sceneFile.string() + "': " + err);
                    editor.reportLoadFailure("Failed to load startup scene: " + sceneFile.string(), err);
                    if (standaloneMode)
                    {
                        shutdown();
                        return false;
                    }
                }
                else
                {
                    editor.setLoadedScenePath(sceneFile);
                }

                renderer.getGraphicsSettings().applyPreset(project.defaultQuality);
                window.setTitle(project.name + " — " + kEngineTitle);
                if (!project.scriptAssembly.empty() && scriptEngine.isInitialized())
                {
                    const auto sdll = ProjectManager::resolvePath(project, project.scriptAssembly);
                    if (!scriptEngine.loadAssembly(sdll, &err))
                    {
                        Logger::instance().warn("Could not load project script assembly '" + sdll.string() + "': " + err);
                    }
                }
            }
        }
        else if (!options.scenePath.empty())
        {
            std::string err;
            if (!SceneSerializer::load(options.scenePath, world, &err))
            {
                Logger::instance().error("Failed to load scene '" + options.scenePath + "': " + err);
                editor.reportLoadFailure("Failed to load scene: " + options.scenePath, err);
                if (standaloneMode)
                {
                    shutdown();
                    return false;
                }
            }
            else
            {
                editor.setLoadedScenePath(options.scenePath);
            }
        }
        else
        {
            PlayableGame::buildDemoScene(world, assets);
            project.name = "SkyCollectorCS";
            project.startupScene = "scenes/sky_collector_cs.hscene";
        }

        camera.setPosition(0.0f, 7.5f, 14.5f);
        camera.lookAt(0.0f, 1.0f, -1.5f);

        // 8. Renderer
        if (!renderer.create())
        {
            Logger::instance().error("Engine: Renderer initialization failed!");
            shutdown();
            return false;
        }
        initStage = EngineInitStage::RendererReady;

        // 9. Offscreen Viewport FBO
        if (!viewportFbo.createColorDepth(800, 500))
        {
            Logger::instance().warn("Engine: Offscreen viewport framebuffer creation failed; will retry on resize.");
        }
        initStage = EngineInitStage::ViewportFboReady;

        if (standaloneMode)
        {
            game.startSession(world, assets, camera, audio, false);
            scriptEngine.startScripts(world);
        }

        initStage = EngineInitStage::FullyInitialized;
        running = true;
        exitRequested = false;
        Logger::instance().info(std::string(kEngineTitle) + " ready!");
        return true;
    }

    void Engine::run()
    {
        if (initStage != EngineInitStage::FullyInitialized) return;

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

            EditorContext editorCtx{
                world, assets, renderer, camera, profiler, physics, audio, game, scriptEngine,
                viewportFbo, project, vsyncSetting, exitRequested, window.width(), window.height()
            };

            if (!gPendingDrops.empty())
            {
                editor.handleDroppedFiles(gPendingDrops, editorCtx);
                gPendingDrops.clear();
            }

            const bool uiWantsKeyboard = ImGui::GetIO().WantCaptureKeyboard || ImGui::GetIO().WantTextInput;

            const bool escKey = input.isKeyPressed(GLFW_KEY_ESCAPE);
            if (escKey && !previousEscapePressed && !uiWantsKeyboard)
            {
                if (!standaloneMode && !game.isActive() && editor.cancelActiveInteraction(world))
                {
                    // Cancelled active gizmo drag or camera navigation without exiting!
                }
                else if (game.isActive() && !standaloneMode)
                {
                    scriptEngine.stopScripts(world);
                    game.stopSession(world, camera);
                }
                else if (!standaloneMode && editor.hasUnsavedChanges())
                {
                    editor.requestExitWithGuard();
                }
                else
                {
                    running = false;
                    break;
                }
            }
            previousEscapePressed = escKey;

            if (!standaloneMode && !uiWantsKeyboard)
            {
                const bool f5 = input.isKeyPressed(GLFW_KEY_F5);
                if (f5 && !previousF5Pressed)
                {
                    if (game.isActive())
                    {
                        scriptEngine.stopScripts(world);
                        game.stopSession(world, camera);
                    }
                    else
                    {
                        input.setCursorCaptured(false);
                        game.startSession(world, assets, camera, audio, true);
                        scriptEngine.startScripts(world);
                    }
                }
                previousF5Pressed = f5;
            }
            else if (uiWantsKeyboard)
            {
                previousF5Pressed = input.isKeyPressed(GLFW_KEY_F5);
            }

            if (game.isActive())
            {
                const bool pKey = input.isKeyPressed(GLFW_KEY_P);
                if (pKey && !previousPausePressed && !uiWantsKeyboard) game.togglePause();
                previousPausePressed = pKey;

                const bool rKey = input.isKeyPressed(GLFW_KEY_R);
                if (rKey && !previousRestartPressed && !uiWantsKeyboard) game.restartSession(world, assets, camera, audio);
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
                // Respect ImGui keyboard focus so typing in Inspector/Console never fires shortcuts!
                if (!uiWantsKeyboard)
                {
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

                    const bool delKey = input.isKeyPressed(GLFW_KEY_DELETE);
                    if (delKey && !previousDeletePressed) editor.triggerDelete(world);
                    previousDeletePressed = delKey;

                    const bool fKey = input.isKeyPressed(GLFW_KEY_F);
                    if (fKey && !previousFocusPressed) editor.triggerFocusSelected(world, camera);
                    previousFocusPressed = fKey;

                    const bool homeKey = input.isKeyPressed(GLFW_KEY_HOME);
                    if (homeKey && !previousHomePressed) editor.triggerResetCamera(camera);
                    previousHomePressed = homeKey;

                    const bool tabKey = input.isKeyPressed(GLFW_KEY_TAB);
                    if (tabKey && !previousTabPressed) input.setCursorCaptured(!input.isCursorCaptured());
                    previousTabPressed = tabKey;
                }
                else
                {
                    previousSavePressed = false;
                    previousUndoPressed = false;
                    previousRedoPressed = false;
                    previousDuplicatePressed = false;
                    previousDeletePressed = false;
                    previousFocusPressed = false;
                    previousHomePressed = false;
                    previousTabPressed = false;
                }

                // Only free-fly rotate if user deliberately toggled Tab capture.
                // Standard viewport navigation (RMB orbit, MMB pan, wheel zoom) runs strictly in Editor::handleViewportGizmoDrag!
                if (input.isCursorCaptured() && !editor.hasActiveInteraction())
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
                    const GizmoRenderState gizmo = editor.getGizmoState(world, camera);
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
        if (initStage == EngineInitStage::Uninitialized) return;
        running = false;

        // Tear down strictly in reverse order of initialization stage reached.
        if (initStage >= EngineInitStage::FullyInitialized)
        {
            editor.saveWorkspaceLayout();
        }
        if (initStage >= EngineInitStage::ViewportFboReady)
        {
            viewportFbo.destroy();
        }
        if (initStage >= EngineInitStage::RendererReady)
        {
            renderer.destroy();
        }
        if (initStage >= EngineInitStage::ImGuiGl3Ready)
        {
            ImGui_ImplOpenGL3_Shutdown();
        }
        if (initStage >= EngineInitStage::ImGuiGlfwReady)
        {
            ImGui_ImplGlfw_Shutdown();
        }
        if (initStage >= EngineInitStage::ImGuiContextReady)
        {
            ImGui::DestroyContext();
        }
        if (initStage >= EngineInitStage::ScriptingReady)
        {
            scriptEngine.stopScripts(world);
            scriptEngine.shutdown();
        }
        if (initStage >= EngineInitStage::AudioReady)
        {
            audio.shutdown();
        }

        world.clear();
        assets.clear();
        initStage = EngineInitStage::Uninitialized;
    }

    bool Engine::isRunning() const { return running; }
    EngineInitStage Engine::getInitStage() const noexcept { return initStage; }
    Profiler& Engine::getProfiler() noexcept { return profiler; }
    const Profiler& Engine::getProfiler() const noexcept { return profiler; }
}
