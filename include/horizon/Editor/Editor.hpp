#pragma once

#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Audio/AudioEngine.hpp"
#include "horizon/Camera.hpp"
#include "horizon/Core/Math.hpp"
#include "horizon/Core/Profiler.hpp"
#include "horizon/Editor/EditorHistory.hpp"
#include "horizon/Editor/ViewportInteraction.hpp"
#include "horizon/Game/PlayableGame.hpp"
#include "horizon/Physics/PhysicsWorld.hpp"
#include "horizon/Project/BuildPipeline.hpp"
#include "horizon/Project/Project.hpp"
#include "horizon/Renderer.hpp"
#include "horizon/Renderer/Framebuffer.hpp"
#include "horizon/Scene/Mesh.hpp"
#include "horizon/Scene/SceneStorage.hpp"
#include "horizon/Scene/World.hpp"
#include "horizon/Scripting/ScriptCompiler.hpp"
#include "horizon/Scripting/ScriptEngine.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace horizon
{
    struct EditorContext
    {
        World& world;
        AssetManager& assets;
        Renderer& renderer;
        Camera& camera;
        Profiler& profiler;
        PhysicsWorld& physics;
        AudioEngine& audio;
        PlayableGame& game;
        ScriptEngine& scripts;
        Framebuffer& viewportFbo;
        ProjectConfig& project;
        bool& vsyncSetting;
        bool& exitRequested;
        int windowWidth;
        int windowHeight;
    };

    class Editor
    {
    public:
        Editor() = default;
        ~Editor() = default;

        Editor(const Editor&) = delete;
        Editor& operator=(const Editor&) = delete;

        void loadWorkspaceLayout();
        void saveWorkspaceLayout() const;

        void render(EditorContext& ctx);
        void resetHistory();

        void handleDroppedFiles(const std::vector<std::string>& paths, EditorContext& ctx);

        void triggerSave(EditorContext& ctx);
        void triggerUndo(World& world);
        void triggerRedo(World& world);
        void triggerDuplicate(World& world);
        void triggerDelete(World& world);
        void triggerFocusSelected(const World& world, Camera& camera);
        void triggerResetCamera(Camera& camera);
        bool cancelActiveInteraction(World& world);
        bool hasActiveInteraction() const noexcept { return interactionMode != ViewportInteractionMode::Idle; }
        ViewportInteractionMode getInteractionMode() const noexcept { return interactionMode; }
        void pruneSelection(const World& world);

        bool hasUnsavedChanges() const noexcept { return sceneDirty; }
        void requestExitWithGuard();
        void reportLoadFailure(const std::string& title, const std::string& detail);
        void setLoadedScenePath(const std::filesystem::path& path);

        GizmoRenderState getGizmoState(const World& world, const Camera& camera) const;
        void getViewportTargetSize(int& outW, int& outH) const noexcept;
        bool isViewportHovered() const noexcept { return viewportHovered; }

        // Exposed cleanly for headless unit testing of editor undo/redo & dirty state!
        EditorHistory& getHistory() noexcept { return history; }
        void setDirtyForTest(bool dirty) noexcept { sceneDirty = dirty; }

    private:
        void createPrimitiveObject(World& world, AssetManager& assets, MeshType type, const std::string& baseName);
        void createLightObject(World& world);
        void createEmptyObject(World& world);

        void refreshSceneList();
        bool saveCurrentScene(World& world, bool saveAs, const ProjectConfig* project = nullptr);
        bool loadScene(const std::filesystem::path& path, World& world, AssetManager* assets = nullptr, const ProjectConfig* project = nullptr);
        void performPendingAction(EditorContext& ctx);

        void renderMenuBar(EditorContext& ctx);
        void renderToolbar(EditorContext& ctx);
        void renderHierarchySidebar(EditorContext& ctx, float y, float h);
        void renderViewportPanel(EditorContext& ctx, float x, float y, float w, float h);
        void handleViewportGizmoDrag(EditorContext& ctx, float imgMinX, float imgMinY, float imgW, float imgH);
        void renderInspectorSidebar(EditorContext& ctx, float x, float y, float w, float h);
        void renderBottomDrawer(EditorContext& ctx, float x, float y, float w, float h);
        void renderStatusBar(EditorContext& ctx, float h);

        void renderAssetsTab(EditorContext& ctx);
        void renderConsoleTab();
        void renderProfilerTab(EditorContext& ctx);
        void renderScriptingTab(EditorContext& ctx);
        void renderBuildTab(EditorContext& ctx);
        void renderGraphicsTab(EditorContext& ctx);

        void renderUnsavedPopup(EditorContext& ctx);
        void renderAboutPopup();
        void renderNewProjectPopup(EditorContext& ctx);
        void renderLoadErrorPopup(EditorContext& ctx);
        void renderPlayModeHud(EditorContext& ctx);

        bool isSelected(std::uint64_t id) const;
        void selectSingle(std::uint64_t id);
        void toggleSelection(std::uint64_t id);
        void clearSelection();

        void pushUndoSnapshot(const World& world, const std::string& label = {});
        void markDirty(const std::string& message);

        enum class PendingSceneAction
        {
            None,
            NewScene,
            LoadScene,
            LoadDemoScene,
            NewProject,
            ExitApp
        };

        std::uint64_t selectedObjectId = 0;
        std::vector<std::uint64_t> selectedIds;

        SceneStorage sceneStorage;
        EditorHistory history;

        std::vector<std::filesystem::path> savedScenes;
        std::filesystem::path selectedScenePath;
        std::filesystem::path pendingScenePath;

        std::string currentScenePath;
        std::string sceneStatusMessage;

        // Workspace layout state (persisted to editor_layout.ini).
        float leftWidth = 270.0f;
        float rightWidth = 320.0f;
        float bottomHeight = 210.0f;
        int activeBottomTab = 0;
        bool showLeftPanel = true;
        bool showRightPanel = true;
        bool showBottomPanel = true;
        bool gameViewMode = false;
        bool layoutLoaded = false;

        // Interactive 3D Viewport & Gizmo state machine (v0.32+).
        struct GizmoObjectStartState
        {
            std::uint64_t id = 0;
            Vec3 pos;
            Vec3 rot;
            Vec3 scale;
        };

        ViewportInteractionMode interactionMode = ViewportInteractionMode::Idle;
        GizmoMode gizmoMode = GizmoMode::Move;
        GizmoSpace gizmoSpace = GizmoSpace::Global;
        GizmoAxis gizmoHoveredAxis = GizmoAxis::None;
        GizmoAxis gizmoActiveAxis = GizmoAxis::None;
        bool snapEnabled = false;
        float gridSnap = 0.5f;
        float angleSnap = 15.0f;
        float scaleSnap = 0.1f;
        float gizmoDragStartMouseX = 0.0f;
        float gizmoDragStartMouseY = 0.0f;
        float lastCamMouseX = 0.0f;
        float lastCamMouseY = 0.0f;
        Vec3 gizmoDragCenter;
        float gizmoDragScale = 1.0f;
        std::array<Vec3, 3> gizmoDragAxes{ Vec3(1, 0, 0), Vec3(0, 1, 0), Vec3(0, 0, 1) };
        std::vector<GizmoObjectStartState> gizmoStartStates;
        bool showSnapPopup = false;

        int viewportWidth = 640;
        int viewportHeight = 400;
        bool viewportHovered = false;

        // Active Inspector edit transaction tracking (prevents pre/post snapshot bugs).
        bool inspectorEditChanged = false;

        char sceneName[128] = "Untitled";
        char hierarchyFilter[64] = "";
        char objPathBuffer[260] = "";
        char texPathBuffer[260] = "";
        char wavPathBuffer[260] = "";
        char wavNameBuffer[64] = "custom_sfx";
        char scriptDllBuffer[260] = "scripts/SkyCollectorCS.Scripts.dll";
        char newScriptNameBuffer[64] = "MyBehaviour";
        int newScriptKind = 0;
        char newProjectNameBuffer[64] = "MyHorizonGame";
        char newProjectParentBuffer[260] = "out/projects";
        int newProjectTemplate = 0;
        char exportOutputBuffer[260] = "dist/ExportedGame";
        int exportProfileIdx = 1;
        char prefabPathBuffer[260] = "prefabs/object.hprefab";

        char objectNameBuffer[128] = "";
        char objectTagBuffer[64] = "";
        std::uint64_t lastEditedObjectId = 0;

        std::string lastScriptDiagnostics;
        ExportReport lastExportReport;
        bool hasExportReport = false;

        bool showLoadErrorPopup = false;
        std::string loadErrorTitle;
        std::string loadErrorDetail;

        bool sceneStorageInitialized = false;
        bool sceneDirty = false;
        bool showUnsavedChangesPopup = false;
        bool showAboutPopup = false;
        bool showNewProjectPopup = false;
        bool consoleAutoScroll = true;

        PendingSceneAction pendingSceneAction = PendingSceneAction::None;
    };
}
