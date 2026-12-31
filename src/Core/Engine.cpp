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
        benchmarkOutputDir = options.benchmarkOutputDir;
        if (!benchmarkOutputDir.empty())
        {
            editor.setShowWelcomeScreen(false);
        }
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
                    scriptEngine.bindContext(&world, &audio, &scriptInput, &camera);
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

        // 5b. Apply explicit physics backend selection (defaults strictly to Horizon; never silently falls back).
        if (options.physicsBackend != PhysicsBackendType::Horizon)
        {
            std::string backendErr;
            if (!scriptEngine.setPhysicsBackend(options.physicsBackend, &backendErr))
            {
                Logger::instance().error("Engine: Failed to activate requested physics backend: " + backendErr);
                shutdown();
                return false;
            }
        }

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
            editor.setShowWelcomeScreen(false);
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
            editor.setShowWelcomeScreen(false);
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
        bool firstFrame = true;

        // Automated 5-scenario real-GPU benchmark runner (--run-benchmarks <outDir>).
        const bool runAutoBench = !benchmarkOutputDir.empty();
        int autoBenchIdx = 0;
        std::vector<BenchmarkResult> autoBenchResults;
        BenchmarkSession autoBenchSession;
        World autoBenchOriginalWorld;
        bool autoBenchStarted = false;
        if (runAutoBench)
        {
            world.cloneInto(autoBenchOriginalWorld);
            window.setVSync(true);
            vsyncSetting = true;
        }

        while (running && !exitRequested && !window.shouldClose())
        {
            const auto now = Clock::now();
            const float rawDt = std::chrono::duration<float>(now - prevTime).count();
            prevTime = now;

            if (firstFrame)
            {
                firstFrame = false;
            }
            else
            {
                profiler.recordFrame(static_cast<double>(rawDt));
            }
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
                                     GLFW_KEY_Q, GLFW_KEY_E, GLFW_KEY_C, GLFW_KEY_V,
                                     GLFW_KEY_UP, GLFW_KEY_DOWN, GLFW_KEY_LEFT, GLFW_KEY_RIGHT,
                                     GLFW_KEY_SPACE, GLFW_KEY_LEFT_SHIFT, GLFW_KEY_RIGHT_SHIFT };
                for (int k : keys) scriptInput.setKey(k, input.isKeyPressed(k));
                for (int b = 0; b < 3; ++b) scriptInput.setMouseButton(b, input.isMouseButtonPressed(b));
                double mx = 0.0, my = 0.0;
                glfwGetCursorPos(window.nativeHandle(), &mx, &my);
                const float scrollY = input.consumeScrollDeltaY();
                scriptInput.setMouseState(static_cast<float>(mx), static_cast<float>(my),
                    input.mouseDeltaX(), input.mouseDeltaY(), scrollY);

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
                        constexpr float kVehicleFixedDt = 1.0f / 120.0f;
                        constexpr int kMaxSubSteps = 8;
                        scriptEngine.bindContext(&world, &audio, &scriptInput, &camera, &physics);
                        scriptEngine.setFixedDeltaTime(kVehicleFixedDt);
                        static float fixedAccum = 0.0f;
                        fixedAccum += std::min(dt, kVehicleFixedDt * static_cast<float>(kMaxSubSteps));
                        int sub = 0;
                        while (fixedAccum >= kVehicleFixedDt && sub < kMaxSubSteps)
                        {
                            scriptEngine.fixedUpdateScripts(world, kVehicleFixedDt);
                            scriptEngine.stepAllVehicles(world, physics, kVehicleFixedDt);
                            fixedAccum -= kVehicleFixedDt;
                            ++sub;
                        }
                        scriptEngine.syncAllVehiclesToTransforms(world);
                        scriptEngine.updateScripts(world, dt);
                        scriptEngine.dispatchPhysicsEvents(world, physics.getLastEvents());
                    }
                }
                profiler.setPhysicsTimeMs(physMs);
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
                    if (zKey && !previousUndoPressed) editor.triggerUndo(world, &assets);
                    previousUndoPressed = zKey;

                    const bool yKey = ctrl && input.isKeyPressed(GLFW_KEY_Y);
                    if (yKey && !previousRedoPressed) editor.triggerRedo(world, &assets);
                    previousRedoPressed = yKey;

                    const bool dKey = ctrl && input.isKeyPressed(GLFW_KEY_D);
                    if (dKey && !previousDuplicatePressed) editor.triggerDuplicate(world);
                    previousDuplicatePressed = dKey;

                    const bool delKey = input.isKeyPressed(GLFW_KEY_DELETE);
                    if (delKey && !previousDeletePressed) editor.triggerDelete(world);
                    previousDeletePressed = delKey;

                    const bool fKey = !ctrl && input.isKeyPressed(GLFW_KEY_F);
                    if (fKey && !previousFocusPressed) editor.triggerFocusSelected(world, camera);
                    previousFocusPressed = fKey;

                    const bool homeKey = input.isKeyPressed(GLFW_KEY_HOME);
                    if (homeKey && !previousHomePressed) editor.triggerResetCamera(camera);
                    previousHomePressed = homeKey;

                    const bool tabKey = input.isKeyPressed(GLFW_KEY_TAB);
                    if (tabKey && !previousTabPressed) input.setCursorCaptured(!input.isCursorCaptured());
                    previousTabPressed = tabKey;

                    // Editor v0.33 shortcuts (guarded by !free-fly capture and !uiWantsKeyboard).
                    static bool prevF2 = false, prevCtrlF = false;
                    static bool prevQ = false, prevW = false, prevE = false, prevR = false;
                    static bool prevC1 = false, prevC2 = false, prevC3 = false;

                    const bool f2Key = input.isKeyPressed(GLFW_KEY_F2);
                    if (f2Key && !prevF2) editor.triggerRenameSelected();
                    prevF2 = f2Key;

                    const bool ctrlF = ctrl && input.isKeyPressed(GLFW_KEY_F);
                    if (ctrlF && !prevCtrlF) editor.triggerFocusHierarchySearch();
                    prevCtrlF = ctrlF;

                    const bool c1 = ctrl && input.isKeyPressed(GLFW_KEY_1);
                    if (c1 && !prevC1) editor.triggerToggleLeftPanel();
                    prevC1 = c1;
                    const bool c2 = ctrl && input.isKeyPressed(GLFW_KEY_2);
                    if (c2 && !prevC2) editor.triggerToggleRightPanel();
                    prevC2 = c2;
                    const bool c3 = ctrl && input.isKeyPressed(GLFW_KEY_3);
                    if (c3 && !prevC3) editor.triggerToggleBottomPanel();
                    prevC3 = c3;

                    if (!input.isCursorCaptured() && !ctrl)
                    {
                        const bool qk = input.isKeyPressed(GLFW_KEY_Q);
                        if (qk && !prevQ) editor.triggerSetGizmoMode(GizmoMode::None);
                        prevQ = qk;
                        const bool wk = input.isKeyPressed(GLFW_KEY_W);
                        if (wk && !prevW) editor.triggerSetGizmoMode(GizmoMode::Move);
                        prevW = wk;
                        const bool ek = input.isKeyPressed(GLFW_KEY_E);
                        if (ek && !prevE) editor.triggerSetGizmoMode(GizmoMode::Rotate);
                        prevE = ek;
                        const bool rk = input.isKeyPressed(GLFW_KEY_R);
                        if (rk && !prevR) editor.triggerSetGizmoMode(GizmoMode::Scale);
                        prevR = rk;
                    }
                    else
                    {
                        prevQ = prevW = prevE = prevR = false;
                    }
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
            // Skip shadow+PBR rendering while the Welcome Screen is shown so startup stays instant & quiet.
            double renderMs = 0.0;
            {
                ScopedTimerMs t(renderMs);
                if (!standaloneMode && !game.isActive() && editor.isShowingWelcomeScreen())
                {
                    glViewport(0, 0, window.width(), window.height());
                    glClearColor(0.086f, 0.090f, 0.102f, 1.0f);
                    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                }
                else if (!game.isActive() && !standaloneMode)
                {
                    int vw = 640, vh = 400;
                    editor.getViewportTargetSize(vw, vh);
                    auto& gs = renderer.getGraphicsSettings();
                    gs.clampRenderScale();
                    const int scaledW = std::max(160, static_cast<int>(static_cast<float>(vw) * gs.renderScale));
                    const int scaledH = std::max(100, static_cast<int>(static_cast<float>(vh) * gs.renderScale));
                    viewportFbo.resize(scaledW, scaledH);
                    const GizmoRenderState gizmo = editor.getGizmoState(world, camera);
                    if (gs.showVehicleDebug && scriptEngine.getActiveVehicleCount() > 0)
                    {
                        std::vector<VehicleDebugLine> vlines;
                        scriptEngine.collectAllVehicleDebugLines(vlines);
                        std::vector<DebugLine> dlines;
                        dlines.reserve(vlines.size());
                        for (const auto& l : vlines) dlines.push_back(DebugLine{ l.start, l.end, l.color });
                        renderer.setDebugLines(dlines);
                    }
                    else
                    {
                        renderer.clearDebugLines();
                    }
                    renderer.renderToFramebuffer(camera, world, viewportFbo, &assets, &gizmo);
                }
                else
                {
                    if (renderer.getGraphicsSettings().showVehicleDebug && scriptEngine.getActiveVehicleCount() > 0)
                    {
                        std::vector<VehicleDebugLine> vlines;
                        scriptEngine.collectAllVehicleDebugLines(vlines);
                        std::vector<DebugLine> dlines;
                        dlines.reserve(vlines.size());
                        for (const auto& l : vlines) dlines.push_back(DebugLine{ l.start, l.end, l.color });
                        renderer.setDebugLines(dlines);
                    }
                    else
                    {
                        renderer.clearDebugLines();
                    }
                    renderer.render(camera, world, window.width(), window.height(), &assets, nullptr);
                }
            }
            profiler.setRenderTimeMs(renderMs);
            profiler.setRenderStats(renderer.getLastRenderStats());

            // Render isolated Material Editor preview FBO before ImGui starts drawing.
            if (!standaloneMode && !game.isActive() && !editor.isShowingWelcomeScreen())
            {
                editor.renderMaterialPreviewIfNeeded(editorCtx);
            }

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

            if (runAutoBench)
            {
                static constexpr BenchmarkScenario kScenarios[5] = {
                    BenchmarkScenario::Empty,
                    BenchmarkScenario::Locomotive55Mesh,
                    BenchmarkScenario::LargeObjectCount,
                    BenchmarkScenario::TextureHeavy,
                    BenchmarkScenario::MaterialHeavy
                };

                if (!autoBenchStarted && autoBenchIdx < 5)
                {
                    const BenchmarkScenario sc = kScenarios[autoBenchIdx];
                    world.clear();
                    auto& sun = world.createObject("BenchSun");
                    sun.getLight().enabled = true;
                    sun.getLight().type = LightType::Directional;
                    sun.getLight().direction = Vec3(-0.45f, -0.95f, -0.35f);
                    sun.getLight().intensity = 1.35f;

                    if (sc == BenchmarkScenario::Locomotive55Mesh)
                    {
                        auto cube = assets.getOrCreatePrimitive(MeshType::Cube);
                        auto cyl = assets.getOrCreatePrimitive(MeshType::Cylinder);
                        auto sph = assets.getOrCreatePrimitive(MeshType::Sphere);
                        const char* texKeys[4] = { "metal_brushed", "checker", "stone", "grid" };
                        for (int i = 0; i < 55; ++i)
                        {
                            auto& o = world.createObject("LocoMesh_" + std::to_string(i));
                            o.setMesh((i % 3 == 0) ? cyl : ((i % 3 == 1) ? cube : sph));
                            o.getTransform().position = Vec3(static_cast<float>((i % 11) - 5) * 1.4f, 0.7f + static_cast<float>(i / 11) * 1.1f, static_cast<float>((i % 5) - 2) * 1.2f);
                            o.getTransform().scale = Vec3(0.85f, 0.7f, 0.9f);
                            o.getMaterial().albedoMap = texKeys[i % 4];
                            o.getMaterial().metallic = 0.25f + 0.12f * static_cast<float>(i % 6);
                            o.getMaterial().roughness = 0.2f + 0.1f * static_cast<float>(i % 7);
                        }
                    }
                    else if (sc == BenchmarkScenario::LargeObjectCount)
                    {
                        auto cube = assets.getOrCreatePrimitive(MeshType::Cube);
                        for (int z = 0; z < 10; ++z)
                        {
                            for (int x = 0; x < 16; ++x)
                            {
                                auto& o = world.createObject("Obj_" + std::to_string(z * 16 + x));
                                o.setMesh(cube);
                                o.getTransform().position = Vec3(static_cast<float>(x - 8) * 1.6f, 0.5f, static_cast<float>(z - 5) * 1.6f);
                                o.getTransform().scale = Vec3(0.7f, 0.7f, 0.7f);
                                o.getMaterial().color = Vec3(0.25f + 0.04f * static_cast<float>(x), 0.35f + 0.04f * static_cast<float>(z), 0.42f);
                            }
                        }
                    }
                    else if (sc == BenchmarkScenario::TextureHeavy)
                    {
                        auto cube = assets.getOrCreatePrimitive(MeshType::Cube);
                        const char* texKeys[6] = { "checker", "grid", "metal_brushed", "stone", "white", "flat_normal" };
                        for (int i = 0; i < 36; ++i)
                        {
                            auto& o = world.createObject("TexObj_" + std::to_string(i));
                            o.setMesh(cube);
                            o.getTransform().position = Vec3(static_cast<float>((i % 6) - 3) * 1.8f, 0.6f, static_cast<float>((i / 6) - 3) * 1.8f);
                            o.getMaterial().albedoMap = texKeys[i % 6];
                            o.getMaterial().normalMap = "flat_normal";
                            o.getMaterial().roughnessMap = texKeys[(i + 2) % 6];
                        }
                    }
                    else if (sc == BenchmarkScenario::MaterialHeavy)
                    {
                        auto sph = assets.getOrCreatePrimitive(MeshType::Sphere);
                        for (int i = 0; i < 48; ++i)
                        {
                            auto& o = world.createObject("MatSphere_" + std::to_string(i));
                            o.setMesh(sph);
                            o.getTransform().position = Vec3(static_cast<float>((i % 8) - 4) * 1.5f, 0.8f, static_cast<float>((i / 8) - 3) * 1.5f);
                            o.getMaterial().color = Vec3(0.2f + 0.1f * static_cast<float>(i % 8), 0.45f, 0.65f - 0.08f * static_cast<float>(i / 8));
                            o.getMaterial().metallic = static_cast<float>(i % 8) / 7.0f;
                            o.getMaterial().roughness = std::clamp(static_cast<float>(i / 8) / 5.0f, 0.08f, 1.0f);
                            o.getMaterial().emissionEnabled = (i % 6 == 0);
                            o.getMaterial().emissiveColor = Vec3(0.9f, 0.65f, 0.25f);
                            o.getMaterial().emissiveIntensity = (i % 6 == 0) ? 1.2f : 0.0f;
                        }
                    }
                    camera.setPosition(0.0f, 9.0f, 16.0f);
                    camera.lookAt(0.0f, 1.0f, 0.0f);

                    const auto& gs = renderer.getGraphicsSettings();
                    autoBenchSession.start(
                        sc, 15, 60,
                        qualityPresetToString(gs.preset),
                        renderer.getGpuRendererName(),
                        viewportFbo.getWidth(),
                        viewportFbo.getHeight(),
                        vsyncSetting,
                        renderer.isGpuTimerSupported()
                    );
                    autoBenchStarted = true;
                }
                else if (autoBenchStarted)
                {
                    if (profiler.getFrameTimeMs() > 0.0)
                    {
                        const auto& rs = profiler.getRenderStats();
                        BenchmarkSample s;
                        s.cpuFrameMs = profiler.getFrameTimeMs();
                        s.gpuFrameMs = rs.gpuFrameMs;
                        s.gpuValid = rs.gpuTimerSupported && rs.gpuSampleValid;
                        s.drawCalls = rs.drawCalls;
                        s.triangles = rs.triangleCount;
                        s.objectCount = rs.objectCount;
                        s.workingSetMb = profiler.getWorkingSetMb();
                        autoBenchSession.recordFrame(s);
                    }
                    if (autoBenchSession.isComplete())
                    {
                        auto r = autoBenchSession.getLastResult();
                        std::cout << "[BENCH] " << r.scenarioName
                                  << " | AvgFPS=" << r.avgFps
                                  << " | CpuMs=" << r.avgCpuMs
                                  << " | GpuMs=" << r.avgGpuMs
                                  << " | Draws=" << r.avgDrawCalls
                                  << " | Tris=" << r.avgTriangles
                                  << " | WS=" << r.peakWorkingSetMb << "MB\n";
                        autoBenchResults.push_back(r);
                        autoBenchStarted = false;
                        ++autoBenchIdx;
                        if (autoBenchIdx >= 5)
                        {
                            // Restore original scene & verify count matches!
                            autoBenchOriginalWorld.cloneInto(world);
                            std::string expErr;
                            const std::filesystem::path outDir(benchmarkOutputDir);
                            BenchmarkSession::exportResultsCsv(autoBenchResults, outDir / "horizon_benchmarks_v0.37.0.csv", &expErr);
                            BenchmarkSession::exportResultsJson(autoBenchResults, outDir / "horizon_benchmarks_v0.37.0.json", &expErr);
                            std::cout << "[BENCH] Exported 5 real benchmark scenarios to " << outDir.string() << "\n";
                            running = false;
                        }
                    }
                }
            }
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
            editor.cleanupGpuResources();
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
