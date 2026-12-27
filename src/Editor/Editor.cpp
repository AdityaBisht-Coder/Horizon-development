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
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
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

        // Wraps any ImGui widget so undo snapshot is captured strictly BEFORE mutation.
        // Uses a pre-edit snapshot captured when the widget activates (IsItemActivated).
        void trackTransaction(EditorHistory& history, const World& world, bool& changedAccum,
                              bool itemChanged, const char* label, std::function<void()> onCommitDirty)
        {
            if (ImGui::IsItemActivated() && !history.isTransactionActive())
            {
                // Note: ImGui fires IsItemActivated on the frame the drag begins;
                // callers who want exact frame-0 pre-state begin transaction right before widget.
                history.beginTransaction(world, label);
            }
            if (itemChanged)
            {
                changedAccum = true;
                onCommitDirty();
            }
            if (ImGui::IsItemDeactivatedAfterEdit())
            {
                history.commitTransaction(changedAccum || itemChanged);
                changedAccum = false;
            }
            else if (ImGui::IsItemDeactivated())
            {
                history.commitTransaction(changedAccum);
                changedAccum = false;
            }
        }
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
            else if (key == "scaleSnap") f >> scaleSnap;
        }
        leftWidth = std::clamp(leftWidth, 180.0f, 480.0f);
        rightWidth = std::clamp(rightWidth, 240.0f, 520.0f);
        bottomHeight = std::clamp(bottomHeight, 120.0f, 420.0f);
        gridSnap = std::clamp(gridSnap, 0.05f, 10.0f);
        angleSnap = std::clamp(angleSnap, 1.0f, 90.0f);
        scaleSnap = std::clamp(scaleSnap, 0.01f, 2.0f);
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
        f << "scaleSnap " << scaleSnap << "\n";
    }

    void Editor::requestExitWithGuard()
    {
        pendingSceneAction = PendingSceneAction::ExitApp;
        showUnsavedChangesPopup = true;
    }

    void Editor::reportLoadFailure(const std::string& title, const std::string& detail)
    {
        loadErrorTitle = title;
        loadErrorDetail = detail;
        showLoadErrorPopup = true;
        sceneStatusMessage = title;
    }

    void Editor::setLoadedScenePath(const std::filesystem::path& path)
    {
        currentScenePath = path.string();
        selectedScenePath = path;
        copyToBuffer(sceneName, sizeof(sceneName), path.stem().string());
        sceneDirty = false;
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

    void Editor::pruneSelection(const World& world)
    {
        selectedIds.erase(
            std::remove_if(selectedIds.begin(), selectedIds.end(),
                [&](std::uint64_t id) { return !world.isEntityAlive(id); }),
            selectedIds.end()
        );
        if (selectedObjectId != 0 && !world.isEntityAlive(selectedObjectId))
        {
            selectedObjectId = selectedIds.empty() ? 0 : selectedIds.back();
        }
        if (selectedObjectId == 0 && !selectedIds.empty())
        {
            selectedObjectId = selectedIds.back();
        }
    }

    void Editor::triggerFocusSelected(const World& world, Camera& camera)
    {
        Vec3 center;
        float radius = 2.0f;
        if (selectedObjectId != 0 &&
            ViewportInteraction::computeObjectFocusBounds(world, selectedObjectId, center, radius))
        {
            camera.focusOnBounds(center, radius);
            sceneStatusMessage = "Focused selected object.";
        }
        else
        {
            ViewportInteraction::computeSceneFocusBounds(world, center, radius);
            camera.focusOnBounds(center, radius);
            sceneStatusMessage = "Focused scene bounds.";
        }
    }

    void Editor::triggerResetCamera(Camera& camera)
    {
        camera.resetSceneView();
        sceneStatusMessage = "Camera reset to default view.";
    }

    bool Editor::cancelActiveInteraction(World& world)
    {
        if (interactionMode == ViewportInteractionMode::Idle) return false;

        if (interactionMode == ViewportInteractionMode::GizmoDrag)
        {
            for (const auto& st : gizmoStartStates)
            {
                if (GameObject* o = world.findObjectById(st.id))
                {
                    o->getTransform().position = st.pos;
                    o->getTransform().rotation = st.rot;
                    o->getTransform().scale = st.scale;
                }
            }
            history.cancelTransaction();
            gizmoStartStates.clear();
            gizmoActiveAxis = GizmoAxis::None;
            sceneStatusMessage = "Cancelled transform.";
        }
        interactionMode = ViewportInteractionMode::Idle;
        return true;
    }

    GizmoRenderState Editor::getGizmoState(const World& world, const Camera& camera) const
    {
        GizmoRenderState gs;
        gs.selectedObjectId = (selectedObjectId != 0 && world.isEntityAlive(selectedObjectId)) ? selectedObjectId : 0;
        gs.selectedObjectIds = selectedIds;
        gs.mode = gizmoMode;
        gs.space = gizmoSpace;
        gs.hoveredAxis = gizmoHoveredAxis;
        gs.activeAxis = gizmoActiveAxis;
        gs.drawGizmo = !gameViewMode && (!selectedIds.empty() || gs.selectedObjectId != 0);
        if (gs.selectedObjectId != 0)
        {
            if (const GameObject* o = world.findObjectById(gs.selectedObjectId))
            {
                gs.gizmoScale = ViewportInteraction::computeGizmoScale(camera, world.getWorldPosition(*o));
            }
        }
        return gs;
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
                    pushUndoSnapshot(ctx.world, "Import OBJ");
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
                        pushUndoSnapshot(ctx.world, "Apply Texture");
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
                pushUndoSnapshot(ctx.world, "Spawn Prefab");
                if (GameObject* spawned = Prefab::spawnFromFile(ctx.world, p, Vec3(0, 1, 0), &err))
                {
                    selectSingle(spawned->getId());
                    markDirty("Spawned prefab: " + spawned->getName());
                }
                else Logger::instance().error("Prefab spawn failed: " + err);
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
        inspectorEditChanged = false;
    }

    void Editor::pushUndoSnapshot(const World& world, const std::string& label)
    {
        history.pushSnapshot(world, label);
    }

    void Editor::markDirty(const std::string& message)
    {
        sceneDirty = true;
        sceneStatusMessage = message;
    }

    void Editor::triggerSave(EditorContext& ctx)
    {
        if (!ctx.game.isActive()) saveCurrentScene(ctx.world, false, &ctx.project);
    }

    void Editor::triggerUndo(World& world)
    {
        if (history.undo(world))
        {
            if (!world.isEntityAlive(selectedObjectId)) clearSelection();
            markDirty("Undo applied.");
        }
    }

    void Editor::triggerRedo(World& world)
    {
        if (history.redo(world))
        {
            if (!world.isEntityAlive(selectedObjectId)) clearSelection();
            markDirty("Redo applied.");
        }
    }

    void Editor::triggerDuplicate(World& world)
    {
        if (selectedIds.empty()) return;
        pushUndoSnapshot(world, "Duplicate");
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
        pushUndoSnapshot(world, "Delete");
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

    bool Editor::saveCurrentScene(World& world, bool saveAs, const ProjectConfig* project)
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
        const std::filesystem::path projRoot = (project && !project->projectRoot.empty()) ? project->projectRoot : std::filesystem::path{};
        if (!SceneSerializer::save(world, targetPath.string(), &err, projRoot))
        {
            sceneStatusMessage = "Save failed: " + err;
            Logger::instance().error(sceneStatusMessage);
            return false;
        }

        if (project && !project->projectRoot.empty())
        {
            // Keep asset registry synchronized on save.
            AssetRegistry reg;
            const auto regPath = ProjectManager::getAssetRegistryPath(*project);
            reg.load(regPath);
            reg.scanDirectory(project->projectRoot, project->assetsDir);
            reg.save(regPath);
        }

        currentScenePath = targetPath.string();
        copyToBuffer(sceneName, sizeof(sceneName), targetPath.stem().string());
        sceneDirty = false;
        sceneStatusMessage = "Saved " + targetPath.filename().string();
        Logger::instance().info(sceneStatusMessage);
        refreshSceneList();
        return true;
    }

    bool Editor::loadScene(
        const std::filesystem::path& path,
        World& world,
        AssetManager* assets,
        const ProjectConfig* project
    )
    {
        std::string err;
        const std::filesystem::path projRoot = (project && !project->projectRoot.empty()) ? project->projectRoot : std::filesystem::path{};
        if (!SceneSerializer::load(path.string(), world, &err, projRoot, assets))
        {
            reportLoadFailure("Scene Load Failed: " + path.filename().string(), err);
            Logger::instance().error("Load failed: " + err);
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
            loadScene(pendingScenePath, ctx.world, &ctx.assets, &ctx.project);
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
        else if (pendingSceneAction == PendingSceneAction::NewProject)
        {
            showNewProjectPopup = true;
        }
        else if (pendingSceneAction == PendingSceneAction::ExitApp)
        {
            ctx.exitRequested = true;
        }
        pendingSceneAction = PendingSceneAction::None;
        pendingScenePath.clear();
    }

    void Editor::createPrimitiveObject(World& world, AssetManager& assets, MeshType type, const std::string& baseName)
    {
        auto mesh = assets.getOrCreatePrimitive(type);
        if (!mesh) return;
        pushUndoSnapshot(world, "Create " + baseName);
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
        pushUndoSnapshot(world, "Create Point Light");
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
        pushUndoSnapshot(world, "Create Empty");
        GameObject& obj = world.createObject(world.generateUniqueName("EmptyObject"));
        selectSingle(obj.getId());
        markDirty("Created " + obj.getName());
    }

    // =============================================================
    // INTERACTIVE MOUSE-DRIVEN 3D TRANSFORM GIZMOS
    // =============================================================

    void Editor::handleViewportGizmoDrag(
        EditorContext& ctx,
        float imgMinX, float imgMinY, float imgW, float imgH
    )
    {
        pruneSelection(ctx.world);
        if (gameViewMode || imgW <= 1.0f || imgH <= 1.0f) return;

        const ViewportRect vp{ imgMinX, imgMinY, imgW, imgH };
        const auto& gs = ctx.renderer.getGraphicsSettings();
        const Mat4 view = ctx.camera.getViewMatrixMat4();
        const Mat4 proj = ctx.camera.getProjectionMatrix(imgW / imgH, gs.nearPlane, gs.farPlane);
        const Mat4 viewProj = Mat4::multiply(proj, view);

        const ImGuiIO& io = ImGui::GetIO();
        const ImVec2 mouse = io.MousePos;
        const bool mouseInViewport = viewportHovered;

        // 1. Zoom via mouse wheel over viewport (when not dragging gizmo).
        if (mouseInViewport && interactionMode != ViewportInteractionMode::GizmoDrag &&
            std::fabs(io.MouseWheel) > 1e-4f)
        {
            ctx.camera.zoomToPivot(io.MouseWheel);
        }

        // Compute current gizmo basis for selected primary entity.
        GameObject* primary = (selectedObjectId != 0) ? ctx.world.findObjectById(selectedObjectId) : nullptr;
        GizmoBasis currentBasis{};
        Vec3 primaryCenter{};
        if (primary && gizmoMode != GizmoMode::None)
        {
            primaryCenter = ctx.world.getWorldPosition(*primary);
            const float gScale = ViewportInteraction::computeGizmoScale(ctx.camera, primaryCenter);
            currentBasis = ViewportInteraction::computeGizmoBasis(ctx.world.getWorldModelMatrix(*primary), gizmoSpace, gScale);
        }

        // Update hover axis when idle and hovering viewport.
        if (interactionMode == ViewportInteractionMode::Idle)
        {
            if (mouseInViewport && primary && gizmoMode != GizmoMode::None)
            {
                gizmoHoveredAxis = ViewportInteraction::hitTestGizmo(
                    gizmoMode, primaryCenter, currentBasis, viewProj, vp, mouse.x, mouse.y);
            }
            else
            {
                gizmoHoveredAxis = GizmoAxis::None;
            }
        }

        const bool hitGizmo = (gizmoHoveredAxis != GizmoAxis::None);
        const bool rmbDown = ImGui::IsMouseDown(ImGuiMouseButton_Right);
        const bool mmbDown = ImGui::IsMouseDown(ImGuiMouseButton_Middle);
        const bool rmbClicked = ImGui::IsMouseClicked(ImGuiMouseButton_Right);
        const bool mmbClicked = ImGui::IsMouseClicked(ImGuiMouseButton_Middle);
        const bool lmbClicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
        const bool lmbDown = ImGui::IsMouseDown(ImGuiMouseButton_Left);

        // Strict priority state machine transition from Idle.
        if (interactionMode == ViewportInteractionMode::Idle)
        {
            const bool uiBlocking = io.WantCaptureKeyboard || io.WantTextInput;
            const ViewportInteractionMode next = ViewportInteraction::evaluateInteractionStart(
                interactionMode,
                uiBlocking,
                mouseInViewport,
                rmbClicked,
                mmbClicked,
                lmbClicked,
                hitGizmo
            );

            if (next == ViewportInteractionMode::GizmoDrag && primary)
            {
                interactionMode = ViewportInteractionMode::GizmoDrag;
                gizmoActiveAxis = gizmoHoveredAxis;
                gizmoDragStartMouseX = mouse.x;
                gizmoDragStartMouseY = mouse.y;
                gizmoDragCenter = primaryCenter;
                gizmoDragScale = currentBasis.scale;
                gizmoDragAxes = currentBasis.axes;
                gizmoStartStates.clear();
                for (std::uint64_t id : selectedIds)
                {
                    if (const GameObject* o = ctx.world.findObjectById(id))
                    {
                        gizmoStartStates.push_back(GizmoObjectStartState{
                            id, o->getTransform().position, o->getTransform().rotation, o->getTransform().scale
                        });
                    }
                }
                if (gizmoStartStates.empty())
                {
                    gizmoStartStates.push_back(GizmoObjectStartState{
                        primary->getId(), primary->getTransform().position, primary->getTransform().rotation, primary->getTransform().scale
                    });
                }
                const char* txLabel = gizmoMode == GizmoMode::Move ? "Gizmo Move"
                                    : (gizmoMode == GizmoMode::Rotate ? "Gizmo Rotate" : "Gizmo Scale");
                history.beginTransaction(ctx.world, txLabel);
            }
            else if (next == ViewportInteractionMode::CameraOrbit)
            {
                interactionMode = ViewportInteractionMode::CameraOrbit;
                lastCamMouseX = mouse.x;
                lastCamMouseY = mouse.y;
            }
            else if (next == ViewportInteractionMode::CameraPan)
            {
                interactionMode = ViewportInteractionMode::CameraPan;
                lastCamMouseX = mouse.x;
                lastCamMouseY = mouse.y;
            }
            else if (next == ViewportInteractionMode::ObjectPick)
            {
                Ray pickRay;
                if (ViewportInteraction::screenPointToRay(mouse.x, mouse.y, vp, viewProj, pickRay))
                {
                    const PickResult hit = ViewportInteraction::pickObject(ctx.world, pickRay);
                    if (hit.hit())
                    {
                        if (io.KeyCtrl) toggleSelection(hit.objectId);
                        else selectSingle(hit.objectId);
                        if (const GameObject* sel = ctx.world.findObjectById(selectedObjectId))
                            sceneStatusMessage = "Selected: " + sel->getName();
                    }
                    else if (!io.KeyCtrl)
                    {
                        clearSelection();
                        sceneStatusMessage = "Selection cleared.";
                    }
                }
                interactionMode = ViewportInteractionMode::Idle;
            }
        }

        // Handle active exclusive interaction modes (handles release even outside viewport!).
        if (interactionMode == ViewportInteractionMode::CameraOrbit)
        {
            if (rmbDown)
            {
                const float dx = mouse.x - lastCamMouseX;
                const float dy = mouse.y - lastCamMouseY;
                if (std::fabs(dx) > 1e-4f || std::fabs(dy) > 1e-4f)
                {
                    ctx.camera.orbit(dx, dy);
                }
                lastCamMouseX = mouse.x;
                lastCamMouseY = mouse.y;
            }
            else
            {
                interactionMode = ViewportInteractionMode::Idle;
            }
        }
        else if (interactionMode == ViewportInteractionMode::CameraPan)
        {
            if (mmbDown)
            {
                const float dx = mouse.x - lastCamMouseX;
                const float dy = mouse.y - lastCamMouseY;
                if (std::fabs(dx) > 1e-4f || std::fabs(dy) > 1e-4f)
                {
                    ctx.camera.pan(dx, dy);
                }
                lastCamMouseX = mouse.x;
                lastCamMouseY = mouse.y;
            }
            else
            {
                interactionMode = ViewportInteractionMode::Idle;
            }
        }
        else if (interactionMode == ViewportInteractionMode::GizmoDrag)
        {
            if (lmbDown && gizmoActiveAxis != GizmoAxis::None && !gizmoStartStates.empty())
            {
                const ViewportSnapSettings snap{ snapEnabled, gridSnap, angleSnap, scaleSnap };
                const float dx = mouse.x - gizmoDragStartMouseX;
                const float dy = mouse.y - gizmoDragStartMouseY;
                const int axisIdx = (gizmoActiveAxis == GizmoAxis::Uniform) ? 0 : static_cast<int>(gizmoActiveAxis);
                const Vec3 activeAxisVec = gizmoDragAxes[static_cast<std::size_t>(std::clamp(axisIdx, 0, 2))];

                ScreenPoint spOrigin{}, spEnd{};
                float projPx = dx;
                if (ViewportInteraction::projectWorldToScreen(gizmoDragCenter, viewProj, vp, spOrigin) &&
                    ViewportInteraction::projectWorldToScreen(gizmoDragCenter + activeAxisVec * gizmoDragScale, viewProj, vp, spEnd))
                {
                    const float ax = spEnd.x - spOrigin.x;
                    const float ay = spEnd.y - spOrigin.y;
                    const float len = std::sqrt(ax * ax + ay * ay);
                    if (len > 1e-3f) projPx = (dx * ax + dy * ay) / len;
                }

                bool anyChanged = false;
                for (const auto& st : gizmoStartStates)
                {
                    GameObject* o = ctx.world.findObjectById(st.id);
                    if (!o) continue;
                    if (gizmoMode == GizmoMode::Move)
                    {
                        const float worldPerPx = gizmoDragScale / 110.0f;
                        const Vec3 np = ViewportInteraction::applyMove(st.pos, activeAxisVec, projPx * worldPerPx, snap);
                        if (np != o->getTransform().position) { o->getTransform().position = np; anyChanged = true; }
                    }
                    else if (gizmoMode == GizmoMode::Rotate)
                    {
                        const float deg = ViewportInteraction::computeRotationDeltaDegrees(
                            gizmoDragCenter, activeAxisVec, gizmoDragScale, viewProj, vp,
                            gizmoDragStartMouseX, gizmoDragStartMouseY, mouse.x, mouse.y);
                        const Vec3 nr = ViewportInteraction::applyRotate(st.rot, activeAxisVec, gizmoActiveAxis, gizmoSpace, deg, snap);
                        if (nr != o->getTransform().rotation) { o->getTransform().rotation = nr; anyChanged = true; }
                    }
                    else if (gizmoMode == GizmoMode::Scale)
                    {
                        const Vec3 ns = ViewportInteraction::applyScale(st.scale, gizmoActiveAxis, projPx * 0.01f, io.KeyShift, snap);
                        if (ns != o->getTransform().scale) { o->getTransform().scale = ns; anyChanged = true; }
                    }
                }
                if (anyChanged)
                {
                    ctx.world.markModified();
                    markDirty("Viewport transform updated.");
                }
            }
            else
            {
                bool moved = false;
                for (const auto& st : gizmoStartStates)
                {
                    if (const GameObject* o = ctx.world.findObjectById(st.id))
                    {
                        if (o->getTransform().position != st.pos ||
                            o->getTransform().rotation != st.rot ||
                            o->getTransform().scale != st.scale)
                        {
                            moved = true;
                            break;
                        }
                    }
                }
                history.commitTransaction(moved);
                gizmoStartStates.clear();
                gizmoActiveAxis = GizmoAxis::None;
                interactionMode = ViewportInteractionMode::Idle;
            }
        }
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
        renderLoadErrorPopup(ctx);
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
            if (ImGui::MenuItem("New Project..."))
            {
                pendingSceneAction = PendingSceneAction::NewProject;
                if (sceneDirty) showUnsavedChangesPopup = true; else showNewProjectPopup = true;
            }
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
            if (ImGui::MenuItem("Save Scene", "Ctrl+S")) saveCurrentScene(ctx.world, false, &ctx.project);
            if (ImGui::MenuItem("Save Scene As...")) saveCurrentScene(ctx.world, true, &ctx.project);
            if (ImGui::MenuItem("Save Workspace Layout")) saveWorkspaceLayout();
            ImGui::Separator();
            if (ImGui::MenuItem("Exit", "ESC"))
            {
                if (sceneDirty) requestExitWithGuard();
                else ctx.exitRequested = true;
            }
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
            if (ImGui::MenuItem("Open Build & Export Panel")) { showBottomPanel = true; activeBottomTab = 4; }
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
        if (ImGui::Button("Save")) saveCurrentScene(ctx.world, false, &ctx.project);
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
        modeBtn("Select", GizmoMode::None);
        modeBtn("Move", GizmoMode::Move);
        modeBtn("Rotate", GizmoMode::Rotate);
        modeBtn("Scale", GizmoMode::Scale);

        if (ImGui::Button(gizmoSpace == GizmoSpace::Global ? "Global" : "Local"))
            gizmoSpace = (gizmoSpace == GizmoSpace::Global) ? GizmoSpace::Local : GizmoSpace::Global;
        ImGui::SameLine();
        ImGui::Checkbox("Snap", &snapEnabled);
        ImGui::SameLine();
        if (ImGui::SmallButton("SnapCfg")) ImGui::OpenPopup("SnapSettingsPopup");
        if (ImGui::BeginPopup("SnapSettingsPopup"))
        {
            ImGui::TextColored(kBrassBright, "Transform Snapping");
            ImGui::DragFloat("Move (units)", &gridSnap, 0.05f, 0.05f, 10.0f, "%.2f");
            ImGui::DragFloat("Rotate (deg)", &angleSnap, 1.0f, 1.0f, 90.0f, "%.1f");
            ImGui::DragFloat("Scale (step)", &scaleSnap, 0.05f, 0.01f, 2.0f, "%.2f");
            ImGui::EndPopup();
        }

        ImGui::SameLine(); ImGui::TextDisabled("|"); ImGui::SameLine();

        if (ImGui::Button("Focus")) triggerFocusSelected(ctx.world, ctx.camera);
        ImGui::SameLine();
        if (ImGui::Button("Reset")) triggerResetCamera(ctx.camera);
        ImGui::SameLine();
        if (ImGui::Button(gameViewMode ? "Game" : "Scene"))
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
        if (ImGui::Button("Export", ImVec2(76.0f, 0.0f))) { showBottomPanel = true; activeBottomTab = 4; }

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
                pushUndoSnapshot(ctx.world, "Toggle Visibility");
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
            const ImVec2 imgMin = ImGui::GetCursorScreenPos();
            const ImTextureID texId = static_cast<ImTextureID>(static_cast<std::uintptr_t>(ctx.viewportFbo.getColorTexture()));
            ImGui::Image(texId, avail, ImVec2(0, 1), ImVec2(1, 0));
            viewportHovered = ImGui::IsItemHovered();
            handleViewportGizmoDrag(ctx, imgMin.x, imgMin.y, avail.x, avail.y);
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

        // Multi-object editing bar (shows mixed state honestly).
        if (selectedIds.size() > 1)
        {
            ImGui::TextColored(kBrassCol, "%llu objects selected", static_cast<unsigned long long>(selectedIds.size()));
            bool firstVis = selected->isVisible();
            bool mixedVis = false;
            for (std::uint64_t id : selectedIds)
            {
                if (const GameObject* o = ctx.world.findObjectById(id))
                    if (o->isVisible() != firstVis) mixedVis = true;
            }
            if (mixedVis) ImGui::TextDisabled("Visibility: (mixed values)");
            if (ImGui::SmallButton("Show All"))
            {
                pushUndoSnapshot(ctx.world, "Multi Show");
                for (std::uint64_t id : selectedIds)
                    if (GameObject* o = ctx.world.findObjectById(id)) o->setVisible(true);
                markDirty("Multi-object visibility updated.");
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Hide All"))
            {
                pushUndoSnapshot(ctx.world, "Multi Hide");
                for (std::uint64_t id : selectedIds)
                    if (GameObject* o = ctx.world.findObjectById(id)) o->setVisible(false);
                markDirty("Multi-object visibility updated.");
            }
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
        if (ImGui::Checkbox("Visible", &vis))
        {
            pushUndoSnapshot(ctx.world, "Toggle Visible");
            selected->setVisible(vis);
            markDirty("Visibility changed.");
        }

        const std::string prevName = selected->getName();
        if (ImGui::InputText("Name", objectNameBuffer, sizeof(objectNameBuffer)) && std::strlen(objectNameBuffer) > 0)
        {
            if (prevName != objectNameBuffer)
            {
                pushUndoSnapshot(ctx.world, "Rename");
                selected->setName(objectNameBuffer);
                markDirty("Renamed object.");
                ctx.world.markModified();
            }
        }
        const std::string prevTag = selected->getTag();
        if (ImGui::InputText("Tag", objectTagBuffer, sizeof(objectTagBuffer)))
        {
            if (prevTag != objectTagBuffer)
            {
                pushUndoSnapshot(ctx.world, "Edit Tag");
                selected->setTag(objectTagBuffer);
                markDirty("Tag updated.");
                ctx.world.markModified();
            }
        }

        // TRANSFORM (uses pre-edit transaction snapshot captured on widget activation!)
        if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen))
        {
            auto& t = selected->getTransform();
            const float step = snapEnabled ? gridSnap : 0.05f;
            const float rotStep = snapEnabled ? angleSnap : 0.5f;

            // Keep a copy BEFORE calling DragFloat3 so transaction captures true original state!
            const Vec3 beforePos = t.position;
            const Vec3 beforeRot = t.rotation;
            const Vec3 beforeScale = t.scale;

            const bool pCh = ImGui::DragFloat3("Position", &t.position.x, step);
            if (ImGui::IsItemActivated())
            {
                Vec3 cur = t.position;
                t.position = beforePos;
                history.beginTransaction(ctx.world, "Move");
                t.position = cur;
            }
            if (pCh && snapEnabled)
            {
                t.position.x = std::round(t.position.x / gridSnap) * gridSnap;
                t.position.y = std::round(t.position.y / gridSnap) * gridSnap;
                t.position.z = std::round(t.position.z / gridSnap) * gridSnap;
            }
            trackTransaction(history, ctx.world, inspectorEditChanged, pCh, "Move",
                [&]() { markDirty("Transform changed."); });

            const bool rCh = ImGui::DragFloat3("Rotation", &t.rotation.x, rotStep);
            if (ImGui::IsItemActivated())
            {
                Vec3 cur = t.rotation;
                t.rotation = beforeRot;
                history.beginTransaction(ctx.world, "Rotate");
                t.rotation = cur;
            }
            trackTransaction(history, ctx.world, inspectorEditChanged, rCh, "Rotate",
                [&]() { markDirty("Transform changed."); });

            const bool sCh = ImGui::DragFloat3("Scale", &t.scale.x, 0.05f, 0.01f, 100.0f);
            if (ImGui::IsItemActivated())
            {
                Vec3 cur = t.scale;
                t.scale = beforeScale;
                history.beginTransaction(ctx.world, "Scale");
                t.scale = cur;
            }
            trackTransaction(history, ctx.world, inspectorEditChanged, sCh, "Scale",
                [&]() { markDirty("Transform changed."); });

            if (ImGui::SmallButton("Reset Transform"))
            {
                pushUndoSnapshot(ctx.world, "Reset Transform");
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
                        pushUndoSnapshot(ctx.world, "Change Mesh");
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
            const Material beforeMat = m;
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
            if (mc)
            {
                const Material afterMat = m;
                m = beforeMat;
                pushUndoSnapshot(ctx.world, "Edit Material");
                m = afterMat;
                markDirty("Material changed.");
            }
        }

        if (ImGui::CollapsingHeader("Light"))
        {
            auto& l = selected->getLight();
            const Light beforeLight = l;
            bool lc = false;
            lc |= ImGui::Checkbox("Enable Light", &l.enabled);
            if (l.enabled)
            {
                int ti = (l.type == LightType::Directional) ? 0 : 1;
                const char* items[] = { "Directional", "Point" };
                if (ImGui::Combo("Type", &ti, items, 2)) { l.type = (ti == 0) ? LightType::Directional : LightType::Point; lc = true; }
                lc |= ImGui::ColorEdit3("Color", &l.color.x);
                lc |= ImGui::SliderFloat("Intensity", &l.intensity, 0.0f, 6.0f);
                if (l.type == LightType::Point) lc |= ImGui::SliderFloat("Range", &l.range, 1.0f, 60.0f);
                else lc |= ImGui::DragFloat3("Direction", &l.direction.x, 0.05f, -1.0f, 1.0f);
            }
            if (lc)
            {
                const Light afterLight = l;
                l = beforeLight;
                pushUndoSnapshot(ctx.world, "Edit Light");
                l = afterLight;
                markDirty("Light changed.");
            }
        }

        if (ImGui::CollapsingHeader("Physics"))
        {
            auto& b = selected->getPhysics();
            const PhysicsBody beforePhys = b;
            bool pc = false;
            pc |= ImGui::Checkbox("Enable Physics", &b.enabled);
            if (b.enabled)
            {
                int bt = static_cast<int>(b.type);
                const char* btypes[] = { "Static", "Dynamic", "Kinematic" };
                if (ImGui::Combo("Body", &bt, btypes, 3)) { b.type = static_cast<BodyType>(bt); pc = true; }

                int sh = static_cast<int>(b.shape);
                const char* shapes[] = { "Box (AABB)", "Sphere", "Capsule" };
                if (ImGui::Combo("Collider", &sh, shapes, 3)) { b.shape = static_cast<ColliderShape>(sh); pc = true; }

                if (b.shape != ColliderShape::Box) pc |= ImGui::DragFloat("Radius", &b.radius, 0.05f, 0.05f, 20.0f);
                if (b.shape == ColliderShape::Capsule) pc |= ImGui::DragFloat("Height", &b.height, 0.05f, 0.1f, 30.0f);

                pc |= ImGui::Checkbox("Trigger", &b.isTrigger);
                ImGui::SameLine();
                pc |= ImGui::Checkbox("Char Ctrl", &b.isCharacterController);
                pc |= ImGui::DragFloat("Mass", &b.mass, 0.1f, 0.05f, 100.0f);
                pc |= ImGui::SliderFloat("Restitution", &b.restitution, 0.0f, 1.0f);
                pc |= ImGui::SliderFloat("Friction", &b.friction, 0.0f, 1.0f);
                ImGui::TextDisabled("Layer: %u | Grounded: %s", b.layer, b.isGrounded ? "Yes" : "No");
            }
            if (pc)
            {
                const PhysicsBody afterPhys = b;
                b = beforePhys;
                pushUndoSnapshot(ctx.world, "Edit Physics");
                b = afterPhys;
                markDirty("Physics changed.");
            }
        }

        if (ImGui::CollapsingHeader("Audio Source"))
        {
            auto& a = selected->getAudioSource();
            const AudioSource beforeAudio = a;
            bool ac = false;
            ac |= ImGui::Checkbox("Enable Audio", &a.enabled);
            if (a.enabled)
            {
                const auto clips = ctx.audio.getClipNames();
                if (ImGui::BeginCombo("Clip", a.clipName.empty() ? "(none)" : a.clipName.c_str()))
                {
                    for (const auto& c : clips)
                        if (ImGui::Selectable(c.c_str(), a.clipName == c)) { a.clipName = c; ac = true; }
                    ImGui::EndCombo();
                }
                ac |= ImGui::SliderFloat("Volume", &a.volume, 0.0f, 1.0f);
                if (!a.clipName.empty() && ImGui::SmallButton("Preview")) ctx.audio.playClip(a.clipName, a.volume);
            }
            if (ac)
            {
                const AudioSource afterAudio = a;
                a = beforeAudio;
                pushUndoSnapshot(ctx.world, "Edit Audio");
                a = afterAudio;
                markDirty("Audio source changed.");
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
                const bool prevEn = sc.enabled;
                if (ImGui::Checkbox("##en", &sc.enabled) && sc.enabled != prevEn)
                {
                    const bool nextEn = sc.enabled;
                    sc.enabled = prevEn;
                    pushUndoSnapshot(ctx.world, "Toggle Script");
                    sc.enabled = nextEn;
                    markDirty("Script enabled changed.");
                }
                ImGui::SameLine();
                ImGui::TextColored(kSilverCol, "%s", sc.typeName.c_str());
                ImGui::SameLine();
                if (ImGui::SmallButton("Remove")) removeIdx = i;

                for (auto& f : sc.fields)
                {
                    const SerializedScriptField beforeField = f;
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
                    if (fc)
                    {
                        const SerializedScriptField afterField = f;
                        f = beforeField;
                        pushUndoSnapshot(ctx.world, "Edit Script Field");
                        f = afterField;
                        if (sc.instanceId != 0) ctx.scripts.applyComponentFieldsToManaged(sc);
                        markDirty("Script field changed.");
                    }
                }
                ImGui::PopID();
            }
            if (removeIdx < list.size())
            {
                pushUndoSnapshot(ctx.world, "Remove Script");
                selected->removeScript(removeIdx);
                markDirty("Script removed.");
            }

            if (ctx.scripts.isAssemblyLoaded() && ImGui::BeginCombo("Attach C#", "Select behaviour..."))
            {
                for (const auto& t : ctx.scripts.getAvailableScriptTypes())
                    if (ImGui::Selectable(t.c_str()))
                    {
                        pushUndoSnapshot(ctx.world, "Attach Script");
                        selected->addScript(t);
                        markDirty("Attached " + t);
                    }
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
            if (ImGui::BeginTabItem("Assets", nullptr, flags(0))) { renderAssetsTab(ctx); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Console", nullptr, flags(1))) { renderConsoleTab(); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Profiler", nullptr, flags(2))) { renderProfilerTab(ctx); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("C# Scripting", nullptr, flags(3))) { renderScriptingTab(ctx); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Build & Export", nullptr, flags(4))) { renderBuildTab(ctx); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Graphics & Lighting", nullptr, flags(5))) { renderGraphicsTab(ctx); ImGui::EndTabItem(); }
            ImGui::EndTabBar();
        }
        activeBottomTab = -1;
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
                pushUndoSnapshot(ctx.world, "Import OBJ");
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
        ImGui::SameLine();
        if (ImGui::Button("Reimport Changed"))
        {
            const std::size_t n = ctx.assets.reimportAllChanged();
            Logger::instance().info("Reimported " + std::to_string(n) + " changed asset(s).");
        }

        const auto missing = ctx.assets.getRegistry().getMissingRecords();
        if (!missing.empty())
        {
            ImGui::TextColored(ImVec4(0.95f, 0.38f, 0.30f, 1.0f),
                "Missing assets (%llu):", static_cast<unsigned long long>(missing.size()));
            for (const auto& rec : missing) ImGui::BulletText("%s", rec.relativePath.c_str());
        }

        ImGui::TextDisabled("Meshes: %llu | Textures: %llu | Registry: %llu | Formats: OBJ, BMP, TGA, PPM, WAV",
            static_cast<unsigned long long>(ctx.assets.getLoadedMeshCount()),
            static_cast<unsigned long long>(ctx.assets.getLoadedTextureCount()),
            static_cast<unsigned long long>(ctx.assets.getRegistry().size()));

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
        const auto& ps = ctx.physics.getLastStats();
        ImGui::Text("FPS: %.1f | Frame: %.2f ms (Avg %.2f | Min %.2f | Max %.2f)",
            p.getFPS(), p.getFrameTimeMs(), p.getAverageFrameTimeMs(), p.getMinFrameTimeMs(), p.getMaxFrameTimeMs());
        ImGui::TextDisabled("Objects: %llu (Vis %llu) | Draws: %llu | Tris: %llu | Lights: %llu (Dropped %llu)",
            static_cast<unsigned long long>(s.objectCount),
            static_cast<unsigned long long>(s.visibleObjectCount),
            static_cast<unsigned long long>(s.drawCalls),
            static_cast<unsigned long long>(s.triangleCount),
            static_cast<unsigned long long>(s.activeLightCount),
            static_cast<unsigned long long>(s.droppedPointLights));
        ImGui::TextDisabled("Physics: %llu bodies | Broadphase: %llu / %llu pairs | Narrow: %llu | Collisions: %llu (%.2f ms)",
            static_cast<unsigned long long>(ps.totalBodies),
            static_cast<unsigned long long>(ps.broadphaseCandidatePairs),
            static_cast<unsigned long long>(ps.allPairsBaseline),
            static_cast<unsigned long long>(ps.narrowphaseTests),
            static_cast<unsigned long long>(ps.collisionsDetected),
            ps.stepTimeMs);

        const auto& h = p.getFrameTimeHistory();
        if (!h.empty())
            ImGui::PlotLines("##FTHist", h.data(), static_cast<int>(h.size()), 0, "Frame Time (ms)", 0.0f, 33.3f, ImVec2(-1, 52.0f));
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
            lastScriptDiagnostics = ctx.scripts.reloadAssembly(ctx.world, &e) ? "Reloaded cleanly (fields preserved)." : e;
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
        const char* profiles[] = { "Development (Debug)", "Release" };
        ImGui::Combo("Profile", &exportProfileIdx, profiles, 2);
        ImGui::SameLine();
        if (ImGui::Button("Export Standalone Game"))
        {
            const ExportProfile prof = (exportProfileIdx == 0) ? ExportProfile::Development : ExportProfile::Release;
            const std::filesystem::path binDir = BuildPipeline::resolveBinaryDirForProfile(
                std::filesystem::current_path() / "build", prof
            );
            lastExportReport = BuildPipeline::exportStandaloneGame(ctx.project, binDir, exportOutputBuffer, prof);
            hasExportReport = true;
        }
        if (hasExportReport)
        {
            ImGui::TextColored(
                lastExportReport.success ? ImVec4(0.35f, 0.85f, 0.45f, 1.0f) : ImVec4(0.95f, 0.35f, 0.32f, 1.0f),
                "%s (%llu files, %llu assets, %llu errors, %llu warnings)",
                lastExportReport.success ? "Export succeeded!" : "Export failed!",
                static_cast<unsigned long long>(lastExportReport.copiedFiles.size()),
                static_cast<unsigned long long>(lastExportReport.includedAssetCount),
                static_cast<unsigned long long>(lastExportReport.errors.size()),
                static_cast<unsigned long long>(lastExportReport.warnings.size())
            );
            if (!lastExportReport.selectedExecutable.empty())
                ImGui::TextDisabled("Binary: %s", lastExportReport.selectedExecutable.string().c_str());
            for (const auto& w : lastExportReport.warnings) ImGui::TextColored(kBrassBright, "Warning: %s", w.c_str());
            for (const auto& e : lastExportReport.errors) ImGui::TextColored(ImVec4(0.95f, 0.36f, 0.32f, 1.0f), "Error: %s", e.c_str());
        }
    }

    void Editor::renderGraphicsTab(EditorContext& ctx)
    {
        auto& gs = ctx.renderer.getGraphicsSettings();
        int pi = static_cast<int>(gs.preset);
        const char* presets[] = { "Low (Integrated GPU)", "Medium (PBR + Shadows)", "High (PBR + 2K Shadows + Soft Glow)" };
        if (ImGui::Combo("Quality", &pi, presets, 3)) gs.applyPreset(static_cast<QualityPreset>(pi));

        ImGui::Checkbox("PBR", &gs.enablePBR); ImGui::SameLine();
        ImGui::Checkbox("Shadows", &gs.enableShadows); ImGui::SameLine();
        ImGui::Checkbox("Skybox", &gs.enableSkybox); ImGui::SameLine();
        ImGui::Checkbox("Soft Glow", &gs.enableBloom); ImGui::SameLine();
        ImGui::Checkbox("Wireframe", &gs.wireframeMode); ImGui::SameLine();
        ImGui::Checkbox("Grid", &gs.showGrid); ImGui::SameLine();
        if (ImGui::Checkbox("VSync", &gs.vsyncEnabled)) ctx.vsyncSetting = gs.vsyncEnabled;
        ImGui::SliderFloat("Exposure", &gs.exposure, 0.2f, 2.5f);
        ImGui::SliderInt("Point Lights (Max 8)", &gs.maxPointLights, 0, 8);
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
        ImGui::TextDisabled("|  Scene: %s%s  |  Undo: %llu  |  Selected: %llu  |  %.1f FPS  |  %s",
            sceneName, sceneDirty ? "*" : "",
            static_cast<unsigned long long>(history.getUndoCount()),
            static_cast<unsigned long long>(selectedIds.size()),
            ctx.profiler.getFPS(),
            sceneStatusMessage.c_str());

        ImGui::End();
        ImGui::PopStyleVar();
    }

    void Editor::renderUnsavedPopup(EditorContext& ctx)
    {
        if (showUnsavedChangesPopup) { ImGui::OpenPopup("Unsaved Changes"); showUnsavedChangesPopup = false; }
        if (ImGui::BeginPopupModal("Unsaved Changes", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::Text("This scene has unsaved changes. Save before continuing?");
            if (ImGui::Button("Save & Continue"))
            {
                if (saveCurrentScene(ctx.world, false, &ctx.project))
                {
                    performPendingAction(ctx);
                    ImGui::CloseCurrentPopup();
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Don't Save"))
            {
                sceneDirty = false;
                performPendingAction(ctx);
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel"))
            {
                pendingSceneAction = PendingSceneAction::None;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }

    void Editor::renderLoadErrorPopup(EditorContext& ctx)
    {
        if (showLoadErrorPopup) { ImGui::OpenPopup("Load Error"); showLoadErrorPopup = false; }
        if (ImGui::BeginPopupModal("Load Error", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::TextColored(ImVec4(0.95f, 0.36f, 0.32f, 1.0f), "%s", loadErrorTitle.c_str());
            ImGui::TextWrapped("%s", loadErrorDetail.c_str());
            ImGui::Separator();
            if (ImGui::Button("Open Recovery Demo Scene"))
            {
                PlayableGame::buildDemoScene(ctx.world, ctx.assets);
                clearSelection();
                sceneDirty = true;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Dismiss")) ImGui::CloseCurrentPopup();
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
                    ctx.assets.setProjectRoot(created.projectRoot);
                    ctx.assets.importProjectAssets(created.assetsDir);
                    loadScene(ProjectManager::resolvePath(created, created.startupScene), ctx.world, &ctx.assets, &ctx.project);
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
