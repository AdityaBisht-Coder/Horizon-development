#include "horizon/Editor/Editor.hpp"

#include "horizon/Audio/AudioBackend.hpp"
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
#include <set>
#include <string>
#include <unordered_set>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#endif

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

        void openExternalTarget(const std::wstring& target)
        {
#ifdef _WIN32
            ShellExecuteW(nullptr, L"open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#else
            (void)target;
#endif
        }

        void openUrlInBrowser(const char* url)
        {
            if (!url || !url[0]) return;
#ifdef _WIN32
            std::wstring wurl;
            for (const char* p = url; *p; ++p) wurl.push_back(static_cast<wchar_t>(static_cast<unsigned char>(*p)));
            openExternalTarget(wurl);
#else
            (void)url;
#endif
        }

        bool openFolderInExplorer(const std::filesystem::path& folder, std::string* errOut = nullptr)
        {
            std::error_code ec;
            if (!std::filesystem::exists(folder, ec))
            {
                std::filesystem::create_directories(folder, ec);
                if (ec)
                {
                    if (errOut) *errOut = "Could not create folder: " + ec.message();
                    return false;
                }
            }
#ifdef _WIN32
            const auto res = reinterpret_cast<std::uintptr_t>(
                ShellExecuteW(nullptr, L"open", folder.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL)
            );
            if (res <= 32)
            {
                if (errOut) *errOut = "Windows Explorer could not open folder.";
                return false;
            }
#endif
            return true;
        }

        std::filesystem::path getExecutableDirectory()
        {
#ifdef _WIN32
            wchar_t buf[MAX_PATH]{};
            const DWORD len = GetModuleFileNameW(nullptr, buf, MAX_PATH);
            if (len > 0 && len < MAX_PATH)
            {
                return std::filesystem::path(buf).parent_path();
            }
#endif
            return std::filesystem::current_path();
        }

        void openLocalDocOrUrl(const char* relativeDoc, const char* fallbackUrl)
        {
            const std::filesystem::path candidates[] = {
                getExecutableDirectory() / relativeDoc,
                std::filesystem::current_path() / relativeDoc
            };
            std::error_code ec;
            for (const auto& c : candidates)
            {
                if (std::filesystem::exists(c, ec) && std::filesystem::is_regular_file(c, ec))
                {
                    openExternalTarget(c.wstring());
                    return;
                }
            }
            openUrlInBrowser(fallbackUrl);
        }

        std::filesystem::path findSampleProjectPath()
        {
            const std::filesystem::path candidates[] = {
                getExecutableDirectory() / "examples" / "SkyCollectorCS" / "SkyCollectorCS.hproj",
                std::filesystem::current_path() / "examples" / "SkyCollectorCS" / "SkyCollectorCS.hproj"
            };
            std::error_code ec;
            for (const auto& c : candidates)
            {
                if (std::filesystem::exists(c, ec) && std::filesystem::is_regular_file(c, ec))
                {
                    return c;
                }
            }
            return {};
        }

        bool browseForHprojFile(std::filesystem::path& outPath, const std::string& initialDir)
        {
#ifdef _WIN32
            wchar_t fileBuf[MAX_PATH]{};
            OPENFILENAMEW ofn{};
            ofn.lStructSize = sizeof(ofn);
            ofn.lpstrFilter = L"Horizon Projects (*.hproj)\0*.hproj\0All Files (*.*)\0*.*\0";
            ofn.lpstrFile = fileBuf;
            ofn.nMaxFile = MAX_PATH;
            ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
            std::wstring initW;
            if (!initialDir.empty())
            {
                initW = std::filesystem::path(initialDir).wstring();
                ofn.lpstrInitialDir = initW.c_str();
            }
            if (GetOpenFileNameW(&ofn))
            {
                outPath = std::filesystem::path(fileBuf);
                return true;
            }
            return false;
#else
            (void)outPath;
            (void)initialDir;
            return false;
#endif
        }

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
        std::string err;
        if (layout.loadFromFile("editor_layout.ini", &err))
        {
            leftWidth = layout.leftWidth;
            rightWidth = layout.rightWidth;
            bottomHeight = layout.bottomHeight;
            activeBottomTab = layout.activeBottomTab;
            showLeftPanel = layout.showLeftPanel;
            showRightPanel = layout.showRightPanel;
            showBottomPanel = layout.showBottomPanel;
            snapEnabled = layout.snapEnabled;
            gridSnap = layout.gridSnap;
            angleSnap = layout.angleSnap;
            scaleSnap = layout.scaleSnap;
            assetBrowserGridView = layout.assetBrowserGridView;
            assetBrowserSortMode = layout.assetBrowserSortMode;
        }
        else
        {
            layout.resetToDefaults();
        }
    }

    void Editor::saveWorkspaceLayout() const
    {
        EditorLayoutConfig cfg = layout;
        cfg.leftWidth = leftWidth;
        cfg.rightWidth = rightWidth;
        cfg.bottomHeight = bottomHeight;
        cfg.activeBottomTab = activeBottomTab;
        cfg.showLeftPanel = showLeftPanel;
        cfg.showRightPanel = showRightPanel;
        cfg.showBottomPanel = showBottomPanel;
        cfg.snapEnabled = snapEnabled;
        cfg.gridSnap = gridSnap;
        cfg.angleSnap = angleSnap;
        cfg.scaleSnap = scaleSnap;
        cfg.assetBrowserGridView = assetBrowserGridView;
        cfg.assetBrowserSortMode = assetBrowserSortMode;
        cfg.sanitize();
        cfg.saveToFile("editor_layout.ini");
    }

    void Editor::loadPreferences()
    {
        prefsLoaded = true;
        std::string err;
        preferences.loadFromFile(EditorPreferences::getDefaultPreferencesPath(), &err);
        preferences.ensureDefaultProjectDir();
        copyToBuffer(newProjectParentBuffer, sizeof(newProjectParentBuffer), preferences.defaultProjectDir);
        copyToBuffer(storagePathBuffer, sizeof(storagePathBuffer), preferences.defaultProjectDir);
        if (!welcomeOverrideSet)
        {
            showWelcomeScreen = preferences.showWelcomeOnStartup;
        }
    }

    void Editor::savePreferences() const
    {
        preferences.saveToFile(EditorPreferences::getDefaultPreferencesPath());
    }

    bool Editor::openProjectByPath(const std::filesystem::path& hprojPath, EditorContext& ctx)
    {
        // Stage project config, assets, and startup scene transactionally so any failure
        // (invalid .hproj, missing startup scene, corrupted startup scene) rolls back
        // completely without mixing old & new state, falling back to demo, or clearing errors.
        ProjectConfig loaded;
        AssetManager stagedAssets;
        World stagedWorld;
        std::string err;
        if (!ProjectManager::openProjectTransactional(hprojPath, loaded, stagedAssets, stagedWorld, &err))
        {
            welcomeStatusMessage = "Failed to open project: " + err;
            sceneStatusMessage = welcomeStatusMessage;
            reportLoadFailure("Failed to open project: " + hprojPath.string(), err);
            return false;
        }

        // Commit succeeded: clear all stale editor, cache, history, selection, material, and benchmark state.
        if (benchmark.isRunning()) benchmark.cancel();
        benchmarkSavedWorld.clear();
        hasBenchmarkSavedWorld = false;
        benchmarkStatusMessage.clear();
        hasExportReport = false;
        lastExportReport = ExportReport{};
        cancelActiveInteraction(ctx.world);
        clearSelection();
        renamingObjectId = 0;
        lastEditedObjectId = 0;
        resetHistory();
        activeMaterialPath.clear();
        materialEditDragging = false;
        materialEditorStatus.clear();
        materialPreviewNeedsRender = true;

        ctx.project = loaded;
        ctx.assets.swap(stagedAssets);
        ctx.world.swap(stagedWorld);
        ctx.renderer.clearTextureCache();
        ctx.renderer.getGraphicsSettings().applyPreset(loaded.defaultQuality);

        const auto sceneFile = ProjectManager::resolvePath(loaded, loaded.startupScene);
        setLoadedScenePath(sceneFile);

        if (!loaded.scriptAssembly.empty() && ctx.scripts.isInitialized())
        {
            const auto sdll = ProjectManager::resolvePath(loaded, loaded.scriptAssembly);
            std::string serr;
            if (!ctx.scripts.loadAssembly(sdll, &serr))
            {
                Logger::instance().warn("Could not load project script assembly '" + sdll.string() + "': " + serr);
            }
        }

        preferences.addOrTouchRecentProject(loaded.name, hprojPath);
        savePreferences();

        sceneStorageInitialized = false;
        assetBrowserCurrentFolder = loaded.assetsDir.empty() ? "assets" : PathResolver::normalizeSlashes(loaded.assetsDir);
        assetBrowserSelectedPath.clear();
        assetBrowserCacheDirty = true;
        showWelcomeScreen = false;
        welcomeStatusMessage.clear();
        sceneStatusMessage = "Opened project: " + loaded.name;
        return true;
    }

    void Editor::resetWorkspaceLayout()
    {
        layout.resetToDefaults();
        leftWidth = layout.leftWidth;
        rightWidth = layout.rightWidth;
        bottomHeight = layout.bottomHeight;
        activeBottomTab = layout.activeBottomTab;
        showLeftPanel = layout.showLeftPanel;
        showRightPanel = layout.showRightPanel;
        showBottomPanel = layout.showBottomPanel;
        snapEnabled = layout.snapEnabled;
        gridSnap = layout.gridSnap;
        angleSnap = layout.angleSnap;
        scaleSnap = layout.scaleSnap;
        saveWorkspaceLayout();
        sceneStatusMessage = "Workspace layout reset to defaults.";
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
        selectionAnchorId = id;
    }

    void Editor::selectRange(std::uint64_t anchorId, std::uint64_t targetId, const std::vector<std::uint64_t>& orderedIds)
    {
        const auto itA = std::find(orderedIds.begin(), orderedIds.end(), anchorId);
        const auto itB = std::find(orderedIds.begin(), orderedIds.end(), targetId);
        if (itA == orderedIds.end() || itB == orderedIds.end())
        {
            selectSingle(targetId);
            return;
        }
        const auto first = (itA <= itB) ? itA : itB;
        const auto last = (itA <= itB) ? itB : itA;
        selectedIds.assign(first, last + 1);
        selectedObjectId = targetId;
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
            selectionAnchorId = id;
        }
    }

    void Editor::clearSelection()
    {
        selectedIds.clear();
        selectedObjectId = 0;
        selectionAnchorId = 0;
        renamingObjectId = 0;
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

    void Editor::triggerSetGizmoMode(GizmoMode mode)
    {
        gizmoMode = mode;
        const char* names[] = { "Select", "Move", "Rotate", "Scale" };
        const int idx = std::clamp(static_cast<int>(mode), 0, 3);
        sceneStatusMessage = std::string("Tool: ") + names[idx];
    }

    void Editor::triggerRenameSelected()
    {
        if (selectedObjectId != 0)
        {
            renamingObjectId = selectedObjectId;
            focusRenameInput = true;
            showLeftPanel = true;
        }
    }

    void Editor::triggerFocusHierarchySearch()
    {
        showLeftPanel = true;
        focusHierarchySearch = true;
    }

    void Editor::triggerToggleLeftPanel() { showLeftPanel = !showLeftPanel; saveWorkspaceLayout(); }
    void Editor::triggerToggleRightPanel() { showRightPanel = !showRightPanel; saveWorkspaceLayout(); }
    void Editor::triggerToggleBottomPanel() { showBottomPanel = !showBottomPanel; saveWorkspaceLayout(); }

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

    void Editor::spawnAssetIntoScene(EditorContext& ctx, const std::string& relOrAbsPath)
    {
        const std::filesystem::path p(relOrAbsPath);
        const std::string ext = toLowerCopy(p.extension().string());
        std::string err;

        if (ext == ".gltf" || ext == ".glb")
        {
            GltfImportData importData;
            if (!ctx.assets.loadGltfScene(relOrAbsPath, importData, &err))
            {
                assetBrowserMessage = "glTF/GLB load failed: " + err;
                Logger::instance().error(assetBrowserMessage);
                return;
            }
            auto applyGltfMaterial = [](Material& dst, const GltfMaterialInfo& src) {
                dst.color = src.baseColor;
                dst.alpha = src.alpha;
                dst.alphaMode = src.alphaMode;
                dst.alphaCutoff = src.alphaCutoff;
                dst.doubleSided = src.doubleSided;
                dst.transparent = (src.alphaMode == AlphaMode::Blend) || (src.alpha < 0.99f);
                dst.metallic = src.metallic;
                dst.roughness = std::max(0.05f, src.roughness);
                dst.emissionEnabled = src.emissionEnabled;
                dst.emissiveColor = src.emissiveColor;
                dst.emissiveIntensity = src.emissiveIntensity;
                dst.occlusionStrength = src.occlusionStrength;
                if (!src.resolvedAlbedoKey.empty()) dst.albedoMap = src.resolvedAlbedoKey;
                if (!src.resolvedNormalKey.empty()) dst.normalMap = src.resolvedNormalKey;
                if (!src.resolvedMetallicKey.empty()) dst.metallicMap = src.resolvedMetallicKey;
                if (!src.resolvedRoughnessKey.empty()) dst.roughnessMap = src.resolvedRoughnessKey;
                if (!src.resolvedEmissiveKey.empty()) dst.emissiveMap = src.resolvedEmissiveKey;
                if (!src.resolvedOcclusionKey.empty()) dst.occlusionMap = src.resolvedOcclusionKey;
            };

            std::size_t texturedMeshCount = 0;
            pushUndoSnapshot(ctx.world, "Import glTF/GLB");
            if (importData.nodes.size() > 1)
            {
                GameObject& root = ctx.world.createObject(ctx.world.generateUniqueName(p.stem().string()));
                std::vector<std::uint64_t> createdIds;
                createdIds.reserve(importData.nodes.size());
                for (const auto& node : importData.nodes)
                {
                    GameObject& go = ctx.world.createObject(ctx.world.generateUniqueName(node.name));
                    if (node.mesh)
                    {
                        go.setMesh(node.mesh);
                        applyGltfMaterial(go.getMaterial(), node.material);
                        if (!go.getMaterial().albedoMap.empty()) ++texturedMeshCount;
                    }
                    go.getTransform().position = node.localPosition;
                    go.getTransform().rotation = node.localRotationDeg;
                    go.getTransform().scale = node.localScale;
                    createdIds.push_back(go.getId());
                }
                for (std::size_t i = 0; i < importData.nodes.size(); ++i)
                {
                    const int parentIdx = importData.nodes[i].parentNodeIndex;
                    if (parentIdx >= 0 && static_cast<std::size_t>(parentIdx) < createdIds.size())
                    {
                        ctx.world.reparentObject(createdIds[i], createdIds[static_cast<std::size_t>(parentIdx)]);
                    }
                    else
                    {
                        ctx.world.reparentObject(createdIds[i], root.getId());
                    }
                }
                selectSingle(root.getId());
                markDirty("Imported glTF hierarchy (" + std::to_string(importData.nodes.size()) +
                    " meshes, " + std::to_string(texturedMeshCount) + " textured): " + root.getName());
            }
            else
            {
                GameObject& obj = ctx.world.createObject(ctx.world.generateUniqueName(p.stem().string()));
                obj.setMesh(importData.combinedMesh);
                if (!importData.nodes.empty())
                {
                    applyGltfMaterial(obj.getMaterial(), importData.nodes[0].material);
                    if (!obj.getMaterial().albedoMap.empty()) ++texturedMeshCount;
                }
                selectSingle(obj.getId());
                markDirty("Imported model (" + std::to_string(texturedMeshCount) + " textured): " + obj.getName());
            }
            assetBrowserCacheDirty = true;
            if (!importData.warnings.empty())
            {
                assetBrowserMessage = "Imported with " + std::to_string(importData.warnings.size()) + " texture warning(s) — see Console.";
            }
            Logger::instance().info(
                "Spawned glTF/GLB asset: " + relOrAbsPath +
                " (" + std::to_string(importData.nodes.size()) + " mesh(es), " +
                std::to_string(texturedMeshCount) + " textured, " +
                std::to_string(importData.images.size()) + " image(s))."
            );
        }
        else if (ext == ".obj")
        {
            if (auto mesh = ctx.assets.loadObjMesh(relOrAbsPath, &err))
            {
                pushUndoSnapshot(ctx.world, "Import OBJ");
                GameObject& obj = ctx.world.createObject(ctx.world.generateUniqueName(p.stem().string()));
                obj.setMesh(mesh);
                selectSingle(obj.getId());
                markDirty("Imported OBJ: " + obj.getName());
                Logger::instance().info("Spawned OBJ asset: " + relOrAbsPath);
            }
            else
            {
                assetBrowserMessage = "OBJ load failed: " + err;
                Logger::instance().error(assetBrowserMessage);
            }
        }
        else if (ext == ".bmp" || ext == ".tga" || ext == ".ppm" || ext == ".png" || ext == ".jpg" || ext == ".jpeg")
        {
            if (auto tex = ctx.assets.loadTexture(relOrAbsPath, {}, &err))
            {
                if (!selectedIds.empty())
                {
                    pushUndoSnapshot(ctx.world, "Apply Texture");
                    for (std::uint64_t id : selectedIds)
                    {
                        if (GameObject* sel = ctx.world.findObjectById(id))
                            sel->getMaterial().albedoMap = tex->name;
                    }
                    markDirty("Applied texture: " + tex->name);
                }
                else
                {
                    assetBrowserMessage = "Loaded texture (select an object to apply): " + tex->name;
                }
                Logger::instance().info("Texture loaded: " + tex->name);
            }
            else
            {
                assetBrowserMessage = "Texture load failed: " + err;
                Logger::instance().error(assetBrowserMessage);
            }
        }
        else if (ext == ".wav" || ext == ".mp3" || ext == ".m4a" || ext == ".aac" || ext == ".flac" || ext == ".wma")
        {
            std::filesystem::path resolved(relOrAbsPath);
            if (!ctx.assets.getProjectRoot().empty())
            {
                std::filesystem::path tmp;
                if (PathResolver::resolveInProject(ctx.assets.getProjectRoot(), relOrAbsPath, tmp))
                    resolved = tmp;
            }
            const std::string clipName = p.stem().string();
            if (ctx.audio.loadAudioFile(clipName, resolved.string(), &err))
            {
                ctx.audio.playClip(clipName, 0.85f);
                assetBrowserMessage = "Playing audio: " + clipName;
                Logger::instance().info("Audio loaded & previewed: " + clipName);
            }
            else
            {
                assetBrowserMessage = "WAV load failed: " + err;
                Logger::instance().error(assetBrowserMessage);
            }
        }
        else if (ext == ".hmat")
        {
            std::string matErr;
            auto mat = ctx.assets.loadMaterialAsset(relOrAbsPath, &matErr);
            if (!mat)
            {
                assetBrowserMessage = "Material load failed: " + matErr;
                Logger::instance().error(assetBrowserMessage);
                return;
            }
            if (!selectedIds.empty())
            {
                pushUndoSnapshot(ctx.world, "Apply Material Asset");
                for (std::uint64_t id : selectedIds)
                {
                    if (GameObject* sel = ctx.world.findObjectById(id))
                        mat->applyTo(sel->getMaterial(), mat->relativePath);
                }
                markDirty("Applied material: " + mat->name);
            }
            openMaterialInEditor(mat->relativePath);
            assetBrowserMessage = "Opened material: " + mat->name;
            Logger::instance().info("Loaded material asset: " + mat->relativePath);
        }
        else if (ext == ".hscene")
        {
            std::filesystem::path resolved(relOrAbsPath);
            if (!ctx.assets.getProjectRoot().empty())
            {
                std::filesystem::path tmp;
                if (PathResolver::resolveInProject(ctx.assets.getProjectRoot(), relOrAbsPath, tmp))
                    resolved = tmp;
            }
            pendingScenePath = resolved;
            pendingSceneAction = PendingSceneAction::LoadScene;
            if (sceneDirty) showUnsavedChangesPopup = true;
            else performPendingAction(ctx);
        }
        else if (ext == ".hprefab")
        {
            std::filesystem::path resolved(relOrAbsPath);
            if (!ctx.assets.getProjectRoot().empty())
            {
                std::filesystem::path tmp;
                if (PathResolver::resolveInProject(ctx.assets.getProjectRoot(), relOrAbsPath, tmp))
                    resolved = tmp;
            }
            pushUndoSnapshot(ctx.world, "Spawn Prefab");
            if (GameObject* spawned = Prefab::spawnFromFile(ctx.world, resolved, Vec3(0, 1, 0), &err))
            {
                selectSingle(spawned->getId());
                markDirty("Spawned prefab: " + spawned->getName());
            }
            else
            {
                assetBrowserMessage = "Prefab spawn failed: " + err;
                Logger::instance().error(assetBrowserMessage);
            }
        }
        else if (ext == ".dll")
        {
            std::filesystem::path resolved(relOrAbsPath);
            if (!ctx.assets.getProjectRoot().empty())
            {
                std::filesystem::path tmp;
                if (PathResolver::resolveInProject(ctx.assets.getProjectRoot(), relOrAbsPath, tmp))
                    resolved = tmp;
            }
            if (ctx.scripts.loadAssembly(resolved, &err))
            {
                copyToBuffer(scriptDllBuffer, sizeof(scriptDllBuffer), resolved.string());
                assetBrowserMessage = "Loaded script assembly: " + p.filename().string();
            }
            else
            {
                assetBrowserMessage = "Assembly load failed: " + err;
            }
        }
    }

    void Editor::handleDroppedFiles(const std::vector<std::string>& paths, EditorContext& ctx)
    {
        for (const auto& raw : paths)
        {
            spawnAssetIntoScene(ctx, raw);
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

    namespace
    {
        std::string serializeMatToText(const MaterialAsset& mat, const std::filesystem::path& projectRoot)
        {
            const auto tmp = std::filesystem::temp_directory_path() / "horizon_mat_undo_tmp.hmat";
            std::string err;
            if (!mat.saveToFile(tmp, projectRoot, &err)) return {};
            std::ifstream f(tmp);
            std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            std::error_code ec;
            std::filesystem::remove(tmp, ec);
            return text;
        }

        void applyMatTextToAssets(
            AssetManager& assets,
            const std::string& relPath,
            const std::string& serializedText,
            World& world,
            bool& previewDirty,
            std::string& statusOut
        )
        {
            if (relPath.empty() || serializedText.empty()) return;
            const auto tmp = std::filesystem::temp_directory_path() / "horizon_mat_restore_tmp.hmat";
            {
                std::ofstream f(tmp, std::ios::out | std::ios::trunc);
                f << serializedText;
            }
            MaterialAsset restored;
            std::string err;
            if (restored.loadFromFile(tmp, assets.getProjectRoot(), &err))
            {
                if (assets.saveMaterialAsset(relPath, restored, &err))
                {
                    assets.applyMaterialToWorld(relPath, world);
                    previewDirty = true;
                    statusOut = "Restored " + relPath + " (synced to disk).";
                }
                else
                {
                    statusOut = "Undo disk sync failed: " + err;
                }
            }
            std::error_code ec;
            std::filesystem::remove(tmp, ec);
        }
    }

    void Editor::triggerUndo(World& world, AssetManager* assets)
    {
        MaterialUndoPatch patch;
        if (history.undo(world, &patch))
        {
            if (assets && !patch.relativePath.empty() && !patch.beforeFileContents.empty())
            {
                applyMatTextToAssets(*assets, patch.relativePath, patch.beforeFileContents,
                    world, materialPreviewNeedsRender, materialEditorStatus);
            }
            if (!world.isEntityAlive(selectedObjectId)) clearSelection();
            markDirty("Undo applied.");
        }
    }

    void Editor::triggerRedo(World& world, AssetManager* assets)
    {
        MaterialUndoPatch patch;
        if (history.redo(world, &patch))
        {
            if (assets && !patch.relativePath.empty() && !patch.afterFileContents.empty())
            {
                applyMatTextToAssets(*assets, patch.relativePath, patch.afterFileContents,
                    world, materialPreviewNeedsRender, materialEditorStatus);
            }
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
        if (!prefsLoaded) loadPreferences();
        if (!graphicsPrefsApplied) applySavedGraphicsPrefs(ctx);
        tickBenchmarkIfActive(ctx);
        if (!sceneStorageInitialized) refreshSceneList();

        if (ctx.game.isActive())
        {
            renderPlayModeHud(ctx);
            return;
        }

        if (showWelcomeScreen)
        {
            renderWelcomeScreen(ctx);
            renderNewProjectPopup(ctx);
            renderOpenProjectPopup(ctx);
            renderChangeStoragePopup();
            renderLoadErrorPopup(ctx);
            renderUnsavedPopup(ctx);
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
        constexpr float kSplitSize = 5.0f;

        float actualLeftW = 0.0f;
        float actualRightW = 0.0f;
        float actualBottomH = 0.0f;
        EditorLayoutConfig curCfg = layout;
        curCfg.leftWidth = leftWidth;
        curCfg.rightWidth = rightWidth;
        curCfg.bottomHeight = bottomHeight;
        curCfg.showLeftPanel = showLeftPanel;
        curCfg.showRightPanel = showRightPanel;
        curCfg.showBottomPanel = showBottomPanel;
        curCfg.clampToWindow(W, H, actualLeftW, actualRightW, actualBottomH);

        const float upperH = std::max(120.0f, bodyH - actualBottomH - (showBottomPanel ? kSplitSize : 0.0f));
        const float leftGap = showLeftPanel ? kSplitSize : 0.0f;
        const float rightGap = showRightPanel ? kSplitSize : 0.0f;
        const float centerW = std::max(220.0f, W - actualLeftW - actualRightW - leftGap - rightGap);

        if (showLeftPanel)
        {
            renderHierarchySidebar(ctx, 0.0f, bodyY, actualLeftW, upperH);
            renderSplitterVertical("##LeftSplit", actualLeftW, bodyY, upperH, leftWidth, 180.0f, std::max(180.0f, W * 0.36f), false);
        }

        renderViewportPanel(ctx, actualLeftW + leftGap, bodyY, centerW, upperH);

        if (showRightPanel)
        {
            renderSplitterVertical("##RightSplit", actualLeftW + leftGap + centerW, bodyY, upperH, rightWidth, 240.0f, std::max(240.0f, W * 0.38f), true);
            renderInspectorSidebar(ctx, actualLeftW + leftGap + centerW + rightGap, bodyY, actualRightW, upperH);
        }

        if (showBottomPanel)
        {
            renderSplitterHorizontal("##BottomSplit", 0.0f, bodyY + upperH, W, bottomHeight, 120.0f, std::max(120.0f, bodyH * 0.52f));
            renderBottomDrawer(ctx, 0.0f, bodyY + upperH + kSplitSize, W, actualBottomH);
        }

        renderStatusBar(ctx, kStatusH);

        renderUnsavedPopup(ctx);
        renderAboutPopup();
        renderNewProjectPopup(ctx);
        renderOpenProjectPopup(ctx);
        renderChangeStoragePopup();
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
            if (ImGui::MenuItem("Welcome Screen"))
            {
                showWelcomeScreen = true;
            }
            if (ImGui::MenuItem("New Project..."))
            {
                pendingSceneAction = PendingSceneAction::NewProject;
                if (sceneDirty) showUnsavedChangesPopup = true; else showNewProjectPopup = true;
            }
            if (ImGui::MenuItem("Open Project..."))
            {
                std::filesystem::path chosen;
                if (browseForHprojFile(chosen, preferences.defaultProjectDir))
                {
                    openProjectByPath(chosen, ctx);
                }
                else
                {
                    showOpenProjectPopup = true;
                }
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
            if (ImGui::MenuItem("Undo", "Ctrl+Z", false, history.canUndo())) triggerUndo(ctx.world, &ctx.assets);
            if (ImGui::MenuItem("Redo", "Ctrl+Y", false, history.canRedo())) triggerRedo(ctx.world, &ctx.assets);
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
            if (ImGui::MenuItem("Hierarchy Sidebar", "Ctrl+1", &showLeftPanel)) saveWorkspaceLayout();
            if (ImGui::MenuItem("Inspector Sidebar", "Ctrl+2", &showRightPanel)) saveWorkspaceLayout();
            if (ImGui::MenuItem("Bottom Drawer", "Ctrl+3", &showBottomPanel)) saveWorkspaceLayout();
            ImGui::Separator();
            if (ImGui::MenuItem("Search Hierarchy", "Ctrl+F")) triggerFocusHierarchySearch();
            if (ImGui::MenuItem("Rename Selected", "F2", false, selectedObjectId != 0)) triggerRenameSelected();
            ImGui::Separator();
            if (ImGui::MenuItem("Assets")) { showBottomPanel = true; activeBottomTab = 0; }
            if (ImGui::MenuItem("Console")) { showBottomPanel = true; activeBottomTab = 1; }
            if (ImGui::MenuItem("Profiler")) { showBottomPanel = true; activeBottomTab = 2; }
            if (ImGui::MenuItem("C# Scripting")) { showBottomPanel = true; activeBottomTab = 3; }
            if (ImGui::MenuItem("Build & Export")) { showBottomPanel = true; activeBottomTab = 4; }
            if (ImGui::MenuItem("Graphics & Lighting")) { showBottomPanel = true; activeBottomTab = 5; }
            ImGui::Separator();
            if (ImGui::MenuItem("Save Workspace Layout")) { saveWorkspaceLayout(); sceneStatusMessage = "Workspace layout saved."; }
            if (ImGui::MenuItem("Reset Workspace Layout")) resetWorkspaceLayout();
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
        if (ImGui::Button("Undo")) triggerUndo(ctx.world, &ctx.assets);
        ImGui::SameLine();
        if (ImGui::Button("Redo")) triggerRedo(ctx.world, &ctx.assets);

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

    void Editor::renderSplitterVertical(
        const char* id, float x, float y, float h, float& widthVar, float minW, float maxW, bool invertDelta
    )
    {
        constexpr float kW = 5.0f;
        ImGui::SetNextWindowPos(ImVec2(x, y));
        ImGui::SetNextWindowSize(ImVec2(kW, h));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.08f, 0.085f, 0.095f, 1.0f));
        ImGui::Begin(id, nullptr,
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);

        ImGui::InvisibleButton(id, ImVec2(kW, h));
        const bool hovered = ImGui::IsItemHovered();
        const bool active = ImGui::IsItemActive();
        if (hovered || active)
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
            const ImVec2 mn = ImGui::GetItemRectMin();
            const ImVec2 mx = ImGui::GetItemRectMax();
            const ImU32 col = active ? IM_COL32(226, 190, 115, 255) : IM_COL32(197, 155, 78, 210);
            ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(mn.x + 1.0f, mn.y), ImVec2(mx.x - 1.0f, mx.y), col);
        }
        if (active)
        {
            const float dx = ImGui::GetIO().MouseDelta.x;
            widthVar = std::clamp(widthVar + (invertDelta ? -dx : dx), minW, maxW);
        }
        if (ImGui::IsItemDeactivated()) saveWorkspaceLayout();

        ImGui::End();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(2);
    }

    void Editor::renderSplitterHorizontal(
        const char* id, float x, float y, float w, float& heightVar, float minH, float maxH
    )
    {
        constexpr float kH = 5.0f;
        ImGui::SetNextWindowPos(ImVec2(x, y));
        ImGui::SetNextWindowSize(ImVec2(w, kH));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.08f, 0.085f, 0.095f, 1.0f));
        ImGui::Begin(id, nullptr,
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);

        ImGui::InvisibleButton(id, ImVec2(w, kH));
        const bool hovered = ImGui::IsItemHovered();
        const bool active = ImGui::IsItemActive();
        if (hovered || active)
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
            const ImVec2 mn = ImGui::GetItemRectMin();
            const ImVec2 mx = ImGui::GetItemRectMax();
            const ImU32 col = active ? IM_COL32(226, 190, 115, 255) : IM_COL32(197, 155, 78, 210);
            ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(mn.x, mn.y + 1.0f), ImVec2(mx.x, mx.y - 1.0f), col);
        }
        if (active)
        {
            heightVar = std::clamp(heightVar - ImGui::GetIO().MouseDelta.y, minH, maxH);
        }
        if (ImGui::IsItemDeactivated()) saveWorkspaceLayout();

        ImGui::End();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(2);
    }

    void Editor::renderHierarchyNode(
        EditorContext& ctx,
        const GameObject& obj,
        const std::vector<std::uint64_t>& visibleOrder,
        bool filtered
    )
    {
        const std::uint64_t id = obj.getId();
        const auto children = filtered ? std::vector<const GameObject*>{} : ctx.world.getChildren(id);
        const bool hasChildren = !children.empty();

        ImGui::PushID(static_cast<int>(id));

        bool vis = obj.isVisible();
        if (ImGui::Checkbox("##vis", &vis))
        {
            if (GameObject* mut = ctx.world.findObjectById(id))
            {
                pushUndoSnapshot(ctx.world, "Toggle Visibility");
                mut->setVisible(vis);
                markDirty("Visibility changed.");
            }
        }
        ImGui::SameLine();

        // Inline F2 rename input.
        if (renamingObjectId == id)
        {
            if (focusRenameInput)
            {
                copyToBuffer(renameBuffer, sizeof(renameBuffer), obj.getName());
                ImGui::SetKeyboardFocusHere();
                focusRenameInput = false;
            }
            ImGui::SetNextItemWidth(-4.0f);
            const bool enter = ImGui::InputText("##rename", renameBuffer, sizeof(renameBuffer),
                ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
            if (enter || ImGui::IsItemDeactivatedAfterEdit())
            {
                if (std::strlen(renameBuffer) > 0 && renameBuffer != obj.getName())
                {
                    if (GameObject* mut = ctx.world.findObjectById(id))
                    {
                        pushUndoSnapshot(ctx.world, "Rename");
                        mut->setName(renameBuffer);
                        copyToBuffer(objectNameBuffer, sizeof(objectNameBuffer), renameBuffer);
                        markDirty("Renamed object.");
                        ctx.world.markModified();
                    }
                }
                renamingObjectId = 0;
            }
            else if (ImGui::IsKeyPressed(ImGuiKey_Escape))
            {
                renamingObjectId = 0;
            }
            ImGui::PopID();
            return;
        }

        const char* badge = obj.getLight().enabled ? " [L]" :
                            (!obj.getScripts().empty() ? " [C#]" :
                            (obj.getPhysics().enabled ? " [P]" : ""));
        std::string displayLabel = obj.getName() + badge;
        if (filtered && obj.getParentId() != 0)
        {
            if (const GameObject* parent = ctx.world.findObjectById(obj.getParentId()))
                displayLabel += "  <" + parent->getName() + ">";
        }

        ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_DefaultOpen;
        if (!hasChildren) flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
        if (isSelected(id)) flags |= ImGuiTreeNodeFlags_Selected;

        const bool opened = ImGui::TreeNodeEx(displayLabel.c_str(), flags);

        if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
        {
            if (ImGui::GetIO().KeyShift && selectionAnchorId != 0)
                selectRange(selectionAnchorId, id, visibleOrder);
            else if (ImGui::GetIO().KeyCtrl)
                toggleSelection(id);
            else
                selectSingle(id);
        }

        // Drag-and-drop parenting source & target.
        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_None))
        {
            ImGui::SetDragDropPayload("HORIZON_ENTITY_ID", &id, sizeof(std::uint64_t));
            ImGui::Text("Move: %s", obj.getName().c_str());
            ImGui::EndDragDropSource();
        }
        if (ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("HORIZON_ENTITY_ID"))
            {
                if (payload->DataSize == sizeof(std::uint64_t))
                {
                    const std::uint64_t draggedId = *static_cast<const std::uint64_t*>(payload->Data);
                    if (ctx.world.canReparent(draggedId, id))
                    {
                        pendingReparentChildId = draggedId;
                        pendingReparentParentId = id;
                        hasPendingReparent = true;
                    }
                    else
                    {
                        sceneStatusMessage = "Cannot parent object to itself or its descendant.";
                    }
                }
            }
            ImGui::EndDragDropTarget();
        }

        if (ImGui::BeginPopupContextItem())
        {
            if (!isSelected(id)) selectSingle(id);
            if (ImGui::MenuItem("Rename", "F2")) { renamingObjectId = id; focusRenameInput = true; }
            if (ImGui::MenuItem("Duplicate", "Ctrl+D")) triggerDuplicate(ctx.world);
            if (ImGui::MenuItem("Delete", "Del")) triggerDelete(ctx.world);
            ImGui::Separator();
            if (ImGui::MenuItem("Create Empty Child"))
            {
                pushUndoSnapshot(ctx.world, "Create Empty Child");
                GameObject& child = ctx.world.createObject(ctx.world.generateUniqueName("ChildObject"));
                child.setParentId(id);
                selectSingle(child.getId());
                markDirty("Created child object.");
            }
            if (obj.getParentId() != 0 && ImGui::MenuItem("Unparent to Root"))
            {
                pendingReparentChildId = id;
                pendingReparentParentId = 0;
                hasPendingReparent = true;
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Focus Camera", "F")) triggerFocusSelected(ctx.world, ctx.camera);
            if (ImGui::MenuItem("Save as Prefab"))
            {
                std::string err;
                Prefab::saveObjectToFile(ctx.world, id, prefabPathBuffer, &err);
                Logger::instance().info("Saved prefab: " + std::string(prefabPathBuffer));
            }
            ImGui::EndPopup();
        }

        if (hasChildren && opened)
        {
            for (const GameObject* ch : children)
            {
                if (ch) renderHierarchyNode(ctx, *ch, visibleOrder, false);
            }
            ImGui::TreePop();
        }

        ImGui::PopID();
    }

    void Editor::renderHierarchySidebar(EditorContext& ctx, float x, float y, float w, float h)
    {
        ImGui::SetNextWindowPos(ImVec2(x, y));
        ImGui::SetNextWindowSize(ImVec2(w, h));
        ImGui::Begin("Hierarchy", &showLeftPanel,
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);

        if (ImGui::SmallButton("+ Cube")) createPrimitiveObject(ctx.world, ctx.assets, MeshType::Cube, "Cube");
        ImGui::SameLine();
        if (ImGui::SmallButton("+ Sphere")) createPrimitiveObject(ctx.world, ctx.assets, MeshType::Sphere, "Sphere");
        ImGui::SameLine();
        if (ImGui::SmallButton("+ Light")) createLightObject(ctx.world);
        if (ImGui::SmallButton("+ Empty")) createEmptyObject(ctx.world);

        if (focusHierarchySearch)
        {
            ImGui::SetKeyboardFocusHere();
            focusHierarchySearch = false;
        }
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputTextWithHint("##HFilter", "Search scene... (Ctrl+F)", hierarchyFilter, sizeof(hierarchyFilter));
        const std::string filterLower = toLowerCopy(hierarchyFilter);
        const bool isFiltered = !filterLower.empty();

        // Scene root drop bar (drop any entity here to unparent it).
        ImGui::TextDisabled("Scene Root");
        if (ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("HORIZON_ENTITY_ID"))
            {
                if (payload->DataSize == sizeof(std::uint64_t))
                {
                    pendingReparentChildId = *static_cast<const std::uint64_t*>(payload->Data);
                    pendingReparentParentId = 0;
                    hasPendingReparent = true;
                }
            }
            ImGui::EndDragDropTarget();
        }
        ImGui::Separator();

        // Build visible order list for Shift+Click range selection.
        std::vector<std::uint64_t> visibleOrder;
        std::function<void(const GameObject&)> collectOrder = [&](const GameObject& node) {
            visibleOrder.push_back(node.getId());
            for (const GameObject* ch : ctx.world.getChildren(node.getId()))
                if (ch) collectOrder(*ch);
        };
        if (isFiltered)
        {
            for (const auto& obj : ctx.world.getObjects())
            {
                if (!obj) continue;
                if (toLowerCopy(obj->getName()).find(filterLower) != std::string::npos ||
                    toLowerCopy(obj->getTag()).find(filterLower) != std::string::npos)
                {
                    visibleOrder.push_back(obj->getId());
                }
            }
        }
        else
        {
            for (const GameObject* root : ctx.world.getRootObjects())
                if (root) collectOrder(*root);
        }

        ImGui::BeginChild("HierarchyList", ImVec2(0, -110.0f), false);
        if (isFiltered)
        {
            for (const auto& obj : ctx.world.getObjects())
            {
                if (!obj) continue;
                if (toLowerCopy(obj->getName()).find(filterLower) == std::string::npos &&
                    toLowerCopy(obj->getTag()).find(filterLower) == std::string::npos)
                    continue;
                renderHierarchyNode(ctx, *obj, visibleOrder, true);
            }
        }
        else
        {
            for (const GameObject* root : ctx.world.getRootObjects())
            {
                if (root) renderHierarchyNode(ctx, *root, visibleOrder, false);
            }
        }
        ImGui::EndChild();

        // Execute deferred drag-and-drop / context reparent safely outside tree traversal.
        if (hasPendingReparent)
        {
            hasPendingReparent = false;
            if (ctx.world.canReparent(pendingReparentChildId, pendingReparentParentId))
            {
                pushUndoSnapshot(ctx.world, "Reparent Object");
                if (ctx.world.reparentObject(pendingReparentChildId, pendingReparentParentId))
                {
                    markDirty(pendingReparentParentId == 0 ? "Unparented to Scene Root." : "Reparented object.");
                }
            }
        }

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
            if (ImGui::BeginDragDropTarget())
            {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("HORIZON_ASSET_PATH"))
                {
                    const std::string droppedRel(static_cast<const char*>(payload->Data),
                        payload->DataSize > 0 ? static_cast<std::size_t>(payload->DataSize - 1) : 0);
                    if (!droppedRel.empty())
                    {
                        spawnAssetIntoScene(ctx, droppedRel);
                    }
                }
                ImGui::EndDragDropTarget();
            }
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

        // Multi-object editing summary & mixed-value controls (v0.33+).
        const bool isMulti = selectedIds.size() > 1;
        bool mixedPos = false, mixedRot = false, mixedScale = false;
        bool mixedColor = false, mixedMetallic = false, mixedRoughness = false, mixedUnlit = false;
        if (isMulti)
        {
            ImGui::TextColored(kBrassBright, "%llu objects selected", static_cast<unsigned long long>(selectedIds.size()));
            bool firstVis = selected->isVisible();
            bool mixedVis = false;
            const Transform& refT = selected->getTransform();
            const Material& refM = selected->getMaterial();
            for (std::uint64_t id : selectedIds)
            {
                if (const GameObject* o = ctx.world.findObjectById(id))
                {
                    if (o->isVisible() != firstVis) mixedVis = true;
                    if (o->getTransform().position != refT.position) mixedPos = true;
                    if (o->getTransform().rotation != refT.rotation) mixedRot = true;
                    if (o->getTransform().scale != refT.scale) mixedScale = true;
                    if (o->getMaterial().color != refM.color) mixedColor = true;
                    if (std::fabs(o->getMaterial().metallic - refM.metallic) > 1e-4f) mixedMetallic = true;
                    if (std::fabs(o->getMaterial().roughness - refM.roughness) > 1e-4f) mixedRoughness = true;
                    if (o->getMaterial().unlit != refM.unlit) mixedUnlit = true;
                }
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

        // Parent readout & quick Unparent control (v0.33+).
        if (selected->getParentId() != 0)
        {
            if (const GameObject* parent = ctx.world.findObjectById(selected->getParentId()))
            {
                ImGui::TextDisabled("Parent: %s", parent->getName().c_str());
                ImGui::SameLine();
                if (ImGui::SmallButton("Unparent"))
                {
                    pushUndoSnapshot(ctx.world, "Unparent Object");
                    ctx.world.reparentObject(selected->getId(), 0);
                    markDirty("Unparented to Scene Root.");
                }
            }
        }

        // TRANSFORM (supports multi-object deltas & exact pre-edit transaction snapshots!)
        if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen))
        {
            auto& t = selected->getTransform();
            const float step = snapEnabled ? gridSnap : 0.05f;
            const float rotStep = snapEnabled ? angleSnap : 0.5f;

            const Vec3 beforePos = t.position;
            const Vec3 beforeRot = t.rotation;
            const Vec3 beforeScale = t.scale;

            if (mixedPos) ImGui::TextDisabled("Position: (mixed — drag applies delta)");
            const bool pCh = ImGui::DragFloat3("Position", &t.position.x, step);
            if (ImGui::IsItemActivated())
            {
                Vec3 cur = t.position;
                t.position = beforePos;
                history.beginTransaction(ctx.world, "Move");
                t.position = cur;
            }
            if (pCh)
            {
                if (snapEnabled)
                {
                    t.position.x = std::round(t.position.x / gridSnap) * gridSnap;
                    t.position.y = std::round(t.position.y / gridSnap) * gridSnap;
                    t.position.z = std::round(t.position.z / gridSnap) * gridSnap;
                }
                if (isMulti)
                {
                    const Vec3 delta = t.position - beforePos;
                    for (std::uint64_t id : selectedIds)
                    {
                        if (id == selected->getId()) continue;
                        if (GameObject* o = ctx.world.findObjectById(id))
                            o->getTransform().position += delta;
                    }
                }
            }
            trackTransaction(history, ctx.world, inspectorEditChanged, pCh, "Move",
                [&]() { markDirty("Transform changed."); });

            if (mixedRot) ImGui::TextDisabled("Rotation: (mixed — drag applies delta)");
            const bool rCh = ImGui::DragFloat3("Rotation", &t.rotation.x, rotStep);
            if (ImGui::IsItemActivated())
            {
                Vec3 cur = t.rotation;
                t.rotation = beforeRot;
                history.beginTransaction(ctx.world, "Rotate");
                t.rotation = cur;
            }
            if (rCh && isMulti)
            {
                const Vec3 delta = t.rotation - beforeRot;
                for (std::uint64_t id : selectedIds)
                {
                    if (id == selected->getId()) continue;
                    if (GameObject* o = ctx.world.findObjectById(id))
                        o->getTransform().rotation += delta;
                }
            }
            trackTransaction(history, ctx.world, inspectorEditChanged, rCh, "Rotate",
                [&]() { markDirty("Transform changed."); });

            if (mixedScale) ImGui::TextDisabled("Scale: (mixed — drag applies delta)");
            const bool sCh = ImGui::DragFloat3("Scale", &t.scale.x, 0.05f, 0.01f, 100.0f);
            if (ImGui::IsItemActivated())
            {
                Vec3 cur = t.scale;
                t.scale = beforeScale;
                history.beginTransaction(ctx.world, "Scale");
                t.scale = cur;
            }
            if (sCh && isMulti)
            {
                const Vec3 delta = t.scale - beforeScale;
                for (std::uint64_t id : selectedIds)
                {
                    if (id == selected->getId()) continue;
                    if (GameObject* o = ctx.world.findObjectById(id))
                    {
                        Vec3 ns = o->getTransform().scale + delta;
                        ns.x = std::max(0.01f, ns.x);
                        ns.y = std::max(0.01f, ns.y);
                        ns.z = std::max(0.01f, ns.z);
                        o->getTransform().scale = ns;
                    }
                }
            }
            trackTransaction(history, ctx.world, inspectorEditChanged, sCh, "Scale",
                [&]() { markDirty("Transform changed."); });

            if (ImGui::SmallButton("Reset Transform"))
            {
                pushUndoSnapshot(ctx.world, "Reset Transform");
                for (std::uint64_t id : selectedIds)
                {
                    if (GameObject* o = ctx.world.findObjectById(id))
                    {
                        o->getTransform().position = Vec3(0, 0, 0);
                        o->getTransform().rotation = Vec3(0, 0, 0);
                        o->getTransform().scale = Vec3(1, 1, 1);
                    }
                }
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
            if (selected->getMesh() && !selected->getMesh()->getAssetPath().empty())
            {
                ImGui::TextDisabled("Asset: %s", selected->getMesh()->getAssetPath().c_str());
            }
            if (selected->getMesh() && ImGui::SmallButton("Remove Mesh"))
            {
                pushUndoSnapshot(ctx.world, "Remove Mesh");
                selected->setMesh(nullptr);
                markDirty("Mesh removed.");
            }
        }

        if (ImGui::CollapsingHeader("PBR Material", ImGuiTreeNodeFlags_DefaultOpen))
        {
            if (mixedColor || mixedMetallic || mixedRoughness || mixedUnlit)
                ImGui::TextDisabled("Mixed material values across selection");
            auto& m = selected->getMaterial();
            const Material beforeMat = m;
            if (!m.materialAssetPath.empty())
            {
                const bool existsInCache = (ctx.assets.getMaterialAsset(m.materialAssetPath) != nullptr);
                bool existsOnDisk = existsInCache;
                if (!existsOnDisk && !ctx.assets.getProjectRoot().empty())
                {
                    std::filesystem::path matAbs;
                    std::error_code ec;
                    existsOnDisk = PathResolver::resolveInProject(ctx.assets.getProjectRoot(), m.materialAssetPath, matAbs) &&
                                   std::filesystem::exists(matAbs, ec);
                }
                if (existsOnDisk)
                {
                    ImGui::TextColored(kBrassBright, "Asset: %s", m.materialAssetPath.c_str());
                }
                else
                {
                    ImGui::TextColored(ImVec4(0.95f, 0.36f, 0.32f, 1.0f), "MISSING .hmat: %s", m.materialAssetPath.c_str());
                }
                if (ImGui::SmallButton("Edit in Material Editor"))
                {
                    openMaterialInEditor(m.materialAssetPath);
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("Detach (Make Local)"))
                {
                    pushUndoSnapshot(ctx.world, "Detach Material Asset");
                    m.materialAssetPath.clear();
                    m.materialId.clear();
                    markDirty("Material detached to local inline copy.");
                }
            }
            else
            {
                if (ImGui::SmallButton("Convert to .hmat..."))
                {
                    materialConvertSourceName = selected->getName() + "_Mat";
                    copyToBuffer(materialConvertNameBuffer, sizeof(materialConvertNameBuffer), materialConvertSourceName);
                    showMaterialConvertPopup = true;
                }
            }
            bool mc = false;
            const bool colCh = ImGui::ColorEdit3("Albedo", &m.color.x); mc |= colCh;
            const bool unlCh = ImGui::Checkbox("Unlit", &m.unlit); mc |= unlCh;
            bool metCh = false, rouCh = false;
            if (!m.unlit)
            {
                metCh = ImGui::SliderFloat("Metallic", &m.metallic, 0.0f, 1.0f); mc |= metCh;
                rouCh = ImGui::SliderFloat("Roughness", &m.roughness, 0.05f, 1.0f); mc |= rouCh;
                mc |= ImGui::SliderFloat("AO", &m.ao, 0.0f, 1.0f);
                mc |= ImGui::Checkbox("Emission Enabled", &m.emissionEnabled);
                mc |= ImGui::ColorEdit3("Emissive", &m.emissiveColor.x);
                mc |= ImGui::SliderFloat("Emissive Int", &m.emissiveIntensity, 0.0f, 10.0f);
                mc |= ImGui::SliderFloat("Alpha", &m.alpha, 0.0f, 1.0f);
                mc |= ImGui::Checkbox("Transparent", &m.transparent);
                mc |= ImGui::DragFloat2("UV Scale", &m.uvScaleX, 0.02f, 0.01f, 100.0f);
                mc |= ImGui::DragFloat2("UV Offset", &m.uvOffsetX, 0.02f, -100.0f, 100.0f);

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
                if (isMulti)
                {
                    for (std::uint64_t id : selectedIds)
                    {
                        if (id == selected->getId()) continue;
                        if (GameObject* o = ctx.world.findObjectById(id))
                        {
                            if (colCh) o->getMaterial().color = afterMat.color;
                            if (unlCh) o->getMaterial().unlit = afterMat.unlit;
                            if (metCh) o->getMaterial().metallic = afterMat.metallic;
                            if (rouCh) o->getMaterial().roughness = afterMat.roughness;
                        }
                    }
                }
                markDirty("Material changed.");
            }
            if (ImGui::SmallButton("Reset Material"))
            {
                pushUndoSnapshot(ctx.world, "Reset Material");
                for (std::uint64_t id : selectedIds)
                    if (GameObject* o = ctx.world.findObjectById(id)) o->getMaterial() = Material{};
                markDirty("Material reset.");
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
            if (l.enabled && ImGui::SmallButton("Reset Light"))
            {
                pushUndoSnapshot(ctx.world, "Reset Light");
                l = Light{};
                l.enabled = true;
                markDirty("Light reset.");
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
            if (b.enabled && ImGui::SmallButton("Reset Physics"))
            {
                pushUndoSnapshot(ctx.world, "Reset Physics");
                b = PhysicsBody{};
                b.enabled = true;
                markDirty("Physics reset.");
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
            if (a.enabled && ImGui::SmallButton("Reset Audio"))
            {
                pushUndoSnapshot(ctx.world, "Reset Audio");
                a = AudioSource{};
                a.enabled = true;
                markDirty("Audio source reset.");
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
            if (ImGui::BeginTabItem("Assets", nullptr, flags(0))) { currentBottomTab = 0; renderAssetsTab(ctx); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Console", nullptr, flags(1))) { currentBottomTab = 1; renderConsoleTab(); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Profiler", nullptr, flags(2))) { currentBottomTab = 2; renderProfilerTab(ctx); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("C# Scripting", nullptr, flags(3))) { currentBottomTab = 3; renderScriptingTab(ctx); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Build & Export", nullptr, flags(4))) { currentBottomTab = 4; renderBuildTab(ctx); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Graphics & Lighting", nullptr, flags(5))) { currentBottomTab = 5; renderGraphicsTab(ctx); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Materials", nullptr, flags(6))) { currentBottomTab = 6; renderMaterialsTab(ctx); ImGui::EndTabItem(); }
            ImGui::EndTabBar();
        }
        renderMaterialPopups(ctx);
        activeBottomTab = -1;
        ImGui::End();
    }

    void Editor::openMaterialInEditor(const std::string& relPath)
    {
        activeMaterialPath = PathResolver::normalizeSlashes(relPath);
        activeBottomTab = 6;
        currentBottomTab = 6;
        showBottomPanel = true;
        materialPreviewNeedsRender = true;
        materialEditDragging = false;
    }

    void Editor::convertObjectMaterialToHmat(EditorContext& ctx, GameObject& obj, const std::string& matName)
    {
        std::string safeName = matName;
        for (char& c : safeName)
        {
            if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '-') c = '_';
        }
        if (safeName.empty()) safeName = "Material";

        std::string relPath = "assets/materials/" + safeName + ".hmat";
        MaterialAsset ma = MaterialAsset::fromMaterial(obj.getMaterial(), safeName);
        std::string err;
        if (auto saved = ctx.assets.createMaterialAsset(relPath, ma, &err))
        {
            pushUndoSnapshot(ctx.world, "Convert Material to .hmat");
            saved->applyTo(obj.getMaterial(), saved->relativePath);
            markDirty("Converted material to " + saved->relativePath);
            if (!ctx.assets.getProjectRoot().empty())
                ctx.assets.getRegistry().save(ProjectManager::getAssetRegistryPath(ctx.project));
            assetBrowserCacheDirty = true;
            openMaterialInEditor(saved->relativePath);
            materialEditorStatus = "Created " + saved->relativePath;
            Logger::instance().info("Converted material to .hmat: " + saved->relativePath);
        }
        else
        {
            materialEditorStatus = "Convert failed: " + err;
            Logger::instance().error(materialEditorStatus);
        }
    }

    void Editor::renderMaterialPreviewIfNeeded(EditorContext& ctx)
    {
        if (currentBottomTab != 6 || !showBottomPanel) return;
        if (!materialPreviewFbo.isValid())
        {
            if (!materialPreviewFbo.createColorDepth(256, 256)) return;
        }

        Material previewMat;
        if (!activeMaterialPath.empty())
        {
            if (auto ma = ctx.assets.getMaterialAsset(activeMaterialPath))
            {
                ma->applyTo(previewMat, activeMaterialPath);
            }
            else
            {
                materialEditDraft.applyTo(previewMat, activeMaterialPath);
            }
        }
        else if (GameObject* sel = (selectedObjectId != 0) ? ctx.world.findObjectById(selectedObjectId) : nullptr)
        {
            previewMat = sel->getMaterial();
        }

        const MeshType shapes[3] = { MeshType::Sphere, MeshType::Cube, MeshType::Plane };
        const int sIdx = std::clamp(materialPreviewShape, 0, 2);
        ctx.renderer.renderMaterialPreview(
            previewMat,
            shapes[sIdx],
            materialPreviewYaw,
            materialPreviewPitch,
            materialPreviewFbo,
            &ctx.assets
        );
        materialPreviewNeedsRender = false;
    }

    void Editor::cleanupGpuResources()
    {
        materialPreviewFbo.destroy();
    }

    void Editor::renderMaterialPopups(EditorContext& ctx)
    {
        if (showMaterialNewPopup)
        {
            ImGui::OpenPopup("Create Material (.hmat)");
            showMaterialNewPopup = false;
        }
        if (ImGui::BeginPopupModal("Create Material (.hmat)", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::InputText("Name", materialNewNameBuffer, sizeof(materialNewNameBuffer));
            if (ImGui::Button("Create", ImVec2(100, 0)))
            {
                std::string safe = materialNewNameBuffer;
                for (char& c : safe)
                {
                    if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '-') c = '_';
                }
                if (safe.empty()) safe = "NewMaterial";
                const std::string relPath = "assets/materials/" + safe + ".hmat";
                MaterialAsset ma;
                ma.name = safe;
                ma.id = AssetRegistry::generateGuid("hmat:" + relPath);
                std::string err;
                if (auto created = ctx.assets.createMaterialAsset(relPath, ma, &err))
                {
                    if (!ctx.assets.getProjectRoot().empty())
                        ctx.assets.getRegistry().save(ProjectManager::getAssetRegistryPath(ctx.project));
                    assetBrowserCacheDirty = true;
                    openMaterialInEditor(created->relativePath);
                    materialEditorStatus = "Created " + created->relativePath;
                    ImGui::CloseCurrentPopup();
                }
                else
                {
                    materialEditorStatus = "Create failed: " + err;
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(100, 0))) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }

        if (showMaterialRenamePopup)
        {
            ImGui::OpenPopup("Rename Material (.hmat)");
            showMaterialRenamePopup = false;
        }
        if (ImGui::BeginPopupModal("Rename Material (.hmat)", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::InputText("New Name", materialRenameBuffer, sizeof(materialRenameBuffer));
            if (ImGui::Button("Rename", ImVec2(100, 0)) && !activeMaterialPath.empty())
            {
                std::string safe = materialRenameBuffer;
                for (char& c : safe)
                {
                    if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '-') c = '_';
                }
                if (!safe.empty())
                {
                    const std::filesystem::path oldP(activeMaterialPath);
                    const std::string newRel = PathResolver::normalizeSlashes((oldP.parent_path() / (safe + ".hmat")).string());
                    std::string err;
                    if (ctx.assets.renameOrMoveAsset(activeMaterialPath, newRel, &err))
                    {
                        // Update scene references & cached asset name.
                        for (const auto& obj : ctx.world.getObjects())
                        {
                            if (obj && PathResolver::normalizeSlashes(obj->getMaterial().materialAssetPath) == activeMaterialPath)
                            {
                                obj->getMaterial().materialAssetPath = newRel;
                            }
                        }
                        if (auto ma = ctx.assets.getMaterialAsset(newRel))
                        {
                            ma->name = safe;
                            ctx.assets.saveMaterialAsset(newRel, *ma, &err);
                        }
                        activeMaterialPath = newRel;
                        assetBrowserCacheDirty = true;
                        markDirty("Renamed material to " + newRel);
                        if (!ctx.assets.getProjectRoot().empty())
                            ctx.assets.getRegistry().save(ProjectManager::getAssetRegistryPath(ctx.project));
                        materialEditorStatus = "Renamed to " + newRel;
                        ImGui::CloseCurrentPopup();
                    }
                    else
                    {
                        materialEditorStatus = "Rename failed: " + err;
                    }
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(100, 0))) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }

        if (showMaterialDeleteConfirm)
        {
            ImGui::OpenPopup("Delete Material?");
            showMaterialDeleteConfirm = false;
        }
        if (ImGui::BeginPopupModal("Delete Material?", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::Text("Delete '%s' from disk?", activeMaterialPath.c_str());
            ImGui::TextDisabled("Objects referencing it will keep their inline fallback values.");
            if (ImGui::Button("Delete", ImVec2(100, 0)) && !activeMaterialPath.empty())
            {
                std::string err;
                if (ctx.assets.deleteAsset(activeMaterialPath, &err))
                {
                    if (!ctx.assets.getProjectRoot().empty())
                        ctx.assets.getRegistry().save(ProjectManager::getAssetRegistryPath(ctx.project));
                    materialEditorStatus = "Deleted " + activeMaterialPath;
                    activeMaterialPath.clear();
                    assetBrowserCacheDirty = true;
                    ImGui::CloseCurrentPopup();
                }
                else
                {
                    materialEditorStatus = "Delete failed: " + err;
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(100, 0))) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }

        if (showMaterialConvertPopup)
        {
            ImGui::OpenPopup("Convert to .hmat");
            showMaterialConvertPopup = false;
        }
        if (ImGui::BeginPopupModal("Convert to .hmat", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::InputText("Material Name", materialConvertNameBuffer, sizeof(materialConvertNameBuffer));
            ImGui::TextDisabled("Creates assets/materials/<Name>.hmat and links only this object.");
            if (ImGui::Button("Create & Link", ImVec2(120, 0)))
            {
                if (GameObject* sel = (selectedObjectId != 0) ? ctx.world.findObjectById(selectedObjectId) : nullptr)
                {
                    convertObjectMaterialToHmat(ctx, *sel, materialConvertNameBuffer);
                }
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(100, 0))) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
    }

    void Editor::renderMaterialsTab(EditorContext& ctx)
    {
        const float totalW = ImGui::GetContentRegionAvail().x;
        const float listW = std::clamp(totalW * 0.22f, 165.0f, 250.0f);
        const float previewW = std::clamp(totalW * 0.24f, 175.0f, 250.0f);
        const float propsW = std::max(220.0f, totalW - listW - previewW - 18.0f);

        // Ensure valid selection if materials exist.
        const auto matPaths = ctx.assets.listMaterialPaths();
        if (activeMaterialPath.empty() && !matPaths.empty())
        {
            activeMaterialPath = matPaths.front();
        }
        std::shared_ptr<MaterialAsset> activeMat = activeMaterialPath.empty()
            ? nullptr
            : ctx.assets.getMaterialAsset(activeMaterialPath);
        if (!activeMat && !activeMaterialPath.empty())
        {
            std::string loadErr;
            activeMat = ctx.assets.loadMaterialAsset(activeMaterialPath, &loadErr);
        }

        // 1) Left column: .hmat browser & actions
        ImGui::BeginChild("##MatListPane", ImVec2(listW, 0.0f), true);
        if (ImGui::SmallButton("New"))
        {
            copyToBuffer(materialNewNameBuffer, sizeof(materialNewNameBuffer), "NewMaterial");
            showMaterialNewPopup = true;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Dup") && activeMat)
        {
            std::string base = std::filesystem::path(activeMaterialPath).stem().string() + "_Copy";
            std::string dest = "assets/materials/" + base + ".hmat";
            int n = 1;
            while (ctx.assets.getMaterialAsset(dest) != nullptr)
            {
                dest = "assets/materials/" + base + std::to_string(++n) + ".hmat";
            }
            std::string err;
            if (auto dup = ctx.assets.duplicateMaterialAsset(activeMaterialPath, dest, &err))
            {
                if (!ctx.assets.getProjectRoot().empty())
                    ctx.assets.getRegistry().save(ProjectManager::getAssetRegistryPath(ctx.project));
                assetBrowserCacheDirty = true;
                activeMaterialPath = dup->relativePath;
                materialEditorStatus = "Duplicated -> " + dup->relativePath;
            }
            else
            {
                materialEditorStatus = "Duplicate failed: " + err;
            }
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Ren") && activeMat)
        {
            copyToBuffer(materialRenameBuffer, sizeof(materialRenameBuffer), activeMat->name);
            showMaterialRenamePopup = true;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Del") && activeMat)
        {
            showMaterialDeleteConfirm = true;
        }
        if (selectedObjectId != 0 && ImGui::SmallButton("Convert Selected -> .hmat"))
        {
            if (GameObject* sel = ctx.world.findObjectById(selectedObjectId))
            {
                materialConvertSourceName = sel->getName() + "_Mat";
                copyToBuffer(materialConvertNameBuffer, sizeof(materialConvertNameBuffer), materialConvertSourceName);
                showMaterialConvertPopup = true;
            }
        }
        ImGui::Separator();
        if (matPaths.empty())
        {
            ImGui::TextDisabled("No .hmat assets yet.");
            ImGui::TextDisabled("Click 'New' or convert an");
            ImGui::TextDisabled("object's material.");
        }
        else
        {
            for (const auto& mp : matPaths)
            {
                const bool isSel = (mp == activeMaterialPath);
                const std::string label = std::filesystem::path(mp).filename().string() + "##" + mp;
                if (ImGui::Selectable(label.c_str(), isSel))
                {
                    activeMaterialPath = mp;
                    materialPreviewNeedsRender = true;
                    materialEditDragging = false;
                }
            }
        }
        ImGui::EndChild();

        ImGui::SameLine();

        // 2) Center column: Real OpenGL 3.3 FBO Live Material Preview
        ImGui::BeginChild("##MatPreviewPane", ImVec2(previewW, 0.0f), true);
        if (ImGui::RadioButton("Sphere", materialPreviewShape == 0)) { materialPreviewShape = 0; materialPreviewNeedsRender = true; }
        ImGui::SameLine();
        if (ImGui::RadioButton("Cube", materialPreviewShape == 1)) { materialPreviewShape = 1; materialPreviewNeedsRender = true; }
        ImGui::SameLine();
        if (ImGui::RadioButton("Plane", materialPreviewShape == 2)) { materialPreviewShape = 2; materialPreviewNeedsRender = true; }

        const float imgSide = std::min(previewW - 18.0f, std::max(84.0f, ImGui::GetContentRegionAvail().y - 52.0f));
        if (materialPreviewFbo.isValid() && materialPreviewFbo.getColorTexture() != 0)
        {
            const ImVec2 p0 = ImGui::GetCursorScreenPos();
            ImGui::Image(
                static_cast<ImTextureID>(static_cast<std::uintptr_t>(materialPreviewFbo.getColorTexture())),
                ImVec2(imgSide, imgSide),
                ImVec2(0.0f, 1.0f),
                ImVec2(1.0f, 0.0f)
            );
            ImGui::SetCursorScreenPos(p0);
            ImGui::InvisibleButton("##MatPrevOrbit", ImVec2(imgSide, imgSide));
            if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
            {
                materialPreviewYaw += ImGui::GetIO().MouseDelta.x * 0.6f;
                materialPreviewPitch = std::clamp(materialPreviewPitch - ImGui::GetIO().MouseDelta.y * 0.5f, -70.0f, 70.0f);
                materialPreviewNeedsRender = true;
            }
        }
        else
        {
            ImGui::TextDisabled("Preview FBO initializing...");
        }

        if (activeMat)
        {
            std::size_t refCount = 0;
            for (const auto& obj : ctx.world.getObjects())
            {
                if (obj && PathResolver::normalizeSlashes(obj->getMaterial().materialAssetPath) == activeMaterialPath)
                    ++refCount;
            }
            ImGui::TextDisabled("Shared refs: %llu object(s)", static_cast<unsigned long long>(refCount));
            if (ImGui::SmallButton("Apply to Selected") && !selectedIds.empty())
            {
                pushUndoSnapshot(ctx.world, "Apply Material Asset");
                for (std::uint64_t id : selectedIds)
                {
                    if (GameObject* sel = ctx.world.findObjectById(id))
                        activeMat->applyTo(sel->getMaterial(), activeMaterialPath);
                }
                markDirty("Applied " + activeMat->name + " to selection.");
            }
        }
        ImGui::EndChild();

        ImGui::SameLine();

        // 3) Right column: Full PBR Surface / Emission / Texture Slot Editor
        ImGui::BeginChild("##MatPropsPane", ImVec2(propsW, 0.0f), true);
        if (!activeMat)
        {
            ImGui::TextDisabled("Select or create a .hmat material asset to edit.");
            if (!materialEditorStatus.empty())
                ImGui::TextColored(kBrassBright, "%s", materialEditorStatus.c_str());
            ImGui::EndChild();
            return;
        }

        // Sync draft copy for live editing + undo transaction tracking.
        MaterialAsset edited = *activeMat;
        bool changed = false;
        bool anyItemActive = false;
        bool anyDeactivated = false;

        ImGui::TextColored(kBrassBright, "%s", activeMat->name.c_str());
        ImGui::SameLine();
        ImGui::TextDisabled("(%s)", activeMaterialPath.c_str());
        ImGui::SameLine();
        if (ImGui::SmallButton("Save .hmat"))
        {
            std::string err;
            if (ctx.assets.saveMaterialAsset(activeMaterialPath, *activeMat, &err))
                materialEditorStatus = "Saved " + activeMaterialPath;
            else
                materialEditorStatus = "Save failed: " + err;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Reset"))
        {
            MaterialUndoPatch patch;
            patch.relativePath = activeMaterialPath;
            patch.beforeFileContents = serializeMatToText(*activeMat, ctx.assets.getProjectRoot());
            edited.resetToDefaults();
            patch.afterFileContents = serializeMatToText(edited, ctx.assets.getProjectRoot());
            history.pushMaterialSnapshot(ctx.world, "Reset Material Asset", patch);
            std::string err;
            ctx.assets.saveMaterialAsset(activeMaterialPath, edited, &err);
            ctx.assets.applyMaterialToWorld(activeMaterialPath, ctx.world);
            markDirty("Reset material " + edited.name);
            materialEditorStatus = "Reset to defaults (saved).";
            materialPreviewNeedsRender = true;
        }
        if (!materialEditorStatus.empty())
        {
            ImGui::TextDisabled("%s", materialEditorStatus.c_str());
        }
        ImGui::Separator();

        auto track = [&]() {
            anyItemActive |= ImGui::IsItemActive();
            anyDeactivated |= ImGui::IsItemDeactivatedAfterEdit();
        };

        if (ImGui::Columns(2, "##MatPropCols", false); true)
        {
            ImGui::TextColored(kBrassBright, "Surface");
            changed |= ImGui::ColorEdit3("Base Color", &edited.baseColor.x); track();
            changed |= ImGui::SliderFloat("Metallic", &edited.metallic, 0.0f, 1.0f); track();
            changed |= ImGui::SliderFloat("Roughness", &edited.roughness, 0.05f, 1.0f); track();
            changed |= ImGui::SliderFloat("AO", &edited.ao, 0.0f, 1.0f); track();
            changed |= ImGui::SliderFloat("Alpha", &edited.alpha, 0.0f, 1.0f); track();
            changed |= ImGui::Checkbox("Transparent", &edited.transparent); track();
            ImGui::SameLine();
            changed |= ImGui::Checkbox("Unlit", &edited.unlit); track();
            changed |= ImGui::DragFloat2("UV Scale", &edited.uvScaleX, 0.02f, 0.01f, 100.0f); track();
            changed |= ImGui::DragFloat2("UV Offset", &edited.uvOffsetX, 0.02f, -100.0f, 100.0f); track();

            ImGui::Spacing();
            ImGui::TextColored(kBrassBright, "Emission");
            changed |= ImGui::Checkbox("Enable Emission", &edited.emissionEnabled); track();
            changed |= ImGui::ColorEdit3("Emit Color", &edited.emissionColor.x); track();
            changed |= ImGui::SliderFloat("Emit Intensity", &edited.emissionIntensity, 0.0f, 10.0f); track();

            ImGui::NextColumn();

            ImGui::TextColored(kBrassBright, "Texture Slots");
            const auto texNames = ctx.assets.listTextureNames();
            auto texSlot = [&](const char* label, std::string& slot) {
                ImGui::PushID(label);
                const unsigned int tid = slot.empty() ? 0 : ctx.renderer.getPreviewTextureId(slot, &ctx.assets);
                if (tid != 0)
                {
                    ImGui::Image(static_cast<ImTextureID>(static_cast<std::uintptr_t>(tid)), ImVec2(24, 24));
                    ImGui::SameLine();
                }
                else if (!slot.empty())
                {
                    ImGui::TextColored(ImVec4(0.95f, 0.36f, 0.32f, 1.0f), "[!]");
                    ImGui::SameLine();
                }
                ImGui::SetNextItemWidth(std::max(100.0f, ImGui::GetContentRegionAvail().x - 42.0f));
                const char* prev = slot.empty() ? "(none)" : slot.c_str();
                if (ImGui::BeginCombo(label, prev))
                {
                    if (ImGui::Selectable("(none)", slot.empty())) { slot.clear(); changed = true; anyDeactivated = true; }
                    for (const auto& tn : texNames)
                    {
                        if (ImGui::Selectable(tn.c_str(), slot == tn))
                        {
                            slot = tn;
                            changed = true;
                            anyDeactivated = true;
                        }
                    }
                    ImGui::EndCombo();
                }
                if (!slot.empty())
                {
                    ImGui::SameLine();
                    if (ImGui::SmallButton("X")) { slot.clear(); changed = true; anyDeactivated = true; }
                    if (tid == 0)
                    {
                        ImGui::TextColored(ImVec4(0.95f, 0.36f, 0.32f, 1.0f), "  Missing: %s", slot.c_str());
                    }
                }
                ImGui::PopID();
            };
            texSlot("Albedo", edited.albedoMap);
            texSlot("Normal", edited.normalMap);
            texSlot("Metallic", edited.metallicMap);
            texSlot("Roughness", edited.roughnessMap);

            ImGui::Columns(1);
        }

        if (changed)
        {
            if (!materialEditDragging)
            {
                materialDragBefore = *activeMat;
                MaterialUndoPatch patch;
                patch.relativePath = activeMaterialPath;
                patch.beforeFileContents = serializeMatToText(*activeMat, ctx.assets.getProjectRoot());
                history.pushMaterialSnapshot(ctx.world, "Edit Material Asset", patch);
                materialEditDragging = true;
            }
            edited.sanitize();
            *activeMat = edited;
            ctx.assets.applyMaterialToWorld(activeMaterialPath, ctx.world);
            markDirty("Edited material: " + edited.name);
            materialPreviewNeedsRender = true;
        }

        if (anyDeactivated || (!anyItemActive && materialEditDragging))
        {
            if (materialEditDragging)
            {
                history.updateLastMaterialPatchAfter(serializeMatToText(*activeMat, ctx.assets.getProjectRoot()));
                std::string err;
                if (ctx.assets.saveMaterialAsset(activeMaterialPath, *activeMat, &err))
                    materialEditorStatus = "Saved " + activeMaterialPath;
                else
                    materialEditorStatus = "Auto-save failed: " + err;
                materialEditDragging = false;
            }
        }
        materialEditDraft = *activeMat;
        ImGui::EndChild();
    }

    void Editor::renderAssetBrowserPreview(EditorContext& ctx, const AssetRecord* rec)
    {
        if (!rec)
        {
            ImGui::TextDisabled("Select an asset to inspect");
            ImGui::TextDisabled("or drag it into the");
            ImGui::TextDisabled("Scene Viewport.");
            return;
        }

        const std::filesystem::path relP(rec->relativePath);
        ImGui::TextColored(kBrassBright, "%s", relP.filename().string().c_str());
        ImGui::TextDisabled("Type: %s | %.1f KB",
            assetTypeToString(rec->type).c_str(),
            static_cast<double>(rec->fileSize) / 1024.0);
        if (rec->missing)
        {
            ImGui::TextColored(ImVec4(0.95f, 0.36f, 0.32f, 1.0f), "MISSING ON DISK");
        }
        else if (cachedSelectedModified)
        {
            ImGui::TextColored(kBrassBright, "MODIFIED ON DISK");
        }

        if (!cachedSelectedMissingDeps.empty())
        {
            ImGui::TextColored(ImVec4(0.95f, 0.55f, 0.28f, 1.0f), "Missing deps (%llu):",
                static_cast<unsigned long long>(cachedSelectedMissingDeps.size()));
            for (const auto& d : cachedSelectedMissingDeps) ImGui::BulletText("%s", d.c_str());
        }

        // Type-specific live preview.
        if (rec->type == AssetType::Texture)
        {
            auto texData = ctx.assets.getTexture(rec->relativePath);
            if (!texData) texData = ctx.assets.getTexture(rec->guid);
            const unsigned int glId = texData ? ctx.renderer.getPreviewTextureId(rec->relativePath, &ctx.assets) : 0;
            if (glId != 0 && texData)
            {
                const float side = std::min(ImGui::GetContentRegionAvail().x - 4.0f, 88.0f);
                ImGui::Image(static_cast<ImTextureID>(static_cast<std::uintptr_t>(glId)),
                    ImVec2(side, side));
                ImGui::TextDisabled("%dx%d | %dch | gen %llu",
                    texData->width, texData->height, texData->channels,
                    static_cast<unsigned long long>(texData->generation));
            }
            if (ImGui::SmallButton("Apply to Selected"))
            {
                spawnAssetIntoScene(ctx, rec->relativePath);
            }
        }
        else if (rec->type == AssetType::Model)
        {
            auto mesh = ctx.assets.getMesh("obj:" + rec->relativePath);
            if (!mesh) mesh = ctx.assets.getMesh(rec->guid);
            if (mesh && mesh->getTriangleCount() > 0)
            {
                const ImVec2 boxSize(std::max(100.0f, ImGui::GetContentRegionAvail().x - 4.0f), 84.0f);
                const ImVec2 p0 = ImGui::GetCursorScreenPos();
                ImGui::InvisibleButton("##ModelPreviewCanvas", boxSize);
                if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
                {
                    modelPreviewYaw += ImGui::GetIO().MouseDelta.x * 0.015f;
                    modelPreviewPitch = std::clamp(modelPreviewPitch + ImGui::GetIO().MouseDelta.y * 0.015f, -1.35f, 1.35f);
                }
                if (ImGui::IsItemHovered() && std::fabs(ImGui::GetIO().MouseWheel) > 0.01f)
                {
                    modelPreviewZoom = std::clamp(modelPreviewZoom + ImGui::GetIO().MouseWheel * 0.12f, 0.4f, 3.0f);
                }

                ImDrawList* dl = ImGui::GetWindowDrawList();
                const ImVec2 p1(p0.x + boxSize.x, p0.y + boxSize.y);
                dl->AddRectFilled(p0, p1, IM_COL32(22, 23, 26, 255), 3.0f);
                dl->AddRect(p0, p1, IM_COL32(72, 74, 82, 255), 3.0f);

                const AABB& b = mesh->getLocalBounds();
                const Vec3 center = b.center();
                const Vec3 he = b.halfExtents();
                const float radius = std::max(0.1f, std::sqrt(he.x * he.x + he.y * he.y + he.z * he.z));
                const float cy = std::cos(modelPreviewYaw), sy = std::sin(modelPreviewYaw);
                const float cp = std::cos(modelPreviewPitch), sp = std::sin(modelPreviewPitch);
                const float scale = (std::min(boxSize.x, boxSize.y) * 0.42f * modelPreviewZoom) / radius;
                const float midX = (p0.x + p1.x) * 0.5f;
                const float midY = (p0.y + p1.y) * 0.5f;

                auto proj = [&](float vx, float vy, float vz) -> ImVec2 {
                    const float x = vx - center.x, y = vy - center.y, z = vz - center.z;
                    const float rx = x * cy - z * sy;
                    const float rz = x * sy + z * cy;
                    const float ry = y * cp - rz * sp;
                    const float rz2 = y * sp + rz * cp;
                    const float persp = 3.2f / std::max(0.8f, 3.2f + rz2 / radius);
                    return ImVec2(midX + rx * scale * persp, midY - ry * scale * persp);
                };

                dl->PushClipRect(p0, p1, true);
                const auto& verts = mesh->getVertexData();
                const std::size_t triCount = verts.size() / 3;
                const std::size_t stride = std::max<std::size_t>(1, triCount / 220);
                const ImU32 wireCol = IM_COL32(197, 155, 78, 210);
                for (std::size_t t = 0; t < triCount; t += stride)
                {
                    const Vertex& v0 = verts[t * 3 + 0];
                    const Vertex& v1 = verts[t * 3 + 1];
                    const Vertex& v2 = verts[t * 3 + 2];
                    const ImVec2 a = proj(v0.px, v0.py, v0.pz);
                    const ImVec2 b2 = proj(v1.px, v1.py, v1.pz);
                    const ImVec2 c = proj(v2.px, v2.py, v2.pz);
                    dl->AddLine(a, b2, wireCol, 1.0f);
                    dl->AddLine(b2, c, wireCol, 1.0f);
                    dl->AddLine(c, a, wireCol, 1.0f);
                }
                dl->PopClipRect();

                ImGui::TextDisabled("%llu verts | %llu tris",
                    static_cast<unsigned long long>(mesh->getVertexCount()),
                    static_cast<unsigned long long>(mesh->getTriangleCount()));
                if (ImGui::SmallButton("Reset View"))
                {
                    modelPreviewYaw = 0.65f;
                    modelPreviewPitch = 0.35f;
                    modelPreviewZoom = 1.0f;
                }
                ImGui::SameLine();
            }
            if (ImGui::SmallButton("Spawn"))
            {
                spawnAssetIntoScene(ctx, rec->relativePath);
            }
        }
        else if (rec->type == AssetType::Audio)
        {
            if (ImGui::SmallButton("Play Preview")) spawnAssetIntoScene(ctx, rec->relativePath);
        }
        else if (rec->type == AssetType::Scene)
        {
            if (ImGui::SmallButton("Open Scene")) spawnAssetIntoScene(ctx, rec->relativePath);
        }
        else if (rec->type == AssetType::Prefab)
        {
            if (ImGui::SmallButton("Spawn Prefab")) spawnAssetIntoScene(ctx, rec->relativePath);
        }
        else if (rec->type == AssetType::Material)
        {
            if (ImGui::SmallButton("Open in Material Editor"))
            {
                openMaterialInEditor(rec->relativePath);
            }
            if (!selectedIds.empty())
            {
                ImGui::SameLine();
                if (ImGui::SmallButton("Apply to Selected"))
                {
                    spawnAssetIntoScene(ctx, rec->relativePath);
                }
            }
        }
        else if (rec->type == AssetType::Script && toLowerCopy(relP.extension().string()) == ".dll")
        {
            if (ImGui::SmallButton("Load Assembly")) spawnAssetIntoScene(ctx, rec->relativePath);
        }

        ImGui::Separator();
        ImGui::TextDisabled("Path: %s", rec->relativePath.c_str());
        ImGui::TextDisabled("GUID: %.12s...", rec->guid.c_str());
        if (!rec->dependencies.empty())
        {
            ImGui::TextDisabled("Deps: %llu", static_cast<unsigned long long>(rec->dependencies.size()));
        }

        if (ImGui::SmallButton("Reimport"))
        {
            std::string err;
            if (ctx.assets.reimportAsset(rec->guid, &err))
                assetBrowserMessage = "Reimported " + relP.filename().string();
            else
                assetBrowserMessage = "Reimport failed: " + err;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Rename"))
        {
            assetPendingActionPath = rec->relativePath;
            copyToBuffer(assetRenameBuffer, sizeof(assetRenameBuffer), relP.filename().string());
            showAssetRenamePopup = true;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Delete"))
        {
            assetPendingActionPath = rec->relativePath;
            showAssetDeleteConfirm = true;
        }
    }

    void Editor::renderAssetPopups(EditorContext& ctx)
    {
        if (showAssetRenamePopup) { ImGui::OpenPopup("Rename Asset"); showAssetRenamePopup = false; }
        if (ImGui::BeginPopupModal("Rename Asset", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::TextDisabled("Renaming preserves the asset GUID.");
            ImGui::InputText("New Name", assetRenameBuffer, sizeof(assetRenameBuffer));
            if (ImGui::Button("Apply") && std::strlen(assetRenameBuffer) > 0)
            {
                const std::filesystem::path oldP(assetPendingActionPath);
                const std::filesystem::path newP = oldP.parent_path() / assetRenameBuffer;
                const std::string newRel = PathResolver::normalizeSlashes(newP);
                std::string err;
                if (ctx.assets.renameOrMoveAsset(assetPendingActionPath, newRel, &err))
                {
                    assetBrowserSelectedPath = newRel;
                    assetBrowserMessage = "Renamed to " + newRel + " (GUID preserved).";
                    if (!ctx.project.projectRoot.empty())
                        ctx.assets.getRegistry().save(ctx.project.projectRoot / "asset_registry.hreg");
                    ImGui::CloseCurrentPopup();
                }
                else
                {
                    assetBrowserMessage = "Rename failed: " + err;
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }

        if (showAssetDeleteConfirm) { ImGui::OpenPopup("Confirm Asset Delete"); showAssetDeleteConfirm = false; }
        if (ImGui::BeginPopupModal("Confirm Asset Delete", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::Text("Delete this asset from disk?");
            ImGui::TextColored(kBrassBright, "%s", assetPendingActionPath.c_str());
            if (ImGui::Button("Delete"))
            {
                std::string err;
                if (ctx.assets.deleteAsset(assetPendingActionPath, &err))
                {
                    if (assetBrowserSelectedPath == assetPendingActionPath) assetBrowserSelectedPath.clear();
                    assetBrowserMessage = "Deleted " + assetPendingActionPath;
                    if (!ctx.project.projectRoot.empty())
                        ctx.assets.getRegistry().save(ctx.project.projectRoot / "asset_registry.hreg");
                }
                else
                {
                    assetBrowserMessage = "Delete failed: " + err;
                }
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
    }

    void Editor::rebuildAssetBrowserCache(EditorContext& ctx)
    {
        cachedFolders.clear();
        cachedItems.clear();
        cachedMissingCount = 0;
        cachedDupGroupCount = 0;
        cachedSelectedModified = false;
        cachedSelectedMissingDeps.clear();

        const std::string baseFolder = ctx.project.assetsDir.empty() ? "assets" : PathResolver::normalizeSlashes(ctx.project.assetsDir);
        cachedFolders.insert(baseFolder);
        const auto root = ctx.assets.getProjectRoot();
        std::error_code ec;
        if (!root.empty() && std::filesystem::is_directory(root / baseFolder, ec))
        {
            for (const auto& entry : std::filesystem::recursive_directory_iterator(root / baseFolder, ec))
            {
                if (ec) break;
                if (entry.is_directory(ec))
                {
                    cachedFolders.insert(PathResolver::makeRelativeNormalized(root, entry.path()));
                }
            }
        }

        const auto dupGroups = ctx.assets.getRegistry().findDuplicatesByHash();
        cachedDupGroupCount = dupGroups.size();
        std::unordered_set<std::string> dupPaths;
        for (const auto& g : dupGroups)
            for (const auto& r : g) dupPaths.insert(r.relativePath);

        const auto allRecs = ctx.assets.getRegistry().getAllRecords();
        const std::string searchLower = toLowerCopy(assetBrowserSearch);
        for (const auto& rec : allRecs)
        {
            if (rec.missing) ++cachedMissingCount;
            const std::filesystem::path rp(rec.relativePath);
            if (rp.has_parent_path()) cachedFolders.insert(PathResolver::normalizeSlashes(rp.parent_path()));

            if (!assetBrowserCurrentFolder.empty() && rec.relativePath.rfind(assetBrowserCurrentFolder, 0) != 0)
                continue;
            if (!searchLower.empty() && toLowerCopy(rec.relativePath).find(searchLower) == std::string::npos)
                continue;
            if (assetBrowserTypeFilter == 1 && rec.type != AssetType::Model) continue;
            if (assetBrowserTypeFilter == 2 && rec.type != AssetType::Texture) continue;
            if (assetBrowserTypeFilter == 3 && rec.type != AssetType::Audio) continue;
            if (assetBrowserTypeFilter == 4 && rec.type != AssetType::Scene) continue;
            if (assetBrowserTypeFilter == 5 && rec.type != AssetType::Prefab) continue;
            if (assetBrowserTypeFilter == 6 && rec.type != AssetType::Script) continue;
            if (assetBrowserTypeFilter == 7 && rec.type != AssetType::Material) continue;

            CachedAssetItem ci;
            ci.record = rec;
            ci.filename = rp.filename().string();
            ci.shortName = ci.filename.size() > 12 ? (ci.filename.substr(0, 10) + "..") : ci.filename;
            ci.isDuplicate = dupPaths.count(rec.relativePath) > 0;
            cachedItems.push_back(std::move(ci));
        }

        std::sort(cachedItems.begin(), cachedItems.end(), [&](const CachedAssetItem& a, const CachedAssetItem& b) {
            if (assetBrowserSortMode == 1)
            {
                if (a.record.type != b.record.type) return static_cast<int>(a.record.type) < static_cast<int>(b.record.type);
            }
            else if (assetBrowserSortMode == 2)
            {
                if (a.record.fileSize != b.record.fileSize) return a.record.fileSize > b.record.fileSize;
            }
            return a.record.relativePath < b.record.relativePath;
        });

        if (!assetBrowserSelectedPath.empty() && !root.empty())
        {
            if (const AssetRecord* sel = ctx.assets.getRegistry().findByRelativePath(assetBrowserSelectedPath))
            {
                if (!sel->missing)
                {
                    cachedSelectedModified = ctx.assets.getRegistry().hasChangedOnDisk(root, *sel);
                }
                cachedSelectedMissingDeps = ctx.assets.getRegistry().validateDependencies(root, *sel);
            }
        }

        cachedProjectRoot = root;
        cachedRegistryCount = ctx.assets.getRegistry().size();
        cachedFilterFolder = assetBrowserCurrentFolder;
        cachedFilterType = assetBrowserTypeFilter;
        cachedSortMode = assetBrowserSortMode;
        cachedSearchStr = assetBrowserSearch;
        cachedSelectedPath = assetBrowserSelectedPath;
        assetBrowserCacheDirty = false;
    }

    void Editor::renderAssetsTab(EditorContext& ctx)
    {
        // Top toolbar: Folder breadcrumb, Rescan, Grid/List, Sort, Filter, Search, Import toggle.
        if (ImGui::SmallButton("Rescan"))
        {
            if (!ctx.assets.getProjectRoot().empty())
            {
                const auto rep = ctx.assets.importProjectAssets(ctx.project.assetsDir.empty() ? "assets" : ctx.project.assetsDir);
                assetBrowserMessage = "Scanned " + std::to_string(rep.discovered) + " asset(s) (+" +
                    std::to_string(rep.added) + " new, " + std::to_string(rep.missing) + " missing).";
                assetBrowserCacheDirty = true;
            }
            else
            {
                assetBrowserMessage = "Open or create a project to scan project assets.";
            }
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Reimport Changed"))
        {
            const std::size_t n = ctx.assets.reimportAllChanged();
            assetBrowserMessage = "Reimported " + std::to_string(n) + " changed asset(s).";
            assetBrowserCacheDirty = true;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton(showAssetImportPanel ? "Hide Import" : "Import File..."))
            showAssetImportPanel = !showAssetImportPanel;
        ImGui::SameLine();
        if (ImGui::SmallButton(assetBrowserGridView ? "View: Grid" : "View: List"))
        {
            assetBrowserGridView = !assetBrowserGridView;
            saveWorkspaceLayout();
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(118.0f);
        const char* sorts[] = { "Sort: Name", "Sort: Type", "Sort: Size" };
        if (ImGui::Combo("##ABSort", &assetBrowserSortMode, sorts, 3))
        {
            assetBrowserCacheDirty = true;
            saveWorkspaceLayout();
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(96.0f);
        const char* filters[] = { "All", "Models", "Textures", "Audio", "Scenes", "Prefabs", "Scripts", "Materials" };
        if (ImGui::Combo("##ABFilter", &assetBrowserTypeFilter, filters, 8))
            assetBrowserCacheDirty = true;
        ImGui::SameLine();
        ImGui::SetNextItemWidth(150.0f);
        if (ImGui::InputTextWithHint("##ABSearch", "Search assets...", assetBrowserSearch, sizeof(assetBrowserSearch)))
            assetBrowserCacheDirty = true;

        if (!assetBrowserMessage.empty())
        {
            ImGui::SameLine();
            ImGui::TextColored(kSilverCol, " | %s", assetBrowserMessage.c_str());
        }

        if (showAssetImportPanel)
        {
            ImGui::InputTextWithHint("##ObjImp", "Model path (.obj, .gltf, .glb)...", objPathBuffer, sizeof(objPathBuffer));
            ImGui::SameLine();
            if (ImGui::SmallButton("Import Model")) { spawnAssetIntoScene(ctx, objPathBuffer); assetBrowserCacheDirty = true; }
            ImGui::SameLine();
            ImGui::SetNextItemWidth(220.0f);
            ImGui::InputTextWithHint("##TexImp", "Texture (.png, .jpg, .bmp, .tga, .ppm)...", texPathBuffer, sizeof(texPathBuffer));
            ImGui::SameLine();
            if (ImGui::SmallButton("Import Tex")) { spawnAssetIntoScene(ctx, texPathBuffer); assetBrowserCacheDirty = true; }
        }

        // Rebuild cache strictly on change — zero per-frame recursive disk scans or full-registry hashing!
        if (assetBrowserCacheDirty ||
            cachedProjectRoot != ctx.assets.getProjectRoot() ||
            cachedRegistryCount != ctx.assets.getRegistry().size() ||
            cachedFilterFolder != assetBrowserCurrentFolder ||
            cachedFilterType != assetBrowserTypeFilter ||
            cachedSortMode != assetBrowserSortMode ||
            cachedSearchStr != assetBrowserSearch ||
            cachedSelectedPath != assetBrowserSelectedPath)
        {
            rebuildAssetBrowserCache(ctx);
        }

        if (cachedMissingCount > 0 || cachedDupGroupCount > 0)
        {
            ImGui::TextColored(
                cachedMissingCount > 0 ? ImVec4(0.95f, 0.38f, 0.30f, 1.0f) : kBrassBright,
                "Missing: %llu | Duplicate content groups: %llu",
                static_cast<unsigned long long>(cachedMissingCount),
                static_cast<unsigned long long>(cachedDupGroupCount)
            );
        }

        ImGui::Separator();

        const std::string baseFolder = ctx.project.assetsDir.empty() ? "assets" : PathResolver::normalizeSlashes(ctx.project.assetsDir);
        const auto root = ctx.assets.getProjectRoot();
        const float availW = ImGui::GetContentRegionAvail().x;
        const float treeW = std::clamp(availW * 0.18f, 120.0f, 190.0f);
        const float previewW = std::clamp(availW * 0.24f, 175.0f, 260.0f);
        const float centerW = std::max(180.0f, availW - treeW - previewW - 14.0f);

        // 1) Folder Tree (left)
        ImGui::BeginChild("##ABFolders", ImVec2(treeW, 0.0f), true);
        if (ImGui::Selectable("All Project Assets", assetBrowserCurrentFolder.empty()))
        {
            assetBrowserCurrentFolder.clear();
            assetBrowserCacheDirty = true;
        }
        for (const auto& f : cachedFolders)
        {
            if (ImGui::Selectable(f.c_str(), assetBrowserCurrentFolder == f))
            {
                assetBrowserCurrentFolder = f;
                assetBrowserCacheDirty = true;
            }
        }
        if (!root.empty())
        {
            ImGui::Separator();
            ImGui::SetNextItemWidth(-1.0f);
            ImGui::InputTextWithHint("##NewFolder", "Folder name", assetNewFolderName, sizeof(assetNewFolderName));
            if (ImGui::SmallButton("+ Create Folder") && std::strlen(assetNewFolderName) > 0)
            {
                const std::string targetRel = (assetBrowserCurrentFolder.empty() ? baseFolder : assetBrowserCurrentFolder)
                    + "/" + assetNewFolderName;
                std::filesystem::path absDir;
                std::error_code ec;
                if (PathResolver::resolveInProject(root, targetRel, absDir))
                {
                    std::filesystem::create_directories(absDir, ec);
                    if (!ec)
                    {
                        assetBrowserCurrentFolder = PathResolver::normalizeSlashes(targetRel);
                        assetBrowserCacheDirty = true;
                    }
                }
            }
        }
        ImGui::EndChild();

        ImGui::SameLine();

        // 2) Grid / List view (center — iterates precomputed cachedItems with zero disk I/O!)
        ImGui::BeginChild("##ABItems", ImVec2(centerW, 0.0f), true);
        if (cachedItems.empty())
        {
            ImGui::TextDisabled("No assets match the current folder/filter.");
            if (cachedRegistryCount == 0)
            {
                ImGui::TextDisabled("Drop .obj, .gltf, .glb, .png, .jpg, .bmp, .tga, .ppm, or .wav files here.");
                ImGui::TextDisabled("Built-in textures: %llu ready.", static_cast<unsigned long long>(ctx.assets.getLoadedTextureCount()));
            }
        }
        else if (assetBrowserGridView)
        {
            const float cardW = 92.0f;
            const int cols = std::max(1, static_cast<int>((centerW - 14.0f) / (cardW + 8.0f)));
            int col = 0;
            for (const auto& item : cachedItems)
            {
                const auto& rec = item.record;
                ImGui::PushID(rec.guid.c_str());
                const bool sel = (assetBrowserSelectedPath == rec.relativePath);

                if (col > 0) ImGui::SameLine();
                ImGui::BeginGroup();

                unsigned int thumbId = 0;
                if (rec.type == AssetType::Texture)
                    thumbId = ctx.renderer.getPreviewTextureId(rec.relativePath, &ctx.assets);

                const char* badge = "[AST]";
                ImVec4 badgeCol = kSilverCol;
                if (rec.type == AssetType::Model) { badge = "[MOD]"; badgeCol = kBrassBright; }
                else if (rec.type == AssetType::Texture) { badge = "[TEX]"; badgeCol = ImVec4(0.55f, 0.80f, 0.90f, 1.0f); }
                else if (rec.type == AssetType::Audio) { badge = "[SFX]"; badgeCol = ImVec4(0.58f, 0.85f, 0.62f, 1.0f); }
                else if (rec.type == AssetType::Scene) { badge = "[SCN]"; badgeCol = ImVec4(0.88f, 0.72f, 0.45f, 1.0f); }
                else if (rec.type == AssetType::Prefab) { badge = "[PFB]"; badgeCol = ImVec4(0.82f, 0.62f, 0.88f, 1.0f); }
                else if (rec.type == AssetType::Script) { badge = "[CS]"; badgeCol = ImVec4(0.75f, 0.75f, 0.92f, 1.0f); }
                else if (rec.type == AssetType::Material) { badge = "[MAT]"; badgeCol = ImVec4(0.92f, 0.76f, 0.42f, 1.0f); }

                if (thumbId != 0)
                {
                    if (ImGui::ImageButton("##Thumb", static_cast<ImTextureID>(static_cast<std::uintptr_t>(thumbId)),
                            ImVec2(cardW - 8.0f, 48.0f)))
                    {
                        assetBrowserSelectedPath = rec.relativePath;
                    }
                }
                else
                {
                    if (sel) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.32f, 0.27f, 0.16f, 1.0f));
                    if (ImGui::Button(badge, ImVec2(cardW, 54.0f)))
                    {
                        assetBrowserSelectedPath = rec.relativePath;
                    }
                    if (sel) ImGui::PopStyleColor();
                }

                if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0))
                {
                    spawnAssetIntoScene(ctx, rec.relativePath);
                }

                if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID))
                {
                    ImGui::SetDragDropPayload("HORIZON_ASSET_PATH", rec.relativePath.c_str(), rec.relativePath.size() + 1);
                    ImGui::TextColored(kBrassBright, "%s %s", badge, item.filename.c_str());
                    ImGui::EndDragDropSource();
                }

                if (ImGui::BeginPopupContextItem("##ABCardCtx"))
                {
                    assetBrowserSelectedPath = rec.relativePath;
                    if (ImGui::MenuItem("Spawn / Open")) spawnAssetIntoScene(ctx, rec.relativePath);
                    if (ImGui::MenuItem("Reimport"))
                    {
                        std::string err;
                        ctx.assets.reimportAsset(rec.guid, &err);
                        assetBrowserCacheDirty = true;
                    }
                    if (ImGui::MenuItem("Rename..."))
                    {
                        assetPendingActionPath = rec.relativePath;
                        copyToBuffer(assetRenameBuffer, sizeof(assetRenameBuffer), item.filename);
                        showAssetRenamePopup = true;
                    }
                    if (ImGui::MenuItem("Delete..."))
                    {
                        assetPendingActionPath = rec.relativePath;
                        showAssetDeleteConfirm = true;
                    }
                    ImGui::EndPopup();
                }

                ImVec4 nameCol = rec.missing ? ImVec4(0.95f, 0.36f, 0.32f, 1.0f)
                    : (item.isDuplicate ? kBrassBright : badgeCol);
                ImGui::TextColored(sel ? kBrassBright : nameCol, "%s", item.shortName.c_str());
                ImGui::EndGroup();
                ImGui::PopID();

                col = (col + 1) % cols;
            }
        }
        else
        {
            if (ImGui::BeginTable("##ABList", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV))
            {
                ImGui::TableSetupColumn("Name");
                ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed, 68.0f);
                ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, 68.0f);
                ImGui::TableSetupColumn("Status", ImGuiTableColumnFlags_WidthFixed, 68.0f);
                ImGui::TableHeadersRow();
                for (const auto& item : cachedItems)
                {
                    const auto& rec = item.record;
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    const bool sel = (assetBrowserSelectedPath == rec.relativePath);
                    if (ImGui::Selectable((item.filename + "##" + rec.guid).c_str(), sel,
                            ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick))
                    {
                        assetBrowserSelectedPath = rec.relativePath;
                        if (ImGui::IsMouseDoubleClicked(0))
                            spawnAssetIntoScene(ctx, rec.relativePath);
                    }
                    if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID))
                    {
                        ImGui::SetDragDropPayload("HORIZON_ASSET_PATH", rec.relativePath.c_str(), rec.relativePath.size() + 1);
                        ImGui::TextColored(kBrassBright, "%s", item.filename.c_str());
                        ImGui::EndDragDropSource();
                    }
                    ImGui::TableSetColumnIndex(1);
                    ImGui::TextDisabled("%s", assetTypeToString(rec.type).c_str());
                    ImGui::TableSetColumnIndex(2);
                    ImGui::TextDisabled("%.1f KB", static_cast<double>(rec.fileSize) / 1024.0);
                    ImGui::TableSetColumnIndex(3);
                    if (rec.missing) ImGui::TextColored(ImVec4(0.95f, 0.36f, 0.32f, 1.0f), "Missing");
                    else if (item.isDuplicate) ImGui::TextColored(kBrassBright, "Dup");
                    else ImGui::TextDisabled("OK");
                }
                ImGui::EndTable();
            }
        }
        ImGui::EndChild();

        ImGui::SameLine();

        // 3) Info & Preview pane (right)
        ImGui::BeginChild("##ABPreview", ImVec2(previewW, 0.0f), true);
        const AssetRecord* selRec = assetBrowserSelectedPath.empty()
            ? nullptr
            : ctx.assets.getRegistry().findByRelativePath(assetBrowserSelectedPath);
        renderAssetBrowserPreview(ctx, selRec);
        ImGui::EndChild();

        renderAssetPopups(ctx);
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

    void Editor::applySavedGraphicsPrefs(EditorContext& ctx)
    {
        if (graphicsPrefsApplied) return;
        graphicsPrefsApplied = true;
        ctx.profiler.setHistoryLength(static_cast<std::size_t>(preferences.profilerHistoryLength));
        auto& gs = ctx.renderer.getGraphicsSettings();
        const auto preset = static_cast<QualityPreset>(std::clamp(preferences.preferredQualityPreset, 0, 4));
        if (preset == QualityPreset::Custom)
        {
            gs.preset = QualityPreset::Custom;
            gs.renderScale = preferences.customRenderScale;
            gs.shadowMapSize = preferences.customShadowMapSize;
            gs.enablePBR = preferences.customEnablePBR;
            gs.enableShadows = preferences.customEnableShadows;
            gs.enableSkybox = preferences.customEnableSkybox;
            gs.enableBloom = preferences.customEnableBloom;
            gs.maxPointLights = preferences.customMaxPointLights;
            gs.clampRenderScale();
        }
        else
        {
            gs.applyPreset(preset);
        }
    }

    void Editor::persistGraphicsPrefs(const GraphicsSettings& gs)
    {
        preferences.preferredQualityPreset = static_cast<int>(gs.preset);
        if (gs.preset == QualityPreset::Custom)
        {
            preferences.customRenderScale = gs.renderScale;
            preferences.customShadowMapSize = gs.shadowMapSize;
            preferences.customEnablePBR = gs.enablePBR;
            preferences.customEnableShadows = gs.enableShadows;
            preferences.customEnableSkybox = gs.enableSkybox;
            preferences.customEnableBloom = gs.enableBloom;
            preferences.customMaxPointLights = gs.maxPointLights;
        }
        savePreferences();
    }

    void Editor::startBenchmark(BenchmarkScenario scenario, EditorContext& ctx)
    {
        if (benchmark.isRunning()) return;
        ctx.world.cloneInto(benchmarkSavedWorld);
        hasBenchmarkSavedWorld = true;

        ctx.world.clear();
        clearSelection();
        auto& sun = ctx.world.createObject("BenchSun");
        sun.getLight().enabled = true;
        sun.getLight().type = LightType::Directional;
        sun.getLight().direction = Vec3(-0.45f, -0.95f, -0.35f);
        sun.getLight().intensity = 1.35f;

        if (scenario == BenchmarkScenario::Locomotive55Mesh)
        {
            auto cube = ctx.assets.getOrCreatePrimitive(MeshType::Cube);
            auto cyl = ctx.assets.getOrCreatePrimitive(MeshType::Cylinder);
            auto sph = ctx.assets.getOrCreatePrimitive(MeshType::Sphere);
            const char* texKeys[4] = { "metal_brushed", "checker", "stone", "grid" };
            for (int i = 0; i < 55; ++i)
            {
                auto& o = ctx.world.createObject("LocoMesh_" + std::to_string(i));
                o.setMesh((i % 3 == 0) ? cyl : ((i % 3 == 1) ? cube : sph));
                o.getTransform().position = Vec3(static_cast<float>((i % 11) - 5) * 1.4f, 0.7f + static_cast<float>(i / 11) * 1.1f, static_cast<float>((i % 5) - 2) * 1.2f);
                o.getTransform().scale = Vec3(0.85f, 0.7f, 0.9f);
                o.getMaterial().albedoMap = texKeys[i % 4];
                o.getMaterial().metallic = 0.25f + 0.12f * static_cast<float>(i % 6);
                o.getMaterial().roughness = 0.2f + 0.1f * static_cast<float>(i % 7);
            }
        }
        else if (scenario == BenchmarkScenario::LargeObjectCount)
        {
            auto cube = ctx.assets.getOrCreatePrimitive(MeshType::Cube);
            for (int z = 0; z < 10; ++z)
            {
                for (int x = 0; x < 16; ++x)
                {
                    auto& o = ctx.world.createObject("Obj_" + std::to_string(z * 16 + x));
                    o.setMesh(cube);
                    o.getTransform().position = Vec3(static_cast<float>(x - 8) * 1.6f, 0.5f, static_cast<float>(z - 5) * 1.6f);
                    o.getTransform().scale = Vec3(0.7f, 0.7f, 0.7f);
                    o.getMaterial().color = Vec3(0.25f + 0.04f * static_cast<float>(x), 0.35f + 0.04f * static_cast<float>(z), 0.42f);
                }
            }
        }
        else if (scenario == BenchmarkScenario::TextureHeavy)
        {
            auto cube = ctx.assets.getOrCreatePrimitive(MeshType::Cube);
            const char* texKeys[6] = { "checker", "grid", "metal_brushed", "stone", "white", "flat_normal" };
            for (int i = 0; i < 36; ++i)
            {
                auto& o = ctx.world.createObject("TexObj_" + std::to_string(i));
                o.setMesh(cube);
                o.getTransform().position = Vec3(static_cast<float>((i % 6) - 3) * 1.8f, 0.6f, static_cast<float>((i / 6) - 3) * 1.8f);
                o.getMaterial().albedoMap = texKeys[i % 6];
                o.getMaterial().normalMap = "flat_normal";
                o.getMaterial().roughnessMap = texKeys[(i + 2) % 6];
            }
        }
        else if (scenario == BenchmarkScenario::MaterialHeavy)
        {
            auto sph = ctx.assets.getOrCreatePrimitive(MeshType::Sphere);
            for (int i = 0; i < 48; ++i)
            {
                auto& o = ctx.world.createObject("MatSphere_" + std::to_string(i));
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

        ctx.camera.setPosition(0.0f, 9.0f, 16.0f);
        ctx.camera.lookAt(0.0f, 1.0f, 0.0f);

        const auto& gs = ctx.renderer.getGraphicsSettings();
        benchmark.start(
            scenario,
            static_cast<std::size_t>(std::max(1, benchmarkWarmupFrames)),
            static_cast<std::size_t>(std::max(10, benchmarkMeasureFrames)),
            qualityPresetToString(gs.preset),
            ctx.renderer.getGpuRendererName(),
            viewportWidth,
            viewportHeight,
            ctx.vsyncSetting,
            ctx.renderer.isGpuTimerSupported()
        );
        benchmarkStatusMessage = std::string("Running ") + benchmarkScenarioToString(scenario) + "...";
    }

    void Editor::tickBenchmarkIfActive(EditorContext& ctx)
    {
        if (!benchmark.isRunning()) return;
        const auto& rs = ctx.profiler.getRenderStats();
        BenchmarkSample sample;
        sample.cpuFrameMs = ctx.profiler.getFrameTimeMs();
        sample.gpuFrameMs = rs.gpuFrameMs;
        sample.gpuValid = rs.gpuTimerSupported && rs.gpuSampleValid;
        sample.drawCalls = rs.drawCalls;
        sample.triangles = rs.triangleCount;
        sample.objectCount = rs.objectCount;
        sample.workingSetMb = ctx.profiler.getWorkingSetMb();
        benchmark.recordFrame(sample);

        if (benchmark.isComplete() && hasBenchmarkSavedWorld)
        {
            benchmarkSavedWorld.cloneInto(ctx.world);
            benchmarkSavedWorld.clear();
            hasBenchmarkSavedWorld = false;
            clearSelection();
            const auto& r = benchmark.getLastResult();
            benchmarkStatusMessage = "Done: " + r.scenarioName + " | Avg " +
                std::to_string(static_cast<int>(r.avgFps)) + " FPS (" +
                std::to_string(r.avgCpuMs).substr(0, 5) + " ms CPU)";
            Logger::instance().info("[Benchmark] " + benchmarkStatusMessage);
        }
    }

    void Editor::renderProfilerTab(EditorContext& ctx)
    {
        const auto& p = ctx.profiler;
        const auto& s = p.getRenderStats();
        const auto& ps = ctx.physics.getLastStats();

        // Top summary row with honest exact vs estimated labels.
        ImGui::TextColored(kBrassBright, "FPS: %.1f", p.getFPS());
        ImGui::SameLine();
        ImGui::Text("| CPU Frame: %.2f ms (Avg %.2f | Min %.2f | Max %.2f)",
            p.getFrameTimeMs(), p.getAverageFrameTimeMs(), p.getMinFrameTimeMs(), p.getMaxFrameTimeMs());
        ImGui::SameLine();
        if (s.gpuTimerSupported && s.gpuSampleValid)
        {
            ImGui::TextColored(kBrassCol, "| GPU: %.2f ms (Shad %.2f | Main %.2f)",
                s.gpuFrameMs, s.gpuShadowMs, s.gpuMainMs);
        }
        else if (s.gpuTimerSupported)
        {
            ImGui::TextDisabled("| GPU: pending...");
        }
        else
        {
            ImGui::TextDisabled("| GPU: N/A (GL_TIME_ELAPSED unsupported)");
        }

        // Exact OS Working Set vs Estimated GPU Cache memory.
        const double estTexMb = static_cast<double>(s.estimatedTextureBytes) / (1024.0 * 1024.0);
        const double estMeshMb = static_cast<double>(s.estimatedMeshBytes) / (1024.0 * 1024.0);
        ImGui::TextDisabled(
            "RAM (Exact WS): %.1f MB | Est. GPU Tex: %.2f MB (%llu) | Est. GPU Mesh: %.2f MB (%llu) | "
            "Draws: %llu | Tris: %llu | Lights: %llu (Drop %llu) | Skipped Binds: %llu tex / %llu vao",
            p.getWorkingSetMb(),
            estTexMb, static_cast<unsigned long long>(s.textureCacheCount),
            estMeshMb, static_cast<unsigned long long>(s.meshCacheCount),
            static_cast<unsigned long long>(s.drawCalls),
            static_cast<unsigned long long>(s.triangleCount),
            static_cast<unsigned long long>(s.activeLightCount),
            static_cast<unsigned long long>(s.droppedPointLights),
            static_cast<unsigned long long>(s.redundantTexBindsSkipped),
            static_cast<unsigned long long>(s.redundantVaoBindsSkipped)
        );
        ImGui::TextDisabled("CPU Subsystems: Render %.2f ms | UI %.2f ms | Physics %.2f ms (%llu bodies, %llu/%llu pairs) | GPU: %s",
            p.getRenderTimeMs(), p.getUiTimeMs(), ps.stepTimeMs,
            static_cast<unsigned long long>(ps.totalBodies),
            static_cast<unsigned long long>(ps.broadphaseCandidatePairs),
            static_cast<unsigned long long>(ps.allPairsBaseline),
            ctx.renderer.getGpuRendererName().empty() ? "Unknown" : ctx.renderer.getGpuRendererName().c_str());

        // History length selector (60 / 180 / 360) + Reset.
        ImGui::TextDisabled("History:");
        ImGui::SameLine();
        auto histBtn = [&](const char* label, std::size_t n) {
            const bool active = (p.getHistoryLength() == n);
            if (active) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.45f, 0.36f, 0.19f, 1.0f));
            if (ImGui::SmallButton(label))
            {
                ctx.profiler.setHistoryLength(n);
                preferences.profilerHistoryLength = static_cast<int>(n);
                savePreferences();
            }
            if (active) ImGui::PopStyleColor();
            ImGui::SameLine();
        };
        histBtn("60", 60);
        histBtn("180", 180);
        histBtn("360", 360);
        if (ImGui::SmallButton("Reset Stats")) ctx.profiler.reset();

        // 2x2 real-time graphs (FPS, CPU ms, GPU ms, Working Set MB).
        const float halfW = std::max(140.0f, (ImGui::GetContentRegionAvail().x - 10.0f) * 0.5f);
        const float plotH = 29.0f;
        ImGui::PushStyleColor(ImGuiCol_PlotLines, kBrassBright);
        static constexpr float kEmptyPlot = 0.0f;
        const auto& fpsH = p.getFpsHistory();
        const auto& cpuH = p.getFrameTimeHistory();
        const auto& gpuH = p.getGpuTimeHistory();
        const auto& memH = p.getMemoryHistoryMb();
        ImGui::PlotLines("##FpsHist", fpsH.empty() ? &kEmptyPlot : fpsH.data(), static_cast<int>(fpsH.empty() ? 1 : fpsH.size()), 0,
            "FPS", 0.0f, 144.0f, ImVec2(halfW, plotH));
        ImGui::SameLine();
        ImGui::PlotLines("##CpuHist", cpuH.empty() ? &kEmptyPlot : cpuH.data(), static_cast<int>(cpuH.empty() ? 1 : cpuH.size()), 0,
            "CPU Frame (ms)", 0.0f, 33.3f, ImVec2(halfW, plotH));
        ImGui::PlotLines("##GpuHist", gpuH.empty() ? &kEmptyPlot : gpuH.data(), static_cast<int>(gpuH.empty() ? 1 : gpuH.size()), 0,
            s.gpuTimerSupported ? "GPU Render (ms)" : "GPU Render (N/A)", 0.0f, 20.0f, ImVec2(halfW, plotH));
        ImGui::SameLine();
        const float memMax = memH.empty() ? 256.0f : std::max(64.0f, memH.back() * 1.4f);
        ImGui::PlotLines("##MemHist", memH.empty() ? &kEmptyPlot : memH.data(), static_cast<int>(memH.empty() ? 1 : memH.size()), 0,
            "Working Set (MB)", 0.0f, memMax, ImVec2(halfW, plotH));
        ImGui::PopStyleColor();

        ImGui::Separator();
        // Repeatable Benchmark Mode controls.
        const char* scenarios[] = { "Empty", "Locomotive (55-Mesh)", "Large Object Count (160)", "Texture-Heavy (36)", "Material-Heavy (48)" };
        ImGui::SetNextItemWidth(175.0f);
        ImGui::Combo("##BenchScenario", &benchmarkScenarioIdx, scenarios, 5);
        ImGui::SameLine();
        if (!benchmark.isRunning())
        {
            if (ImGui::SmallButton("Run Benchmark"))
            {
                startBenchmark(static_cast<BenchmarkScenario>(benchmarkScenarioIdx), ctx);
            }
        }
        else
        {
            if (ImGui::SmallButton("Cancel Benchmark"))
            {
                benchmark.cancel();
                if (hasBenchmarkSavedWorld)
                {
                    benchmarkSavedWorld.cloneInto(ctx.world);
                    benchmarkSavedWorld.clear();
                    hasBenchmarkSavedWorld = false;
                }
                benchmarkStatusMessage = "Benchmark cancelled.";
            }
            ImGui::SameLine();
            ImGui::TextColored(kBrassBright, "Warmup %llu/%llu | Measure %llu/%llu",
                static_cast<unsigned long long>(benchmark.getWarmupProgress()),
                static_cast<unsigned long long>(benchmark.getWarmupTarget()),
                static_cast<unsigned long long>(benchmark.getMeasureProgress()),
                static_cast<unsigned long long>(benchmark.getMeasureTarget()));
        }
        if (!benchmark.getHistory().empty())
        {
            ImGui::SameLine();
            if (ImGui::SmallButton("Export CSV"))
            {
                std::string err;
                const auto outPath = std::filesystem::path("out/benchmarks/horizon_bench.csv");
                if (BenchmarkSession::exportResultsCsv(benchmark.getHistory(), outPath, &err))
                    benchmarkStatusMessage = "Exported CSV: " + outPath.string();
                else
                    benchmarkStatusMessage = "CSV export failed: " + err;
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Export JSON"))
            {
                std::string err;
                const auto outPath = std::filesystem::path("out/benchmarks/horizon_bench.json");
                if (BenchmarkSession::exportResultsJson(benchmark.getHistory(), outPath, &err))
                    benchmarkStatusMessage = "Exported JSON: " + outPath.string();
                else
                    benchmarkStatusMessage = "JSON export failed: " + err;
            }
        }
        if (!benchmarkStatusMessage.empty())
        {
            ImGui::SameLine();
            ImGui::TextDisabled("%s", benchmarkStatusMessage.c_str());
        }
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
        const char* presets[] = {
            "Very Low (0.65x, Unlit, Min GPU)",
            "Low (0.85x, Fast Lighting, No Shadows)",
            "Medium (1.0x, PBR + 1K Shadows)",
            "High (1.0x, PBR + 2K Shadows + Soft Glow)",
            "Custom"
        };
        if (ImGui::Combo("Quality", &pi, presets, 5))
        {
            gs.applyPreset(static_cast<QualityPreset>(pi));
            persistGraphicsPrefs(gs);
        }

        bool customChanged = false;
        customChanged |= ImGui::Checkbox("PBR", &gs.enablePBR); ImGui::SameLine();
        customChanged |= ImGui::Checkbox("Shadows", &gs.enableShadows); ImGui::SameLine();
        customChanged |= ImGui::Checkbox("Skybox", &gs.enableSkybox); ImGui::SameLine();
        customChanged |= ImGui::Checkbox("Soft Glow", &gs.enableBloom); ImGui::SameLine();
        ImGui::Checkbox("Wireframe", &gs.wireframeMode); ImGui::SameLine();
        ImGui::Checkbox("Grid", &gs.showGrid); ImGui::SameLine();
        if (ImGui::Checkbox("VSync", &gs.vsyncEnabled)) ctx.vsyncSetting = gs.vsyncEnabled;
        if (ImGui::SliderFloat("Render Scale", &gs.renderScale, 0.5f, 1.0f, "%.2fx"))
        {
            gs.clampRenderScale();
            customChanged = true;
        }
        ImGui::SliderFloat("Exposure", &gs.exposure, 0.2f, 2.5f);
        customChanged |= ImGui::SliderInt("Point Lights (Max 8)", &gs.maxPointLights, 0, 8);
        if (customChanged)
        {
            gs.preset = QualityPreset::Custom;
            persistGraphicsPrefs(gs);
        }

        ImGui::Separator();
        if (ImGui::CollapsingHeader("Culling, Instancing & LOD (v0.38)", ImGuiTreeNodeFlags_DefaultOpen))
        {
            ImGui::Checkbox("Frustum Culling", &gs.enableFrustumCulling); ImGui::SameLine();
            ImGui::Checkbox("GPU Instancing", &gs.enableInstancing); ImGui::SameLine();
            ImGui::Checkbox("LOD", &gs.enableLOD);
            ImGui::SliderFloat("LOD Bias", &gs.lodBias, 0.25f, 2.5f, "%.2fx");
            ImGui::SliderFloat("LOD Hysteresis (m)", &gs.lodHysteresis, 0.0f, 16.0f, "%.1f m");
            ImGui::SliderFloat("Vegetation Density", &gs.vegetationDensity, 0.0f, 1.0f, "%.2f");
            ImGui::SliderFloat("Vegetation Max Dist", &gs.vegetationRenderDistance, 40.0f, 800.0f, "%.0f m");

            const RenderStats& rs = ctx.renderer.getLastRenderStats();
            ImGui::TextColored(kBrassCol, "Culled Objs: %llu  |  Instances: %llu / %llu  (Culled: %llu)  |  Inst Calls: %llu",
                static_cast<unsigned long long>(rs.culledObjects),
                static_cast<unsigned long long>(rs.visibleInstances),
                static_cast<unsigned long long>(rs.totalInstances),
                static_cast<unsigned long long>(rs.culledInstances),
                static_cast<unsigned long long>(rs.instancedDrawCalls));
            ImGui::TextDisabled("LODs: [0]=%llu  [1]=%llu  [2]=%llu  [3]=%llu  |  CPU Submit: %.2f ms  |  GPU: %.2f ms",
                static_cast<unsigned long long>(rs.lodCounts[0]),
                static_cast<unsigned long long>(rs.lodCounts[1]),
                static_cast<unsigned long long>(rs.lodCounts[2]),
                static_cast<unsigned long long>(rs.lodCounts[3]),
                rs.cpuSubmitMs,
                rs.gpuSampleValid ? rs.gpuFrameMs : 0.0);
        }

        if (ImGui::CollapsingHeader("Atmospheric Fog & Sky"))
        {
            int fm = static_cast<int>(gs.fog.mode);
            const char* fogModes[] = { "None", "Linear", "Exponential", "Exp2" };
            if (ImGui::Combo("Fog Mode", &fm, fogModes, 4))
            {
                gs.fog.mode = static_cast<FogMode>(fm);
            }
            ImGui::ColorEdit3("Fog Color", gs.fog.color);
            if (gs.fog.mode == FogMode::Linear)
            {
                ImGui::SliderFloat("Fog Start (m)", &gs.fog.start, 0.0f, 400.0f);
                ImGui::SliderFloat("Fog End (m)", &gs.fog.end, gs.fog.start + 1.0f, 1200.0f);
            }
            else if (gs.fog.mode != FogMode::None)
            {
                ImGui::SliderFloat("Fog Density", &gs.fog.density, 0.0f, 0.05f, "%.4f");
            }
            ImGui::SliderFloat("Height Falloff", &gs.fog.heightFalloff, 0.0f, 0.1f, "%.4f");
            ImGui::SliderFloat("Height Base (m)", &gs.fog.heightBase, -50.0f, 100.0f);
            ImGui::Checkbox("Atmospheric Sky Blend", &gs.enableAtmosphericBlend); ImGui::SameLine();
            ImGui::Checkbox("Sun Disc", &gs.enableSunDisc);
            ImGui::SliderFloat("Horizon Blend", &gs.fog.skyHorizonBlend, 0.0f, 1.0f);
            ImGui::SliderFloat("Horizon Haze Height", &gs.horizonHazeHeight, 0.02f, 0.5f);
            gs.fog.sanitize();
        }

        if (ImGui::CollapsingHeader("Shadows (Single-Map PCF)"))
        {
            const int sizes[] = { 0, 512, 1024, 2048, 4096 };
            const char* sizeLabels[] = { "Off", "512", "1024", "2048", "4096" };
            int curSzIdx = 2;
            for (int i = 0; i < 5; ++i) if (gs.shadowMapSize == sizes[i]) curSzIdx = i;
            if (ImGui::Combo("Shadow Resolution", &curSzIdx, sizeLabels, 5))
            {
                gs.shadowMapSize = sizes[curSzIdx];
            }
            ImGui::SliderFloat("Shadow Distance (m)", &gs.shadowDistance, 6.0f, 120.0f, "%.0f m");
            ImGui::SliderFloat("Shadow Bias Scale", &gs.shadowBiasScale, 0.2f, 4.0f, "%.2fx");
            ImGui::SliderFloat("Normal Bias (m)", &gs.shadowNormalBias, 0.0f, 0.2f, "%.3f m");
            ImGui::TextDisabled("Note: Single texel-snapped PCF shadow map (CSM not implemented).");
        }

        if (ImGui::CollapsingHeader("Vehicle Physics & Telemetry (v0.39)"))
        {
            const char* backendNames[] = { "Horizon Physics (Default)", "Jolt Physics v5.7.0 (Experimental)" };
            int curBackend = static_cast<int>(ctx.scripts.getPhysicsBackend());
            if (ImGui::Combo("Physics Backend", &curBackend, backendNames, 2))
            {
                std::string err;
                ctx.scripts.setPhysicsBackend(static_cast<PhysicsBackendType>(curBackend), &err);
            }
            if (!ctx.scripts.getPhysicsBackendError().empty())
            {
                ImGui::TextColored(ImVec4(0.95f, 0.35f, 0.30f, 1.0f), "%s", ctx.scripts.getPhysicsBackendError().c_str());
            }
            ImGui::TextDisabled("Active: %s | Jolt compiled: %s",
                physicsBackendToString(ctx.scripts.getPhysicsBackend()),
                isJoltBackendCompiled() ? "YES (v5.7.0)" : "NO");
            ImGui::Checkbox("Show Vehicle Debug Gizmos (Rays/Forces/COM/Box)", &gs.showVehicleDebug);
            const auto vehicleIds = ctx.scripts.getVehicleEntityIds();
            if (!vehicleIds.empty())
            {
                for (std::uint64_t vid : vehicleIds)
                {
                    VehicleTelemetry t{};
                    bool autoTrans = true;
                    if (!ctx.scripts.getVehicleTelemetry(vid, t, &autoTrans)) continue;
                    ImGui::Separator();
                    ImGui::TextColored(kBrassCol, "Vehicle Entity #%llu (%s)",
                        static_cast<unsigned long long>(vid),
                        physicsBackendToString(ctx.scripts.getPhysicsBackend()));
                    ImGui::Text("Speed: %.1f km/h (%.2f m/s)  |  RPM: %.0f  |  Gear: %d  |  dt: %.4fs (%.3f ms)",
                        t.speedKmh, t.speedMs, t.engineRpm, t.currentGear, t.fixedTimeStep, t.lastStepCpuMs);
                    ImGui::Text("Throttle: %.2f  Brake: %.2f  Steer: %.1f deg  HB: %s  Col: %s  Sim: %.2fs",
                        t.throttle, t.brake, t.steerAngleDeg,
                        t.handbrake ? "ON" : "off",
                        t.collisionOccurred ? "HIT" : "no",
                        t.simulationTime);
                    static const char* kWN[4] = { "FL", "FR", "RL", "RR" };
                    for (int i = 0; i < 4; ++i)
                    {
                        const auto& w = t.wheels[i];
                        ImGui::Text("  %s [%c]: comp=%.3fm  Fn=%.0fN  Fx=%.0fN  Fy=%.0fN  slip=%.2f/%.1fd  w=%.1fr/s%s",
                            kWN[i], w.grounded ? 'G' : '-',
                            w.compression, w.normalLoad, w.longForce, w.latForce,
                            w.slipRatio, toDegrees(w.slipAngleRad), w.angularVelocity,
                            w.absActive ? " [ABS]" : (w.isLocked ? " [LOCK]" : ""));
                    }
                }
            }
            else
            {
                ImGui::TextDisabled("No active runtime vehicles. Press Play (F5) in a vehicle scene to inspect telemetry.");
            }
        }

        if (ImGui::CollapsingHeader("Audio Backend & Diagnostics (Phase 4.2)"))
        {
            static int sAudioBackendChoice = 0; // 0 = BuiltIn, 1 = FMOD
            static std::string sAudioBackendError;
            const char* audioBackends[] = { "BuiltIn (Win32 WaveOut / Headless)", "FMOD Studio (Optional SDK)" };
            if (ImGui::Combo("Audio Backend", &sAudioBackendChoice, audioBackends, 2))
            {
                if (sAudioBackendChoice == 1 && !AudioBackendFactory::isBackendAvailable(AudioBackendType::FMOD))
                {
                    sAudioBackendError =
                        "FMOD Studio backend is not compiled in this build. "
                        "Configure with -DHORIZON_ENABLE_FMOD=ON -DHORIZON_FMOD_SDK_ROOT=<path>. "
                        "BuiltIn backend remains active (no silent swap).";
                }
                else
                {
                    sAudioBackendError.clear();
                }
            }
            const bool fmodAvail = AudioBackendFactory::isBackendAvailable(AudioBackendType::FMOD);
            ImGui::TextDisabled("Active: %s | FMOD compiled: %s | Device: %s | Banks: 0 (BuiltIn)",
                ctx.audio.getBackendName(),
                fmodAvail ? "YES" : "NO",
                ctx.audio.isDeviceOpen() ? "OPEN" : (ctx.audio.isHeadless() ? "HEADLESS" : "CLOSED"));
            const std::string outDev = ctx.audio.getOutputDeviceName();
            if (!outDev.empty()) ImGui::TextDisabled("Output Device: %s", outDev.c_str());

            float mVol = ctx.audio.getMasterVolume();
            if (ImGui::SliderFloat("Master Volume", &mVol, 0.0f, 1.0f, "%.2f")) ctx.audio.setMasterVolume(mVol);
            float sfxVol = ctx.audio.getChannelVolume(AudioChannel::SFX);
            if (ImGui::SliderFloat("SFX Volume", &sfxVol, 0.0f, 1.0f, "%.2f")) ctx.audio.setChannelVolume(AudioChannel::SFX, sfxVol);
            float musVol = ctx.audio.getChannelVolume(AudioChannel::Music);
            if (ImGui::SliderFloat("Music Volume", &musVol, 0.0f, 1.0f, "%.2f")) ctx.audio.setChannelVolume(AudioChannel::Music, musVol);
            float uiVol = ctx.audio.getChannelVolume(AudioChannel::UI);
            if (ImGui::SliderFloat("UI Volume", &uiVol, 0.0f, 1.0f, "%.2f")) ctx.audio.setChannelVolume(AudioChannel::UI, uiVol);

            bool isMuted = ctx.audio.isMuted();
            if (ImGui::Checkbox("Mute All Audio", &isMuted)) ctx.audio.setMuted(isMuted);

            const auto listener = ctx.audio.getListener();
            ImGui::TextDisabled("Spatial Listener: (%.1f, %.1f, %.1f) | Voices: %zu active / %zu playing",
                listener.position.x, listener.position.y, listener.position.z,
                ctx.audio.getActiveVoiceCount(), ctx.audio.getPlayingVoiceCount());
            ImGui::TextDisabled("WaveOut Bufs: %llu | Peak: %.3f | Clips: %zu",
                static_cast<unsigned long long>(ctx.audio.getBuffersSubmittedCount()),
                ctx.audio.getLastOutputPeak(),
                ctx.audio.getClipNames().size());

            if (!sAudioBackendError.empty())
                ImGui::TextColored(ImVec4(0.95f, 0.35f, 0.30f, 1.0f), "%s", sAudioBackendError.c_str());
            if (ctx.audio.getLastErrorCode() != 0 || !ctx.audio.getLastErrorMessage().empty())
                ImGui::TextColored(ImVec4(0.95f, 0.35f, 0.30f, 1.0f),
                    "Audio Error (%u): %s", ctx.audio.getLastErrorCode(), ctx.audio.getLastErrorMessage().c_str());
        }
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
            ImGui::Text("Physics: Built-In rigid bodies | Optional Jolt Physics v5.7.0");
            ImGui::Text("Audio: Built-In software mixer (optional FMOD adapter not bundled)");
            ImGui::Text("Scripting: C# (.NET 8+ CoreCLR via hostfxr, ABI v%u)", kScriptingAbiVersion);
            ImGui::Text("Scene Format: HORIZON_SCENE %d (v1 compatible)", kSceneFormatVersion);
            ImGui::Separator();
            ImGui::TextDisabled("License: MIT (see LICENSE, THIRD_PARTY_NOTICES.md, ATTRIBUTIONS.md)");
            ImGui::TextDisabled("Horizon Engine is open source. Horizon Drive is a separate proprietary game.");
            if (ImGui::Button("Close")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
    }

    void Editor::renderWelcomeScreen(EditorContext& ctx)
    {
        const float W = static_cast<float>(std::max(640, ctx.windowWidth));
        const float H = static_cast<float>(std::max(400, ctx.windowHeight));

        ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
        ImGui::SetNextWindowSize(ImVec2(W, H));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(28.0f, 22.0f));
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.086f, 0.090f, 0.102f, 1.0f)); // #16171A Graphite
        ImGui::Begin("##HorizonWelcome", nullptr,
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);

        const float cardW = std::min(W - 56.0f, 1080.0f);
        const float cardH = std::min(H - 44.0f, 650.0f);
        const float cardX = (W - cardW) * 0.5f;
        const float cardY = (H - cardH) * 0.5f;

        ImGui::SetCursorScreenPos(ImVec2(cardX, cardY));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.122f, 0.129f, 0.149f, 1.0f)); // #1F2126 Dark Charcoal
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.24f, 0.25f, 0.28f, 1.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 6.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(26.0f, 22.0f));
        ImGui::BeginChild("##WelcomeCard", ImVec2(cardW, cardH), true);

        // Antique brass top accent bar.
        {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const ImVec2 cp = ImGui::GetWindowPos();
            dl->AddRectFilled(cp, ImVec2(cp.x + cardW, cp.y + 3.0f), IM_COL32(197, 155, 78, 255), 2.0f);
        }

        // ---- HEADER ----
        ImGui::SetWindowFontScale(1.65f);
        ImGui::TextColored(kBrassBright, "HORIZON STUDIO");
        ImGui::SetWindowFontScale(1.0f);
        ImGui::SameLine(cardW - 200.0f);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.15f, 0.10f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, kBrassBright);
        ImGui::SmallButton((std::string(" Horizon Engine v") + kVersionString + " ").c_str());
        ImGui::PopStyleColor(2);

        ImGui::TextColored(kSilverCol, "Welcome to Horizon Studio.");
        ImGui::SameLine();
        ImGui::TextDisabled(" - Build something beyond imagination.");
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        if (!welcomeStatusMessage.empty())
        {
            ImGui::TextColored(ImVec4(0.95f, 0.45f, 0.34f, 1.0f), "%s", welcomeStatusMessage.c_str());
            ImGui::Spacing();
        }

        const float bodyAvailH = cardH - 178.0f;
        const float colGap = 22.0f;
        const float leftColW = (cardW - 52.0f - colGap) * 0.48f;
        const float rightColW = (cardW - 52.0f - colGap) * 0.52f;

        // ---- LEFT COLUMN: GET STARTED, PROJECT STORAGE, WHAT'S NEW ----
        ImGui::BeginChild("##WelcomeLeft", ImVec2(leftColW, bodyAvailH), false);

        ImGui::TextColored(kBrassCol, "GET STARTED");
        ImGui::Spacing();

        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(Palette::kBrassActiveR, Palette::kBrassActiveG, Palette::kBrassActiveB, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(Palette::kBrassR, Palette::kBrassG, Palette::kBrassB, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.08f, 0.08f, 0.09f, 1.0f));
        if (ImGui::Button("Create New Project", ImVec2(leftColW, 34.0f)))
        {
            copyToBuffer(newProjectParentBuffer, sizeof(newProjectParentBuffer), preferences.defaultProjectDir);
            showNewProjectPopup = true;
        }
        ImGui::PopStyleColor(3);

        ImGui::Spacing();
        if (ImGui::Button("Open Existing Project...", ImVec2(leftColW, 32.0f)))
        {
            std::filesystem::path chosen;
            if (browseForHprojFile(chosen, preferences.defaultProjectDir))
            {
                openProjectByPath(chosen, ctx);
            }
            else
            {
                copyToBuffer(openProjectPathBuffer, sizeof(openProjectPathBuffer), "");
                showOpenProjectPopup = true;
            }
        }

        const auto samplePath = findSampleProjectPath();
        if (!samplePath.empty())
        {
            ImGui::Spacing();
            if (ImGui::Button("Open Sample Project (SkyCollectorCS)", ImVec2(leftColW, 30.0f)))
            {
                openProjectByPath(samplePath, ctx);
            }
        }

        ImGui::Spacing();
        if (ImGui::Button("Continue to Demo Scene", ImVec2(leftColW, 28.0f)))
        {
            showWelcomeScreen = false;
            welcomeStatusMessage.clear();
        }

        ImGui::Spacing();
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        // PROJECT STORAGE
        ImGui::TextColored(kBrassCol, "PROJECT STORAGE");
        ImGui::Spacing();
        ImGui::TextDisabled("Default location for newly created projects:");
        ImGui::TextWrapped("%s", preferences.defaultProjectDir.c_str());
        ImGui::Spacing();
        if (ImGui::SmallButton("Open Folder"))
        {
            std::string ferr;
            if (!openFolderInExplorer(preferences.defaultProjectDir, &ferr))
                welcomeStatusMessage = ferr;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Change Location..."))
        {
            copyToBuffer(storagePathBuffer, sizeof(storagePathBuffer), preferences.defaultProjectDir);
            showChangeStoragePopup = true;
        }
        ImGui::TextDisabled("Existing projects are never moved automatically.");

        ImGui::Spacing();
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        // WHAT'S NEW
        ImGui::TextColored(kBrassCol, "WHAT'S NEW  -  v%s", kVersionString);
        ImGui::Spacing();
        ImGui::BulletText("Cached Asset Browser index eliminates per-frame disk scans.");
        ImGui::BulletText("Zero-allocation point light uniform updates.");
        ImGui::BulletText("New Horizon Studio Welcome Screen & recent project history.");
        ImGui::BulletText("glTF 2.0/GLB, PNG/JPEG & Registry v2 (from v0.34.0).");
        ImGui::Spacing();
        if (ImGui::SmallButton("View Release Notes"))
        {
            openLocalDocOrUrl("CHANGELOG.md", "https://horizon-development.pages.dev/#download");
        }
        ImGui::EndChild();

        ImGui::SameLine(0.0f, colGap);

        // ---- RIGHT COLUMN: RECENT PROJECTS & DOCUMENTATION ----
        ImGui::BeginChild("##WelcomeRight", ImVec2(rightColW, bodyAvailH), false);

        ImGui::TextColored(kBrassCol, "RECENT PROJECTS");
        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.098f, 0.102f, 0.118f, 1.0f));
        ImGui::BeginChild("##RecentProjectsBox", ImVec2(rightColW, bodyAvailH * 0.56f), true);
        if (preferences.recentProjects.empty())
        {
            ImGui::Spacing();
            ImGui::TextDisabled("No recent projects yet.");
            ImGui::TextDisabled("Create or open a .hproj project to see it here.");
        }
        else
        {
            std::string removeTarget;
            std::error_code ec;
            for (std::size_t i = 0; i < preferences.recentProjects.size(); ++i)
            {
                const auto& rp = preferences.recentProjects[i];
                const bool exists = std::filesystem::exists(rp.hprojPath, ec) && std::filesystem::is_regular_file(rp.hprojPath, ec);
                ImGui::PushID(static_cast<int>(i));
                ImGui::TextColored(exists ? kBrassBright : ImVec4(0.95f, 0.42f, 0.34f, 1.0f),
                    "%s%s", rp.name.c_str(), exists ? "" : "  [Missing]");
                if (!rp.lastOpenedUtc.empty())
                {
                    ImGui::SameLine(std::max(140.0f, rightColW - 155.0f));
                    ImGui::TextDisabled("%s", rp.lastOpenedUtc.c_str());
                }
                ImGui::TextDisabled("%s", rp.hprojPath.c_str());
                if (exists)
                {
                    if (ImGui::SmallButton("Open"))
                    {
                        openProjectByPath(rp.hprojPath, ctx);
                    }
                    ImGui::SameLine();
                }
                if (ImGui::SmallButton("Remove"))
                {
                    removeTarget = rp.hprojPath;
                }
                ImGui::Separator();
                ImGui::PopID();
            }
            if (!removeTarget.empty())
            {
                preferences.removeRecentProject(removeTarget);
                savePreferences();
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleColor();

        ImGui::Spacing();
        ImGui::Spacing();

        // DOCUMENTATION (verified live routes + local bundled docs when available)
        ImGui::TextColored(kBrassCol, "DOCUMENTATION");
        ImGui::Spacing();
        if (ImGui::Button("Getting Started Guide", ImVec2(rightColW, 28.0f)))
            openUrlInBrowser("https://horizon-development.pages.dev/#docs");
        if (ImGui::Button("Official Editor Documentation", ImVec2(rightColW, 28.0f)))
            openLocalDocOrUrl("docs/EDITOR_GUIDE.md", "https://horizon-development.pages.dev/#docs");
        if (ImGui::Button("Installation Guide", ImVec2(rightColW, 28.0f)))
            openLocalDocOrUrl("docs/INSTALLATION.md", "https://horizon-development.pages.dev/#docs");
        if (ImGui::Button("Asset Pipeline Guide", ImVec2(rightColW, 28.0f)))
            openLocalDocOrUrl("docs/PROJECTS_AND_EXPORT.md", "https://horizon-development.pages.dev/#features");
        ImGui::EndChild();

        // ---- FOOTER ----
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
        if (ImGui::Checkbox("Show Welcome Screen on Startup", &preferences.showWelcomeOnStartup))
        {
            savePreferences();
        }
        const char* footerBrand = "Horizon Interactive | Beyond Imagination. |";
        const char* footerLink = "horizon-development.pages.dev";
        const float rightBlockW = ImGui::CalcTextSize(footerBrand).x + ImGui::CalcTextSize(footerLink).x + 28.0f;
        ImGui::SameLine(std::max(280.0f, cardW - 26.0f - rightBlockW));
        ImGui::TextColored(kSilverCol, "Horizon Interactive");
        ImGui::SameLine();
        ImGui::TextDisabled("| Beyond Imagination. |");
        ImGui::SameLine();
        if (ImGui::SmallButton(footerLink))
        {
            openUrlInBrowser("https://horizon-development.pages.dev/");
        }

        ImGui::EndChild(); // ##WelcomeCard
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(2);

        ImGui::End(); // ##HorizonWelcome
        ImGui::PopStyleColor();
        ImGui::PopStyleVar();
    }

    void Editor::renderChangeStoragePopup()
    {
        if (showChangeStoragePopup) { ImGui::OpenPopup("Change Project Storage"); showChangeStoragePopup = false; }
        if (ImGui::BeginPopupModal("Change Project Storage", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::Text("Set the default folder for newly created projects.");
            ImGui::TextDisabled("Existing projects will NOT be moved or deleted.");
            ImGui::SetNextItemWidth(420.0f);
            ImGui::InputText("Directory", storagePathBuffer, sizeof(storagePathBuffer));
            if (ImGui::Button("Save") && std::strlen(storagePathBuffer) > 0)
            {
                preferences.defaultProjectDir = storagePathBuffer;
                copyToBuffer(newProjectParentBuffer, sizeof(newProjectParentBuffer), preferences.defaultProjectDir);
                savePreferences();
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Reset Default"))
            {
                const std::string def = EditorPreferences::computeDefaultProjectDir().string();
                copyToBuffer(storagePathBuffer, sizeof(storagePathBuffer), def);
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
    }

    void Editor::renderOpenProjectPopup(EditorContext& ctx)
    {
        if (showOpenProjectPopup) { ImGui::OpenPopup("Open Project"); showOpenProjectPopup = false; }
        if (ImGui::BeginPopupModal("Open Project", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::Text("Enter the path to a .hproj file:");
            ImGui::SetNextItemWidth(420.0f);
            ImGui::InputText("Project File", openProjectPathBuffer, sizeof(openProjectPathBuffer));
            if (ImGui::Button("Browse..."))
            {
                std::filesystem::path chosen;
                if (browseForHprojFile(chosen, preferences.defaultProjectDir))
                {
                    copyToBuffer(openProjectPathBuffer, sizeof(openProjectPathBuffer), chosen.string());
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Open") && std::strlen(openProjectPathBuffer) > 0)
            {
                if (openProjectByPath(openProjectPathBuffer, ctx))
                {
                    ImGui::CloseCurrentPopup();
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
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
                    preferences.addOrTouchRecentProject(created.name, created.projectFile);
                    savePreferences();
                    assetBrowserCurrentFolder = created.assetsDir.empty() ? "assets" : PathResolver::normalizeSlashes(created.assetsDir);
                    assetBrowserSelectedPath.clear();
                    assetBrowserCacheDirty = true;
                    showWelcomeScreen = false;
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
