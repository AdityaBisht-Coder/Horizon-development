#include "horizon/Editor/Editor.hpp"

#include "horizon/Core/Logger.hpp"
#include "horizon/Core/Version.hpp"
#include "horizon/Editor/EditorTheme.hpp"
#include "horizon/Game/PlayableGame.hpp"
#include "horizon/Scene/GameObject.hpp"
#include "horizon/Scene/Prefab.hpp"
#include "horizon/Scene/SceneSerializer.hpp"

#include "imgui.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

namespace horizon
{
    namespace
    {
        std::string toLowerCopy(std::string s)
        {
            std::transform(s.begin(), s.end(), s.begin(),
                [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
            return s;
        }

        void copyToBuffer(char* buffer, std::size_t bufferSize, const std::string& text)
        {
            if (bufferSize == 0) return;
            std::snprintf(buffer, bufferSize, "%s", text.c_str());
        }

        const ImVec4 kBrassCol(Palette::kBrassR, Palette::kBrassG, Palette::kBrassB, 1.0f);
        const ImVec4 kBrassBright(Palette::kBrassHoverR, Palette::kBrassHoverG, Palette::kBrassHoverB, 1.0f);
        const ImVec4 kSilverCol(Palette::kSilverR, Palette::kSilverG, Palette::kSilverB, 1.0f);
    }

    // =============================================================
    // WORKSPACE LAYOUT PERSISTENCE
    // =============================================================

    void Editor::loadWorkspaceLayout()
    {
        layoutLoaded = true;
        std::ifstream f("editor_layout.ini");
        if (!f.is_open()) return;
        std::string key;
        while (f >> key)
        {
            if (key == "leftWidth") f >> leftWidth;
            else if (key == "rightWidth") f >> rightWidth;
            else if (key == "bottomHeight") f >> bottomHeight;
            else if (key == "activeBottomTab") f >> activeBottomTab;
            else if (key == "showLeft") f >> showLeftPanel;
            else if (key == "showRight") f >> showRightPanel;
            else if (key == "showBottom") f >> showBottomPanel;
            else if (key == "snap") f >> snapEnabled;
            else if (key == "gridSnap") f >> gridSnap;
            else if (key == "angleSnap") f >> angleSnap;
        }
        leftWidth = std::clamp(leftWidth, 180.0f, 480.0f);
        rightWidth = std::clamp(rightWidth, 240.0f, 520.0f);
        bottomHeight = std::clamp(bottomHeight, 120.0f, 420.0f);
    }

    void Editor::saveWorkspaceLayout() const
    {
        std::ofstream f("editor_layout.ini", std::ios::out | std::ios::trunc);
        if (!f.is_open()) return;
        f << "leftWidth " << leftWidth << "\n";
        f << "rightWidth " << rightWidth << "\n";
        f << "bottomHeight " << bottomHeight << "\n";
        f << "activeBottomTab " << activeBottomTab << "\n";
        f << "showLeft " << (showLeftPanel ? 1 : 0) << "\n";
        f << "showRight " << (showRightPanel ? 1 : 0) << "\n";
        f << "showBottom " << (showBottomPanel ? 1 : 0) << "\n";
        f << "snap " << (snapEnabled ? 1 : 0) << "\n";
        f << "gridSnap " << gridSnap << "\n";
        f << "angleSnap " << angleSnap << "\n";
    }

    // =============================================================
    // SELECTION HELPERS
    // =============================================================

    bool Editor::isSelected(std::uint64_t id) const
    {
        return std::find(selectedIds.begin(), selectedIds.end(), id) != selectedIds.end();
    }

    void Editor::selectSingle(std::uint64_t id)
    {
        selectedIds.clear();
        if (id != 0) selectedIds.push_back(id);
        selectedObjectId = id;
    }

    void Editor::toggleSelection(std::uint64_t id)
    {
        auto it = std::find(selectedIds.begin(), selectedIds.end(), id);
        if (it != selectedIds.end())
        {
            selectedIds.erase(it);
            selectedObjectId = selectedIds.empty() ? 0 : selectedIds.back();
        }
        else
        {
            selectedIds.push_back(id);
            selectedObjectId = id;
        }
    }

    void Editor::clearSelection()
    {
        selectedIds.clear();
        selectedObjectId = 0;
        lastEditedObjectId = 0;
    }

    GizmoRenderState Editor::getGizmoState() const noexcept
    {
        return GizmoRenderState{ selectedObjectId, gizmoMode, gizmoSpace, !gameViewMode && selectedObjectId != 0 };
    }

    void Editor::getViewportTargetSize(int& outW, int& outH) const noexcept
    {
        outW = std::max(64, viewportWidth);
        outH = std::max(64, viewportHeight);
    }

    // =============================================================
    // DRAG & DROP ASSET IMPORT
    // =============================================================

    void Editor::handleDroppedFiles(const std::vector<std::string>& paths, EditorContext& ctx)
    {
        for (const auto& raw : paths)
        {
            const std::filesystem::path p(raw);
            const std::string ext = toLowerCopy(p.extension().string());
            std::string err;

            if (ext == ".obj")
            {
                if (auto mesh = ctx.assets.loadObjMesh(raw, &err))
                {
                    pushUndoSnapshot(ctx.world);
                    GameObject& obj = ctx.world.createObject(ctx.world.generateUniqueName(p.stem().string()));
                    obj.setMesh(mesh);
                    selectSingle(obj.getId());
                    markDirty("Imported OBJ: " + obj.getName());
                    Logger::instance().info("Dropped OBJ imported: " + raw);
                }
                else Logger::instance().error("OBJ drop failed: " + err);
            }
            else if (ext == ".bmp" || ext == ".tga" || ext == ".ppm")
            {
                if (auto tex = ctx.assets.loadTexture(raw, {}, &err))
                {
                    if (GameObject* sel = ctx.world.findObjectById(selectedObjectId))
                    {
                        sel->getMaterial().albedoMap = tex->name;
                        markDirty("Applied texture: " + tex->name);
                    }
                    Logger::instance().info("Dropped texture loaded: " + tex->name);
                }
                else Logger::instance().error("Texture drop failed: " + err);
            }
            else if (ext == ".wav")
            {
                if (ctx.audio.loadWavFile(p.stem().string(), raw, &err))
                    Logger::instance().info("Dropped WAV loaded: " + p.stem().string());
                else Logger::instance().error("WAV drop failed: " + err);
            }
            else if (ext == ".hscene")
            {
                pendingScenePath = p;
                pendingSceneAction = PendingSceneAction::LoadScene;
                if (sceneDirty) showUnsavedChangesPopup = true;
                else performPendingAction(ctx);
            }
            else if (ext == ".hprefab")
            {
                if (GameObject* spawned = Prefab::spawnFromFile(ctx.world, p, Vec3(0, 1, 0), &err))
                {
                    selectSingle(spawned->getId());
                    markDirty("Spawned prefab: " + spawned->getName());
                }
            }
            else if (ext == ".dll")
            {
                if (ctx.scripts.loadAssembly(p, &err))
                    copyToBuffer(scriptDllBuffer, sizeof(scriptDllBuffer), raw);
            }
        }
    }

    // =============================================================
    // UNDO / REDO / COMMANDS
    // =============================================================

    void Editor::resetHistory()
    {
        history.clear();
        pendingTransformUndo = false;
    }

    void Editor::pushUndoSnapshot(const World& world) { history.pushSnapshot(world); }
    void Editor::markDirty(const std::string& message) { sceneDirty = true; sceneStatusMessage = message; }

    void Editor::triggerSave(EditorContext& ctx)
    {
        if (!ctx.game.isActive()) saveCurrentScene(ctx.world, false);
    }

    void Editor::triggerUndo(World& world)
    {
        if (history.undo(world))
        {
            if (world.findObjectById(selectedObjectId) == nullptr) clearSelection();
            markDirty("Undo applied.");
        }
    }

    void Editor::triggerRedo(World& world)
    {
        if (history.redo(world))
        {
            if (world.findObjectById(selectedObjectId) == nullptr) clearSelection();
            markDirty("Redo applied.");
        }
    }

    void Editor::triggerDuplicate(World& world)
    {
        if (selectedIds.empty()) return;
        pushUndoSnapshot(world);
        std::vector<std::uint64_t> created;
        for (std::uint64_t id : selectedIds)
        {
            if (GameObject* copy = world.duplicateObject(id)) created.push_back(copy->getId());
        }
        if (!created.empty())
        {
            selectedIds = created;
            selectedObjectId = created.back();
            markDirty("Duplicated " + std::to_string(created.size()) + " object(s).");
        }
    }

    void Editor::triggerDelete(World& world)
    {
        if (selectedIds.empty()) return;
        pushUndoSnapshot(world);
        std::size_t removed = 0;
        for (std::uint64_t id : selectedIds)
        {
            if (world.removeObject(id)) ++removed;
        }
        clearSelection();
        if (removed > 0) markDirty("Deleted " + std::to_string(removed) + " object(s).");
    }

    // =============================================================
    // SCENE STORAGE
    // =============================================================

    void Editor::refreshSceneList()
    {
        std::string err;
        if (!sceneStorage.ensureDirectories(&err))
        {
            sceneStatusMessage = "Storage error: " + err;
            return;
        }
        savedScenes = sceneStorage.listScenes(&err);
        sceneStorageInitialized = true;
    }

    bool Editor::saveCurrentScene(World& world, bool saveAs)
    {
        std::filesystem::path targetPath;
        std::string err;
        if (saveAs || currentScenePath.empty())
        {
            if (!sceneStorage.getScenePath(sceneName, targetPath, &err))
            {
                sceneStatusMessage = "Invalid scene name: " + err;
                return false;
            }
            if (std::filesystem::exists(targetPath) && targetPath != std::filesystem::path(currentScenePath))
            {
                sceneStatusMessage = "Scene name already exists.";
                return false;
            }
        }
        else targetPath = currentScenePath;

        if (!sceneStorage.ensureDirectories(&err)) { sceneStatusMessage = err; return false; }
        if (!SceneSerializer::save(world, targetPath.string(), &err))
        {
            sceneStatusMessage = "Save failed: " + err;
            Logger::instance().error(sceneStatusMessage);
            return false;
        }

        currentScenePath = targetPath.string();
        copyToBuffer(sceneName, sizeof(sceneName), targetPath.stem().string());
        sceneDirty = false;
        sceneStatusMessage = "Saved " + targetPath.filename().string();
        Logger::instance().info(sceneStatusMessage);
        refreshSceneList();
        return true;
    }

    bool Editor::loadScene(const std::filesystem::path& path, World& world)
    {
        std::string err;
        if (!SceneSerializer::load(path.string(), world, &err))
        {
            sceneStatusMessage = "Load failed: " + err;
            Logger::instance().error(sceneStatusMessage);
            return false;
        }
        currentScenePath = path.string();
        selectedScenePath = path;
        sceneDirty = false;
        clearSelection();
        resetHistory();
        copyToBuffer(sceneName, sizeof(sceneName), path.stem().string());
        sceneStatusMessage = "Loaded " + path.filename().string();
        Logger::instance().info(sceneStatusMessage);
        refreshSceneList();
        return true;
    }

    void Editor::performPendingAction(EditorContext& ctx)
    {
        if (pendingSceneAction == PendingSceneAction::NewScene)
        {
            ctx.world.clear();
            clearSelection();
            currentScenePath.clear();
            sceneDirty = false;
            resetHistory();
            copyToBuffer(sceneName, sizeof(sceneName), "Untitled");
            sceneStatusMessage = "New empty scene created.";
        }
        else if (pendingSceneAction == PendingSceneAction::LoadScene)
        {
            loadScene(pendingScenePath, ctx.world);
        }
        else if (pendingSceneAction == PendingSceneAction::LoadDemoScene)
        {
            PlayableGame::buildDemoScene(ctx.world, ctx.assets);
            clearSelection();
            currentScenePath.clear();
            sceneDirty = true;
            resetHistory();
            copyToBuffer(sceneName, sizeof(sceneName), "SkyCollector");
            ctx.camera.setPosition(0.0f, 7.5f, 14.5f);
            ctx.camera.lookAt(0.0f, 1.0f, -1.5f);
            sceneStatusMessage = "Loaded Sky Collector PBR demo.";
        }
        pendingSceneAction = PendingSceneAction::None;
        pendingScenePath.clear();
    }

    void Editor::createPrimitiveObject(World& world, AssetManager& assets, MeshType type, const std::string& baseName)
    {
        auto mesh = assets.getOrCreatePrimitive(type);
        if (!mesh) return;
        pushUndoSnapshot(world);
        const std::string name = world.generateUniqueName(baseName);
        GameObject& obj = world.createObject(name);
        obj.getTransform().position = Vec3(0.0f, 0.5f, 0.0f);
        obj.getMaterial().color = Vec3(Palette::kBrassR, Palette::kBrassG, Palette::kBrassB);
        obj.setMesh(mesh);
        selectSingle(obj.getId());
        markDirty("Created " + name);
    }

    void Editor::createLightObject(World& world)
    {
        pushUndoSnapshot(world);
        const std::string name = world.generateUniqueName("PointLight");
        GameObject& obj = world.createObject(name);
        obj.getTransform().position = Vec3(0.0f, 3.5f, 0.0f);
        obj.getTransform().scale = Vec3(0.4f, 0.4f, 0.4f);
        obj.getMaterial().color = Vec3(0.95f, 0.78f, 0.45f);
        obj.getMaterial().unlit = true;
        obj.getMaterial().emissiveColor = obj.getMaterial().color;
        obj.getMaterial().emissiveIntensity = 1.5f;
        obj.getLight().enabled = true;
        obj.getLight().type = LightType::Point;
        obj.getLight().color = obj.getMaterial().color;
        obj.getLight().intensity = 2.4f;
        obj.getLight().range = 16.0f;
        selectSingle(obj.getId());
        markDirty("Created " + name);
    }

    void Editor::createEmptyObject(World& world)
    {
        pushUndoSnapshot(world);
        GameObject& obj = world.createObject(world.generateUniqueName("EmptyObject"));
        selectSingle(obj.getId());
        markDirty("Created " + obj.getName());
    }

    // =============================================================
    // MAIN IDE SHELL RENDER
    // =============================================================

    void Editor::render(EditorContext& ctx)
    {
        if (!layoutLoaded) loadWorkspaceLayout();
        if (!sceneStorageInitialized) refreshSceneList();

        if (ctx.game.isActive())
        {
            renderPlayModeHud(ctx);
            return;
        }

        const float W = static_cast<float>(std::max(640, ctx.windowWidth));
        const float H = static_cast<float>(std::max(400, ctx.windowHeight));
        constexpr float kMenuH = 24.0f;
        constexpr float kToolbarH = 38.0f;
        constexpr float kStatusH = 24.0f;

        renderMenuBar(ctx);
        renderToolbar(ctx);

        const float bodyY = kMenuH + kToolbarH;
        const float bodyH = std::max(150.0f, H - bodyY - kStatusH);
        const float actualBottomH = showBottomPanel ? std::min(bottomHeight, bodyH * 0.45f) : 0.0f;
        const float upperH = std::max(120.0f, bodyH - actualBottomH);
        const float actualLeftW = showLeftPanel ? std::min(leftWidth, W * 0.30f) : 0.0f;
        const float actualRightW = showRightPanel ? std::min(rightWidth, W * 0.34f) : 0.0f;
        const float centerW = std::max(220.0f, W - actualLeftW - actualRightW);

        if (showLeftPanel) renderHierarchySidebar(ctx, bodyY, upperH);
        renderViewportPanel(ctx, actualLeftW, bodyY, centerW, upperH);
        if (showRightPanel) renderInspectorSidebar(ctx, actualLeftW + centerW, bodyY, actualRightW, upperH);
        if (showBottomPanel) renderBottomDrawer(ctx, 0.0f, bodyY + upperH, W, actualBottomH);
        renderStatusBar(ctx, kStatusH);

        renderUnsavedPopup(ctx);
        renderAboutPopup();
        renderNewProjectPopup(ctx);
    }

    void Editor::renderMenuBar(EditorContext& ctx)
    {
        if (!ImGui::BeginMainMenuBar()) return;

        ImGui::TextColored(kBrassBright, "HORIZON");
        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();

        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem("New Project...")) showNewProjectPopup = true;
            if (ImGui::MenuItem("New Scene"))
            {
                pendingSceneAction = PendingSceneAction::NewScene;
                if (sceneDirty) showUnsavedChangesPopup = true; else performPendingAction(ctx);
            }
            if (ImGui::MenuItem("Load Sky Collector Demo"))
            {
                pendingSceneAction = PendingSceneAction::LoadDemoScene;
                if (sceneDirty) showUnsavedChangesPopup = true; else performPendingAction(ctx);
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Save Scene", "Ctrl+S")) saveCurrentScene(ctx.world, false);
            if (ImGui::MenuItem("Save Scene As...")) saveCurrentScene(ctx.world, true);
            if (ImGui::MenuItem("Save Workspace Layout")) saveWorkspaceLayout();
            ImGui::Separator();
            if (ImGui::MenuItem("Exit", "ESC")) ctx.exitRequested = true;
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Edit"))
        {
            if (ImGui::MenuItem("Undo", "Ctrl+Z", false, history.canUndo())) triggerUndo(ctx.world);
            if (ImGui::MenuItem("Redo", "Ctrl+Y", false, history.canRedo())) triggerRedo(ctx.world);
            ImGui::Separator();
            if (ImGui::MenuItem("Duplicate", "Ctrl+D", false, !selectedIds.empty())) triggerDuplicate(ctx.world);
            if (ImGui::MenuItem("Delete", "Del", false, !selectedIds.empty())) triggerDelete(ctx.world);
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Create"))
        {
            if (ImGui::MenuItem("Cube")) createPrimitiveObject(ctx.world, ctx.assets, MeshType::Cube, "Cube");
            if (ImGui::MenuItem("Plane")) createPrimitiveObject(ctx.world, ctx.assets, MeshType::Plane, "Plane");
            if (ImGui::MenuItem("Sphere")) createPrimitiveObject(ctx.world, ctx.assets, MeshType::Sphere, "Sphere");
            if (ImGui::MenuItem("Cylinder")) createPrimitiveObject(ctx.world, ctx.assets, MeshType::Cylinder, "Cylinder");
            if (ImGui::MenuItem("Pyramid")) createPrimitiveObject(ctx.world, ctx.assets, MeshType::Pyramid, "Pyramid");
            ImGui::Separator();
            if (ImGui::MenuItem("Point Light")) createLightObject(ctx.world);
            if (ImGui::MenuItem("Empty Object")) createEmptyObject(ctx.world);
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Play"))
        {
            if (ImGui::MenuItem("Play Mode (Sky Collector)", "F5"))
                ctx.game.startSession(ctx.world, ctx.assets, ctx.camera, ctx.audio, true);
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Build"))
        {
            if (ImGui::MenuItem("Open Build & Export Panel"))
            {
                showBottomPanel = true;
                activeBottomTab = 4;
            }
            if (ImGui::MenuItem("Generate C# .csproj"))
            {
                std::string err;
                const auto coreDll = ScriptEngine::findManagedFile("Horizon.Core.dll");
                ScriptCompiler::generateCsProj("scripts/GameScripts.csproj", ctx.project.name, coreDll, &err);
                Logger::instance().info("Generated scripts/GameScripts.csproj");
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("View"))
        {
            ImGui::MenuItem("Hierarchy Sidebar", nullptr, &showLeftPanel);
            ImGui::MenuItem("Inspector Sidebar", nullptr, &showRightPanel);
            ImGui::MenuItem("Bottom Drawer", nullptr, &showBottomPanel);
            ImGui::Separator();
            if (ImGui::MenuItem("Assets")) { showBottomPanel = true; activeBottomTab = 0; }
            if (ImGui::MenuItem("Console")) { showBottomPanel = true; activeBottomTab = 1; }
            if (ImGui::MenuItem("Profiler")) { showBottomPanel = true; activeBottomTab = 2; }
            if (ImGui::MenuItem("C# Scripting")) { showBottomPanel = true; activeBottomTab = 3; }
            if (ImGui::MenuItem("Build & Export")) { showBottomPanel = true; activeBottomTab = 4; }
            if (ImGui::MenuItem("Graphics & Lighting")) { showBottomPanel = true; activeBottomTab = 5; }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Help"))
        {
            if (ImGui::MenuItem("About Horizon Engine")) showAboutPopup = true;
            ImGui::EndMenu();
        }

        ImGui::EndMainMenuBar();
    }

    void Editor::renderToolbar(EditorContext& ctx)
    {
        const float W = static_cast<float>(std::max(640, ctx.windowWidth));
        ImGui::SetNextWindowPos(ImVec2(0.0f, 24.0f));
        ImGui::SetNextWindowSize(ImVec2(W, 38.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 6.0f));
        ImGui::Begin("##HorizonToolbar", nullptr,
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);

        if (ImGui::Button("New")) { pendingSceneAction = PendingSceneAction::NewScene; if (sceneDirty) showUnsavedChangesPopup = true; else performPendingAction(ctx); }
        ImGui::SameLine();
        if (ImGui::Button("Save")) saveCurrentScene(ctx.world, false);
        ImGui::SameLine();
        if (ImGui::Button("Undo")) triggerUndo(ctx.world);
        ImGui::SameLine();
        if (ImGui::Button("Redo")) triggerRedo(ctx.world);

        ImGui::SameLine(); ImGui::TextDisabled("|"); ImGui::SameLine();

        auto modeBtn = [&](const char* label, GizmoMode m) {
            const bool active = (gizmoMode == m);
            if (active) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(Palette::kBrassActiveR, Palette::kBrassActiveG, Palette::kBrassActiveB, 1.0f));
            if (ImGui::Button(label)) gizmoMode = m;
            if (active) ImGui::PopStyleColor();
            ImGui::SameLine();
        };
        modeBtn("Move", GizmoMode::Move);
        modeBtn("Rotate", GizmoMode::Rotate);
        modeBtn("Scale", GizmoMode::Scale);

        if (ImGui::Button(gizmoSpace == GizmoSpace::Global ? "Global" : "Local"))
            gizmoSpace = (gizmoSpace == GizmoSpace::Global) ? GizmoSpace::Local : GizmoSpace::Global;
        ImGui::SameLine();
        ImGui::Checkbox("Snap", &snapEnabled);

        ImGui::SameLine(); ImGui::TextDisabled("|"); ImGui::SameLine();

        if (ImGui::Button(gameViewMode ? "Game View" : "Scene View"))
            gameViewMode = !gameViewMode;
        ImGui::SameLine();
        const bool isOrtho = (ctx.camera.getProjectionMode() == ProjectionMode::Orthographic);
        if (ImGui::Button(isOrtho ? "Ortho" : "Persp"))
            ctx.camera.setProjectionMode(isOrtho ? ProjectionMode::Perspective : ProjectionMode::Orthographic);

        ImGui::SameLine(std::max(ImGui::GetCursorPosX() + 18.0f, W - 210.0f));
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.55f, 0.43f, 0.21f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kBrassCol);
        if (ImGui::Button("PLAY (F5)", ImVec2(92.0f, 0.0f)))
            ctx.game.startSession(ctx.world, ctx.assets, ctx.camera, ctx.audio, true);
        ImGui::PopStyleColor(2);
        ImGui::SameLine();
        if (ImGui::Button("Export", ImVec2(76.0f, 0.0f)))
        {
            showBottomPanel = true;
            activeBottomTab = 4;
        }

        ImGui::End();
        ImGui::PopStyleVar();
    }

    void Editor::renderHierarchySidebar(EditorContext& ctx, float y, float h)
    {
        ImGui::SetNextWindowPos(ImVec2(0.0f, y));
        ImGui::SetNextWindowSize(ImVec2(leftWidth, h));
        ImGui::Begin("Hierarchy", &showLeftPanel,
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);

        if (ImGui::SmallButton("+ Cube")) createPrimitiveObject(ctx.world, ctx.assets, MeshType::Cube, "Cube");
        ImGui::SameLine();
        if (ImGui::SmallButton("+ Sphere")) createPrimitiveObject(ctx.world, ctx.assets, MeshType::Sphere, "Sphere");
        ImGui::SameLine();
        if (ImGui::SmallButton("+ Light")) createLightObject(ctx.world);

        ImGui::InputTextWithHint("##HFilter", "Search scene...", hierarchyFilter, sizeof(hierarchyFilter));
        const std::string filterLower = toLowerCopy(hierarchyFilter);
        ImGui::Separator();

        ImGui::BeginChild("HierarchyList", ImVec2(0, -110.0f), false);
        for (const auto& obj : ctx.world.getObjects())
        {
            if (!obj) continue;
            if (!filterLower.empty() &&
                toLowerCopy(obj->getName()).find(filterLower) == std::string::npos &&
                toLowerCopy(obj->getTag()).find(filterLower) == std::string::npos)
                continue;

            bool vis = obj->isVisible();
            const std::string visId = "##v" + std::to_string(obj->getId());
            if (ImGui::Checkbox(visId.c_str(), &vis))
            {
                obj->setVisible(vis);
                markDirty("Visibility changed.");
            }
            ImGui::SameLine();

            const std::string prefix = obj->getParentId() != 0 ? "  - " : "";
            const std::string badge = obj->getLight().enabled ? " [L]" :
                                      (!obj->getScripts().empty() ? " [C#]" :
                                      (obj->getPhysics().enabled ? " [P]" : ""));
            const std::string label = prefix + obj->getName() + badge + "##" + std::to_string(obj->getId());

            if (ImGui::Selectable(label.c_str(), isSelected(obj->getId())))
            {
                if (ImGui::GetIO().KeyCtrl) toggleSelection(obj->getId());
                else selectSingle(obj->getId());
            }

            if (ImGui::BeginPopupContextItem())
            {
                selectSingle(obj->getId());
                if (ImGui::MenuItem("Duplicate")) triggerDuplicate(ctx.world);
                if (ImGui::MenuItem("Delete")) triggerDelete(ctx.world);
                ImGui::Separator();
                if (ImGui::MenuItem("Focus Camera"))
                {
                    const Vec3 p = ctx.world.getWorldPosition(*obj);
                    ctx.camera.setPosition(p.x, p.y + 2.5f, p.z + 6.0f);
                    ctx.camera.lookAt(p.x, p.y, p.z);
                }
                if (ImGui::MenuItem("Save as Prefab"))
                {
                    std::string err;
                    Prefab::saveObjectToFile(ctx.world, obj->getId(), prefabPathBuffer, &err);
                    Logger::instance().info("Saved prefab: " + std::string(prefabPathBuffer));
                }
                ImGui::EndPopup();
            }
        }
        ImGui::EndChild();

        ImGui::Separator();
        ImGui::TextDisabled("Saved Scenes");
        ImGui::SameLine();
        if (ImGui::SmallButton("Refresh")) refreshSceneList();
        ImGui::BeginChild("QuickScenes", ImVec2(0, 0), true);
        for (const auto& sp : savedScenes)
        {
            const std::string lbl = sp.filename().string() + "##" + sp.string();
            if (ImGui::Selectable(lbl.c_str(), selectedScenePath == sp, ImGuiSelectableFlags_AllowDoubleClick))
            {
                selectedScenePath = sp;
                if (ImGui::IsMouseDoubleClicked(0))
                {
                    pendingScenePath = sp;
                    pendingSceneAction = PendingSceneAction::LoadScene;
                    if (sceneDirty) showUnsavedChangesPopup = true; else performPendingAction(ctx);
                }
            }
        }
        ImGui::EndChild();

        ImGui::End();
    }

    void Editor::renderViewportPanel(EditorContext& ctx, float x, float y, float w, float h)
    {
        ImGui::SetNextWindowPos(ImVec2(x, y));
        ImGui::SetNextWindowSize(ImVec2(w, h));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(4.0f, 4.0f));
        ImGui::Begin(gameViewMode ? "Game Viewport" : "Scene Viewport", nullptr,
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);

        const ImVec2 avail = ImGui::GetContentRegionAvail();
        viewportWidth = std::max(64, static_cast<int>(avail.x));
        viewportHeight = std::max(64, static_cast<int>(avail.y));

        if (ctx.viewportFbo.isValid() && ctx.viewportFbo.getColorTexture() != 0)
        {
            const ImTextureID texId = static_cast<ImTextureID>(static_cast<std::uintptr_t>(ctx.viewportFbo.getColorTexture()));
            ImGui::Image(texId, avail, ImVec2(0, 1), ImVec2(1, 0));
            viewportHovered = ImGui::IsItemHovered();
        }
        else
        {
            viewportHovered = false;
            ImGui::TextDisabled("Viewport framebuffer initializing...");
        }

        ImGui::End();
        ImGui::PopStyleVar();
    }

    void Editor::renderInspectorSidebar(EditorContext& ctx, float x, float y, float w, float h)
    {
        ImGui::SetNextWindowPos(ImVec2(x, y));
        ImGui::SetNextWindowSize(ImVec2(w, h));
        ImGui::Begin("Inspector", &showRightPanel,
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);

        GameObject* selected = ctx.world.findObjectById(selectedObjectId);
        if (!selected)
        {
            ImGui::TextDisabled("Select an object in the Hierarchy.");
            ImGui::End();
            return;
        }

        if (selectedIds.size() > 1)
        {
            ImGui::TextColored(kBrassCol, "%llu objects selected", static_cast<unsigned long long>(selectedIds.size()));
            ImGui::Separator();
        }

        if (lastEditedObjectId != selected->getId())
        {
            copyToBuffer(objectNameBuffer, sizeof(objectNameBuffer), selected->getName());
            copyToBuffer(objectTagBuffer, sizeof(objectTagBuffer), selected->getTag());
            lastEditedObjectId = selected->getId();
        }

        ImGui::TextDisabled("ID %llu", static_cast<unsigned long long>(selected->getId()));
        ImGui::SameLine();
        bool vis = selected->isVisible();
        if (ImGui::Checkbox("Visible", &vis)) { selected->setVisible(vis); markDirty("Visibility changed."); }

        if (ImGui::InputText("Name", objectNameBuffer, sizeof(objectNameBuffer)) && std::strlen(objectNameBuffer) > 0)
        { selected->setName(objectNameBuffer); markDirty("Renamed object."); }
        if (ImGui::InputText("Tag", objectTagBuffer, sizeof(objectTagBuffer)))
        { selected->setTag(objectTagBuffer); markDirty("Tag updated."); }

        if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen))
        {
            auto& t = selected->getTransform();
            bool ch = false;
            const float step = snapEnabled ? gridSnap : 0.05f;
            const float rotStep = snapEnabled ? angleSnap : 0.5f;
            ch |= ImGui::DragFloat3("Position", &t.position.x, step);
            ch |= ImGui::DragFloat3("Rotation", &t.rotation.x, rotStep);
            ch |= ImGui::DragFloat3("Scale", &t.scale.x, 0.05f, 0.01f, 100.0f);
            if (ch)
            {
                if (!pendingTransformUndo) { pushUndoSnapshot(ctx.world); pendingTransformUndo = true; }
                if (snapEnabled)
                {
                    t.position.x = std::round(t.position.x / gridSnap) * gridSnap;
                    t.position.y = std::round(t.position.y / gridSnap) * gridSnap;
                    t.position.z = std::round(t.position.z / gridSnap) * gridSnap;
                }
                markDirty("Transform changed.");
            }
            if (ImGui::IsMouseReleased(0)) pendingTransformUndo = false;
            if (ImGui::SmallButton("Reset Transform"))
            {
                pushUndoSnapshot(ctx.world);
                t.position = Vec3(0,0,0); t.rotation = Vec3(0,0,0); t.scale = Vec3(1,1,1);
                markDirty("Transform reset.");
            }
        }

        if (ImGui::CollapsingHeader("Mesh"))
        {
            const MeshType ct = selected->getMesh() ? selected->getMesh()->getType() : MeshType::None;
            if (ImGui::BeginCombo("Type", meshTypeToString(ct).c_str()))
            {
                for (MeshType mt : { MeshType::None, MeshType::Cube, MeshType::Plane, MeshType::Sphere, MeshType::Cylinder, MeshType::Pyramid })
                {
                    if (ImGui::Selectable(meshTypeToString(mt).c_str(), ct == mt))
                    {
                        pushUndoSnapshot(ctx.world);
                        selected->setMesh(mt == MeshType::None ? nullptr : ctx.assets.getOrCreatePrimitive(mt));
                        markDirty("Mesh updated.");
                    }
                }
                ImGui::EndCombo();
            }
        }

        if (ImGui::CollapsingHeader("PBR Material", ImGuiTreeNodeFlags_DefaultOpen))
        {
            auto& m = selected->getMaterial();
            bool mc = false;
            mc |= ImGui::ColorEdit3("Albedo", &m.color.x);
            mc |= ImGui::Checkbox("Unlit", &m.unlit);
            if (!m.unlit)
            {
                mc |= ImGui::SliderFloat("Metallic", &m.metallic, 0.0f, 1.0f);
                mc |= ImGui::SliderFloat("Roughness", &m.roughness, 0.05f, 1.0f);
                mc |= ImGui::SliderFloat("AO", &m.ao, 0.0f, 1.0f);
                mc |= ImGui::ColorEdit3("Emissive", &m.emissiveColor.x);
                mc |= ImGui::SliderFloat("Emissive Int", &m.emissiveIntensity, 0.0f, 5.0f);
                mc |= ImGui::SliderFloat("Alpha", &m.alpha, 0.0f, 1.0f);
                mc |= ImGui::Checkbox("Transparent", &m.transparent);

                const auto texNames = ctx.assets.listTextureNames();
                auto texCombo = [&](const char* label, std::string& field) {
                    const char* prev = field.empty() ? "(none)" : field.c_str();
                    if (ImGui::BeginCombo(label, prev))
                    {
                        if (ImGui::Selectable("(none)", field.empty())) { field.clear(); mc = true; }
                        for (const auto& tn : texNames)
                            if (ImGui::Selectable(tn.c_str(), field == tn)) { field = tn; mc = true; }
                        ImGui::EndCombo();
                    }
                };
                texCombo("Albedo Map", m.albedoMap);
                texCombo("Normal Map", m.normalMap);
                texCombo("Metallic Map", m.metallicMap);
                texCombo("Roughness Map", m.roughnessMap);
            }
            if (mc) markDirty("Material changed.");
        }

        if (ImGui::CollapsingHeader("Light"))
        {
            auto& l = selected->getLight();
            if (ImGui::Checkbox("Enable Light", &l.enabled)) markDirty("Light toggled.");
            if (l.enabled)
            {
                int ti = (l.type == LightType::Directional) ? 0 : 1;
                const char* items[] = { "Directional", "Point" };
                if (ImGui::Combo("Type", &ti, items, 2)) l.type = (ti == 0) ? LightType::Directional : LightType::Point;
                ImGui::ColorEdit3("Color", &l.color.x);
                ImGui::SliderFloat("Intensity", &l.intensity, 0.0f, 6.0f);
                if (l.type == LightType::Point) ImGui::SliderFloat("Range", &l.range, 1.0f, 60.0f);
                else ImGui::DragFloat3("Direction", &l.direction.x, 0.05f, -1.0f, 1.0f);
            }
        }

        if (ImGui::CollapsingHeader("Physics"))
        {
            auto& b = selected->getPhysics();
            if (ImGui::Checkbox("Enable Physics", &b.enabled)) markDirty("Physics toggled.");
            if (b.enabled)
            {
                int bt = static_cast<int>(b.type);
                const char* btypes[] = { "Static", "Dynamic", "Kinematic" };
                if (ImGui::Combo("Body", &bt, btypes, 3)) b.type = static_cast<BodyType>(bt);

                int sh = static_cast<int>(b.shape);
                const char* shapes[] = { "Box (AABB)", "Sphere", "Capsule" };
                if (ImGui::Combo("Collider", &sh, shapes, 3)) b.shape = static_cast<ColliderShape>(sh);

                if (b.shape != ColliderShape::Box) ImGui::DragFloat("Radius", &b.radius, 0.05f, 0.05f, 20.0f);
                if (b.shape == ColliderShape::Capsule) ImGui::DragFloat("Height", &b.height, 0.05f, 0.1f, 30.0f);

                ImGui::Checkbox("Trigger", &b.isTrigger);
                ImGui::SameLine();
                ImGui::Checkbox("Char Ctrl", &b.isCharacterController);
                ImGui::DragFloat("Mass", &b.mass, 0.1f, 0.05f, 100.0f);
                ImGui::SliderFloat("Restitution", &b.restitution, 0.0f, 1.0f);
                ImGui::SliderFloat("Friction", &b.friction, 0.0f, 1.0f);
                ImGui::TextDisabled("Layer: %u | Grounded: %s", b.layer, b.isGrounded ? "Yes" : "No");
            }
        }

        if (ImGui::CollapsingHeader("Audio Source"))
        {
            auto& a = selected->getAudioSource();
            ImGui::Checkbox("Enable Audio", &a.enabled);
            if (a.enabled)
            {
                const auto clips = ctx.audio.getClipNames();
                if (ImGui::BeginCombo("Clip", a.clipName.empty() ? "(none)" : a.clipName.c_str()))
                {
                    for (const auto& c : clips)
                        if (ImGui::Selectable(c.c_str(), a.clipName == c)) a.clipName = c;
                    ImGui::EndCombo();
                }
                ImGui::SliderFloat("Volume", &a.volume, 0.0f, 1.0f);
                if (!a.clipName.empty() && ImGui::SmallButton("Preview")) ctx.audio.playClip(a.clipName, a.volume);
            }
        }

        if (ImGui::CollapsingHeader("C# Scripts"))
        {
            auto& list = selected->getScripts();
            std::size_t removeIdx = list.size();
            for (std::size_t i = 0; i < list.size(); ++i)
            {
                auto& sc = list[i];
                ImGui::PushID(static_cast<int>(i));
                ImGui::Checkbox("##en", &sc.enabled);
                ImGui::SameLine();
                ImGui::TextColored(kSilverCol, "%s", sc.typeName.c_str());
                ImGui::SameLine();
                if (ImGui::SmallButton("Remove")) removeIdx = i;

                for (auto& f : sc.fields)
                {
                    bool fc = false;
                    switch (f.type)
                    {
                    case ScriptFieldType::Float: fc = ImGui::DragFloat(f.name.c_str(), &f.floatValue, 0.05f); break;
                    case ScriptFieldType::Int: fc = ImGui::DragInt(f.name.c_str(), &f.intValue, 1.0f); break;
                    case ScriptFieldType::Bool: fc = ImGui::Checkbox(f.name.c_str(), &f.boolValue); break;
                    case ScriptFieldType::Vec3: fc = ImGui::DragFloat3(f.name.c_str(), &f.vec3Value.x, 0.05f); break;
                    case ScriptFieldType::String:
                    {
                        char buf[256]{}; copyToBuffer(buf, sizeof(buf), f.stringValue);
                        if (ImGui::InputText(f.name.c_str(), buf, sizeof(buf))) { f.stringValue = buf; fc = true; }
                        break;
                    }
                    }
                    if (fc && sc.instanceId != 0) ctx.scripts.applyComponentFieldsToManaged(sc);
                }
                ImGui::PopID();
            }
            if (removeIdx < list.size()) { selected->removeScript(removeIdx); markDirty("Script removed."); }

            if (ctx.scripts.isAssemblyLoaded() && ImGui::BeginCombo("Attach C#", "Select behaviour..."))
            {
                for (const auto& t : ctx.scripts.getAvailableScriptTypes())
                    if (ImGui::Selectable(t.c_str())) { selected->addScript(t); markDirty("Attached " + t); }
                ImGui::EndCombo();
            }
        }

        ImGui::End();
    }

    void Editor::renderBottomDrawer(EditorContext& ctx, float x, float y, float w, float h)
    {
        ImGui::SetNextWindowPos(ImVec2(x, y));
        ImGui::SetNextWindowSize(ImVec2(w, h));
        ImGui::Begin("##BottomDrawer", &showBottomPanel,
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings);

        if (ImGui::BeginTabBar("HorizonDrawerTabs"))
        {
            const auto flags = [&](int idx) { return (activeBottomTab == idx) ? ImGuiTabItemFlags_SetSelected : 0; };
            int nextTab = -1;

            if (ImGui::BeginTabItem("Assets", nullptr, flags(0))) { renderAssetsTab(ctx); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Console", nullptr, flags(1))) { renderConsoleTab(); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Profiler", nullptr, flags(2))) { renderProfilerTab(ctx); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("C# Scripting", nullptr, flags(3))) { renderScriptingTab(ctx); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Build & Export", nullptr, flags(4))) { renderBuildTab(ctx); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Graphics & Lighting", nullptr, flags(5))) { renderGraphicsTab(ctx); ImGui::EndTabItem(); }

            if (nextTab >= 0) activeBottomTab = nextTab;
            ImGui::EndTabBar();
        }
        activeBottomTab = -1; // Only force selection once when requested by menu/toolbar.
        ImGui::End();
    }

    void Editor::renderAssetsTab(EditorContext& ctx)
    {
        ImGui::InputTextWithHint("##ObjImp", "OBJ file path...", objPathBuffer, sizeof(objPathBuffer));
        ImGui::SameLine();
        if (ImGui::Button("Import OBJ"))
        {
            std::string err;
            if (auto m = ctx.assets.loadObjMesh(objPathBuffer, &err))
            {
                GameObject& o = ctx.world.createObject(ctx.world.generateUniqueName("ImportedOBJ"));
                o.setMesh(m);
                selectSingle(o.getId());
                markDirty("Imported OBJ.");
            }
            else Logger::instance().error("OBJ import failed: " + err);
        }

        ImGui::InputTextWithHint("##TexImp", "BMP / TGA / PPM texture path...", texPathBuffer, sizeof(texPathBuffer));
        ImGui::SameLine();
        if (ImGui::Button("Import Texture"))
        {
            std::string err;
            if (auto t = ctx.assets.loadTexture(texPathBuffer, {}, &err))
                Logger::instance().info("Loaded texture: " + t->name);
            else Logger::instance().error("Texture import failed: " + err);
        }

        ImGui::TextDisabled("Meshes: %llu | Textures: %llu | Drag & drop .obj/.bmp/.tga/.ppm/.wav/.hscene/.hprefab onto window",
            static_cast<unsigned long long>(ctx.assets.getLoadedMeshCount()),
            static_cast<unsigned long long>(ctx.assets.getLoadedTextureCount()));

        for (const auto& tn : ctx.assets.listTextureNames())
        {
            ImGui::SmallButton(tn.c_str());
            ImGui::SameLine();
        }
        ImGui::NewLine();
    }

    void Editor::renderConsoleTab()
    {
        if (ImGui::SmallButton("Clear")) Logger::instance().clear();
        ImGui::SameLine();
        ImGui::Checkbox("Auto-scroll", &consoleAutoScroll);
        ImGui::Separator();
        ImGui::BeginChild("ConsoleLines", ImVec2(0, 0), false);
        for (const auto& e : Logger::instance().getEntries())
        {
            ImVec4 col = kSilverCol;
            if (e.level == LogLevel::Warning) col = kBrassBright;
            else if (e.level == LogLevel::Error) col = ImVec4(0.95f, 0.36f, 0.32f, 1.0f);
            ImGui::TextColored(col, "[%s] %s", e.timestamp.c_str(), e.message.c_str());
        }
        if (consoleAutoScroll && ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 20.0f) ImGui::SetScrollHereY(1.0f);
        ImGui::EndChild();
    }

    void Editor::renderProfilerTab(EditorContext& ctx)
    {
        const auto& p = ctx.profiler;
        const auto& s = p.getRenderStats();
        ImGui::Text("FPS: %.1f | Frame: %.2f ms (Avg %.2f | Min %.2f | Max %.2f)",
            p.getFPS(), p.getFrameTimeMs(), p.getAverageFrameTimeMs(), p.getMinFrameTimeMs(), p.getMaxFrameTimeMs());
        ImGui::TextDisabled("Objects: %llu (Vis %llu) | Draws: %llu | Tris: %llu | Lights: %llu | Render: %.2f ms | UI: %.2f ms | Phys: %.2f ms",
            static_cast<unsigned long long>(s.objectCount),
            static_cast<unsigned long long>(s.visibleObjectCount),
            static_cast<unsigned long long>(s.drawCalls),
            static_cast<unsigned long long>(s.triangleCount),
            static_cast<unsigned long long>(s.activeLightCount),
            p.getRenderTimeMs(), p.getUiTimeMs(), p.getPhysicsTimeMs());

        const auto& h = p.getFrameTimeHistory();
        if (!h.empty())
            ImGui::PlotLines("##FTHist", h.data(), static_cast<int>(h.size()), 0, "Frame Time (ms)", 0.0f, 33.3f, ImVec2(-1, 64.0f));
    }

    void Editor::renderScriptingTab(EditorContext& ctx)
    {
        const auto env = ScriptCompiler::detectDotNetEnvironment();
        ImGui::TextColored(kBrassBright, "Runtime: .NET %s | Exceptions: %d",
            ctx.scripts.isInitialized() ? ctx.scripts.getRuntimeVersion().c_str() : "N/A",
            ctx.scripts.getExceptionCount());
        ImGui::TextDisabled("%s", env.guidance.c_str());

        ImGui::InputText("Script DLL", scriptDllBuffer, sizeof(scriptDllBuffer));
        ImGui::SameLine();
        if (ImGui::Button("Load")) { std::string e; ctx.scripts.loadAssembly(scriptDllBuffer, &e); lastScriptDiagnostics = e; }
        ImGui::SameLine();
        if (ImGui::Button("Hot-Reload") && ctx.scripts.isAssemblyLoaded())
        {
            std::string e;
            lastScriptDiagnostics = ctx.scripts.reloadAssembly(ctx.world, &e) ? "Reloaded cleanly." : e;
        }

        ImGui::InputText("New Script", newScriptNameBuffer, sizeof(newScriptNameBuffer));
        ImGui::SameLine();
        const char* kinds[] = { "Behaviour", "PlayerController", "TriggerZone", "Rotator" };
        ImGui::SetNextItemWidth(150.0f);
        ImGui::Combo("##Kind", &newScriptKind, kinds, 4);
        ImGui::SameLine();
        if (ImGui::Button("Create .cs"))
        {
            std::string e;
            const auto out = std::filesystem::path("scripts") / (std::string(newScriptNameBuffer) + ".cs");
            ScriptCompiler::createScriptTemplate(out, newScriptNameBuffer, "GameScripts", &e, static_cast<ScriptTemplateKind>(newScriptKind));
            lastScriptDiagnostics = "Created " + out.string();
        }
        if (!lastScriptDiagnostics.empty()) ImGui::TextWrapped("%s", lastScriptDiagnostics.c_str());
    }

    void Editor::renderBuildTab(EditorContext& ctx)
    {
        ImGui::Text("Project: %s (%s)", ctx.project.name.c_str(), ctx.project.version.c_str());
        ImGui::InputText("Export Directory", exportOutputBuffer, sizeof(exportOutputBuffer));
        const char* profiles[] = { "Development", "Release" };
        ImGui::Combo("Profile", &exportProfileIdx, profiles, 2);
        ImGui::SameLine();
        if (ImGui::Button("Export Standalone Game"))
        {
            lastExportReport = BuildPipeline::exportStandaloneGame(
                ctx.project,
                std::filesystem::current_path(),
                exportOutputBuffer,
                exportProfileIdx == 0 ? ExportProfile::Development : ExportProfile::Release
            );
            hasExportReport = true;
        }
        if (hasExportReport)
        {
            ImGui::TextColored(
                lastExportReport.success ? ImVec4(0.35f, 0.85f, 0.45f, 1.0f) : ImVec4(0.95f, 0.35f, 0.32f, 1.0f),
                "%s (%llu files copied)",
                lastExportReport.success ? "Export succeeded!" : "Export failed!",
                static_cast<unsigned long long>(lastExportReport.copiedFiles.size())
            );
        }
    }

    void Editor::renderGraphicsTab(EditorContext& ctx)
    {
        auto& gs = ctx.renderer.getGraphicsSettings();
        int pi = static_cast<int>(gs.preset);
        const char* presets[] = { "Low (Integrated GPU)", "Medium (PBR + Shadows)", "High (PBR + 2K Shadows + Bloom)" };
        if (ImGui::Combo("Quality", &pi, presets, 3)) gs.applyPreset(static_cast<QualityPreset>(pi));

        ImGui::Checkbox("PBR", &gs.enablePBR); ImGui::SameLine();
        ImGui::Checkbox("Shadows", &gs.enableShadows); ImGui::SameLine();
        ImGui::Checkbox("Skybox", &gs.enableSkybox); ImGui::SameLine();
        ImGui::Checkbox("Bloom", &gs.enableBloom); ImGui::SameLine();
        ImGui::Checkbox("Wireframe", &gs.wireframeMode); ImGui::SameLine();
        ImGui::Checkbox("Grid", &gs.showGrid); ImGui::SameLine();
        if (ImGui::Checkbox("VSync", &gs.vsyncEnabled)) ctx.vsyncSetting = gs.vsyncEnabled;
        ImGui::SliderFloat("Exposure", &gs.exposure, 0.2f, 2.5f);
        ImGui::SliderInt("Point Lights", &gs.maxPointLights, 0, 8);
    }

    void Editor::renderStatusBar(EditorContext& ctx, float h)
    {
        const float W = static_cast<float>(std::max(640, ctx.windowWidth));
        const float H = static_cast<float>(std::max(400, ctx.windowHeight));
        ImGui::SetNextWindowPos(ImVec2(0.0f, H - h));
        ImGui::SetNextWindowSize(ImVec2(W, h));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 3.0f));
        ImGui::Begin("##StatusBar", nullptr,
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);

        ImGui::TextColored(kBrassCol, "Horizon %s", kVersionString);
        ImGui::SameLine();
        ImGui::TextDisabled("|  Scene: %s%s  |  Selected: %llu  |  %.1f FPS (%.2f ms)  |  %s",
            sceneName, sceneDirty ? "*" : "",
            static_cast<unsigned long long>(selectedIds.size()),
            ctx.profiler.getFPS(), ctx.profiler.getFrameTimeMs(),
            sceneStatusMessage.c_str());

        ImGui::End();
        ImGui::PopStyleVar();
    }

    void Editor::renderUnsavedPopup(EditorContext& ctx)
    {
        if (showUnsavedChangesPopup) { ImGui::OpenPopup("Unsaved Changes"); showUnsavedChangesPopup = false; }
        if (ImGui::BeginPopupModal("Unsaved Changes", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::Text("Save changes before continuing?");
            if (ImGui::Button("Save & Continue")) { if (saveCurrentScene(ctx.world, false)) { performPendingAction(ctx); ImGui::CloseCurrentPopup(); } }
            ImGui::SameLine();
            if (ImGui::Button("Discard")) { performPendingAction(ctx); ImGui::CloseCurrentPopup(); }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) { pendingSceneAction = PendingSceneAction::None; ImGui::CloseCurrentPopup(); }
            ImGui::EndPopup();
        }
    }

    void Editor::renderAboutPopup()
    {
        if (showAboutPopup) { ImGui::OpenPopup("About Horizon Engine"); showAboutPopup = false; }
        if (ImGui::BeginPopupModal("About Horizon Engine", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::TextColored(kBrassBright, "%s", kEngineTitle);
            ImGui::TextDisabled("%s", kEngineTagline);
            ImGui::Separator();
            ImGui::Text("Core: C++20 | OpenGL 3.3 Core | GLFW 3.4 | Dear ImGui");
            ImGui::Text("Scripting: C# (.NET 8+ CoreCLR via hostfxr, ABI v%u)", kScriptingAbiVersion);
            ImGui::Text("Scene Format: HORIZON_SCENE %d (v1 compatible)", kSceneFormatVersion);
            ImGui::Text("License: MIT (see LICENSE)");
            if (ImGui::Button("Close")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
    }

    void Editor::renderNewProjectPopup(EditorContext& ctx)
    {
        if (showNewProjectPopup) { ImGui::OpenPopup("New Project"); showNewProjectPopup = false; }
        if (ImGui::BeginPopupModal("New Project", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::InputText("Name", newProjectNameBuffer, sizeof(newProjectNameBuffer));
            ImGui::InputText("Location", newProjectParentBuffer, sizeof(newProjectParentBuffer));
            const char* tmpls[] = { "Empty 3D (PBR)", "Sky Collector (C#)" };
            ImGui::Combo("Template", &newProjectTemplate, tmpls, 2);
            if (ImGui::Button("Create Project"))
            {
                std::string err;
                ProjectConfig created;
                if (ProjectManager::createProject(newProjectParentBuffer, newProjectNameBuffer,
                        static_cast<ProjectTemplate>(newProjectTemplate), created, &err))
                {
                    ctx.project = created;
                    loadScene(ProjectManager::resolvePath(created, created.startupScene), ctx.world);
                    ImGui::CloseCurrentPopup();
                }
                else sceneStatusMessage = "Create project failed: " + err;
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
    }

    void Editor::renderPlayModeHud(EditorContext& ctx)
    {
        ImGui::SetNextWindowPos(ImVec2(16.0f, 16.0f));
        ImGui::SetNextWindowSize(ImVec2(280.0f, 148.0f));
        ImGui::Begin("Sky Collector", nullptr,
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse);
        ImGui::TextColored(kBrassBright, "Score: %d", ctx.game.getScore());
        ImGui::Text("Coins: %d / %d", ctx.game.getTotalCoins() - ctx.game.getCoinsRemaining(), ctx.game.getTotalCoins());
        ImGui::Text("Lives: %d   Time: %.1fs", ctx.game.getLives(), ctx.game.getElapsedTime());
        ImGui::TextDisabled("WASD Move | SPACE Jump | P Pause | R Restart");
        if (ImGui::SmallButton("Restart")) ctx.game.restartSession(ctx.world, ctx.assets, ctx.camera, ctx.audio);
        ImGui::SameLine();
        if (ImGui::SmallButton("Stop (Editor)")) ctx.game.stopSession(ctx.world, ctx.camera);
        ImGui::End();
    }
}
