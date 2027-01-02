/**
 * @file Editor.hpp
 * @brief Horizon Studio Dear ImGui editor workspace, panels, gizmo state, and cached asset browser.
 */
#pragma once

#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Audio/AudioEngine.hpp"
#include "horizon/Camera.hpp"
#include "horizon/Core/Benchmark.hpp"
#include "horizon/Core/Math.hpp"
#include "horizon/Core/Profiler.hpp"
#include "horizon/Editor/EditorHistory.hpp"
#include "horizon/Editor/EditorLayout.hpp"
#include "horizon/Editor/EditorPreferences.hpp"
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
#include <set>
#include <string>
#include <unordered_set>
#include <vector>

namespace horizon
{
    /// @brief Public struct EditorContext declared in Editor.hpp.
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

    /// @brief Public class Editor declared in Editor.hpp.
    class Editor
    {
    public:
        Editor() = default;
        ~Editor() = default;

        Editor(const Editor&) = delete;
        Editor& operator=(const Editor&) = delete;

        void loadWorkspaceLayout();
        void saveWorkspaceLayout() const;
        void loadPreferences();
        void savePreferences() const;

        bool isShowingWelcomeScreen() const noexcept { return showWelcomeScreen; }
        void setShowWelcomeScreen(bool show) noexcept { showWelcomeScreen = show; welcomeOverrideSet = true; }
        void invalidateAssetBrowserCache() noexcept { assetBrowserCacheDirty = true; }
        bool openProjectByPath(const std::filesystem::path& hprojPath, EditorContext& ctx);

        // v0.35+: Isolated OpenGL FBO material preview rendered cleanly outside ImGui frame.
        void renderMaterialPreviewIfNeeded(EditorContext& ctx);
        void cleanupGpuResources();

        void render(EditorContext& ctx);
        void resetHistory();

        void handleDroppedFiles(const std::vector<std::string>& paths, EditorContext& ctx);

        void triggerSave(EditorContext& ctx);
        void triggerUndo(World& world, AssetManager* assets = nullptr);
        void triggerRedo(World& world, AssetManager* assets = nullptr);
        void triggerDuplicate(World& world);
        void triggerDelete(World& world);
        void triggerFocusSelected(const World& world, Camera& camera);
        void triggerResetCamera(Camera& camera);
        void triggerSetGizmoMode(GizmoMode mode);
        void triggerRenameSelected();
        void triggerFocusHierarchySearch();
        void triggerToggleLeftPanel();
        void triggerToggleRightPanel();
        void triggerToggleBottomPanel();
        void resetWorkspaceLayout();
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
        void renderHierarchySidebar(EditorContext& ctx, float x, float y, float w, float h);
        void renderHierarchyNode(EditorContext& ctx, const GameObject& obj, const std::vector<std::uint64_t>& visibleOrder, bool filtered);
        void renderSplitterVertical(const char* id, float x, float y, float h, float& widthVar, float minW, float maxW, bool invertDelta);
        void renderSplitterHorizontal(const char* id, float x, float y, float w, float& heightVar, float minH, float maxH);
        void renderViewportPanel(EditorContext& ctx, float x, float y, float w, float h);
        void handleViewportGizmoDrag(EditorContext& ctx, float imgMinX, float imgMinY, float imgW, float imgH);
        void renderInspectorSidebar(EditorContext& ctx, float x, float y, float w, float h);
        void renderBottomDrawer(EditorContext& ctx, float x, float y, float w, float h);
        void renderStatusBar(EditorContext& ctx, float h);

        void renderAssetsTab(EditorContext& ctx);
        void renderMaterialsTab(EditorContext& ctx);
        void renderMaterialPopups(EditorContext& ctx);
        void openMaterialInEditor(const std::string& relPath);
        void convertObjectMaterialToHmat(EditorContext& ctx, GameObject& obj, const std::string& matName);
        void rebuildAssetBrowserCache(EditorContext& ctx);
        void renderAssetBrowserPreview(EditorContext& ctx, const AssetRecord* rec);
        void spawnAssetIntoScene(EditorContext& ctx, const std::string& relOrAbsPath);
        void renderAssetPopups(EditorContext& ctx);
        void renderWelcomeScreen(EditorContext& ctx);
        void renderChangeStoragePopup();
        void renderOpenProjectPopup(EditorContext& ctx);
        void renderConsoleTab();
        void renderProfilerTab(EditorContext& ctx);
        void startBenchmark(BenchmarkScenario scenario, EditorContext& ctx);
        void tickBenchmarkIfActive(EditorContext& ctx);
        void applySavedGraphicsPrefs(EditorContext& ctx);
        void persistGraphicsPrefs(const GraphicsSettings& gs);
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
        void selectRange(std::uint64_t anchorId, std::uint64_t targetId, const std::vector<std::uint64_t>& orderedIds);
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

        // Workspace layout state (persisted to editor_layout.ini, versioned HORIZON_LAYOUT 1).
        EditorLayoutConfig layout;
        float leftWidth = 270.0f;
        float rightWidth = 320.0f;
        float bottomHeight = 210.0f;
        int activeBottomTab = 0;
        bool showLeftPanel = true;
        bool showRightPanel = true;
        bool showBottomPanel = true;
        bool gameViewMode = false;
        bool layoutLoaded = false;

        // Hierarchy UI refinement state (v0.33+).
        std::uint64_t selectionAnchorId = 0;
        std::uint64_t renamingObjectId = 0;
        char renameBuffer[128] = "";
        bool focusRenameInput = false;
        bool focusHierarchySearch = false;
        std::uint64_t pendingReparentChildId = 0;
        std::uint64_t pendingReparentParentId = 0;
        bool hasPendingReparent = false;

        // Dedicated Asset Browser & Preview state (v0.34+).
        std::string assetBrowserCurrentFolder = "assets";
        std::string assetBrowserSelectedPath;
        bool assetBrowserGridView = true;
        int assetBrowserSortMode = 0;
        int assetBrowserTypeFilter = 0;
        char assetBrowserSearch[64] = "";
        char assetNewFolderName[64] = "NewFolder";
        char assetRenameBuffer[128] = "";
        std::string assetPendingActionPath;
        bool showAssetRenamePopup = false;
        bool showAssetDeleteConfirm = false;
        bool showAssetImportPanel = false;
        std::string assetBrowserMessage;
        float modelPreviewYaw = 0.65f;
        float modelPreviewPitch = 0.35f;
        float modelPreviewZoom = 1.0f;

        // Cached Asset Browser index (v0.34.1 — eliminates per-frame recursive disk scans & sorting!).
        struct CachedAssetItem
        {
            AssetRecord record;
            std::string filename;
            std::string shortName;
            bool isDuplicate = false;
        };
        bool assetBrowserCacheDirty = true;
        std::filesystem::path cachedProjectRoot;
        std::size_t cachedRegistryCount = 0;
        std::string cachedFilterFolder;
        int cachedFilterType = -1;
        int cachedSortMode = -1;
        std::string cachedSearchStr;
        std::string cachedSelectedPath;
        std::set<std::string> cachedFolders;
        std::vector<CachedAssetItem> cachedItems;
        std::size_t cachedMissingCount = 0;
        std::size_t cachedDupGroupCount = 0;
        bool cachedSelectedModified = false;
        std::vector<std::string> cachedSelectedMissingDeps;

        // Welcome Screen & User Preferences (v0.34.1).
        EditorPreferences preferences;
        bool prefsLoaded = false;
        bool graphicsPrefsApplied = false;

        // Advanced Profiler & Benchmark Mode state (v0.36+).
        BenchmarkSession benchmark;
        World benchmarkSavedWorld;
        bool hasBenchmarkSavedWorld = false;
        int benchmarkScenarioIdx = 0;
        int benchmarkWarmupFrames = 15;
        int benchmarkMeasureFrames = 120;
        std::string benchmarkStatusMessage;
        bool showWelcomeScreen = true;
        bool welcomeOverrideSet = false;
        bool showChangeStoragePopup = false;
        bool showOpenProjectPopup = false;
        char storagePathBuffer[260] = "";
        char openProjectPathBuffer[260] = "";
        std::string welcomeStatusMessage;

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

        // Dedicated Material Editor state (v0.35+).
        Framebuffer materialPreviewFbo;
        std::string activeMaterialPath;
        int currentBottomTab = 0;
        int materialPreviewShape = 0; // 0=Sphere, 1=Cube, 2=Plane
        float materialPreviewYaw = 28.0f;
        float materialPreviewPitch = 18.0f;
        bool materialPreviewNeedsRender = true;
        bool materialEditDragging = false;
        MaterialAsset materialEditDraft;
        MaterialAsset materialDragBefore;
        std::string materialEditorStatus;
        char materialNewNameBuffer[64] = "NewMaterial";
        char materialRenameBuffer[64] = "";
        bool showMaterialNewPopup = false;
        bool showMaterialRenamePopup = false;
        bool showMaterialDeleteConfirm = false;
        bool showMaterialConvertPopup = false;
        std::string materialConvertSourceName = "ConvertedMaterial";
        char materialConvertNameBuffer[64] = "ConvertedMaterial";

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
