/**
 * @file EditorHistory.hpp
 * @brief Grouped undo/redo transaction history including material undo patches.
 */
#pragma once

#include "horizon/Scene/World.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace horizon
{
    // Lightweight sidecar attached to an undo/redo entry when a reusable .hmat
    // asset is edited, keeping World, AssetManager cache, and .hmat on disk in sync.
    /// @brief Public struct MaterialUndoPatch declared in EditorHistory.hpp.
    struct MaterialUndoPatch
    {
        std::string relativePath;
        std::string beforeFileContents;
        std::string afterFileContents;
    };

    /// @brief Public class EditorHistory declared in EditorHistory.hpp.
    class EditorHistory
    {
    public:
        explicit EditorHistory(std::size_t maxSnapshots = 48);

        // Immediate single-step snapshot (captured BEFORE mutating world).
        void pushSnapshot(const World& world, const std::string& label = {});

        // Single-step snapshot paired with a .hmat before/after serialized payload.
        void pushMaterialSnapshot(
            const World& world,
            const std::string& label,
            const MaterialUndoPatch& patch
        );

        // Multi-frame edit transaction API (used by sliders, text edits, gizmo drags).
        void beginTransaction(const World& world, const std::string& label = {});
        bool commitTransaction(bool changed);
        void cancelTransaction();
        bool isTransactionActive() const noexcept;
        const std::string& getTransactionLabel() const noexcept;

        // Updates the material patch's after-state on the most recent undo entry
        // (used at the end of a material slider drag so 1 drag = 1 undo transaction).
        bool updateLastMaterialPatchAfter(const std::string& afterFileContents);

        bool canUndo() const noexcept;
        bool canRedo() const noexcept;

        bool undo(World& world, MaterialUndoPatch* outPatch = nullptr);
        bool redo(World& world, MaterialUndoPatch* outPatch = nullptr);

        void clear();

        std::size_t getUndoCount() const noexcept;
        std::size_t getRedoCount() const noexcept;
        std::string getLastUndoLabel() const;
        std::string getLastRedoLabel() const;

    private:
        struct Entry
        {
            std::string label;
            std::unique_ptr<World> snapshot;
            bool hasMaterialPatch = false;
            MaterialUndoPatch materialPatch;
        };

        std::size_t limit;
        std::vector<Entry> undoStack;
        std::vector<Entry> redoStack;

        bool transactionActive = false;
        std::string pendingLabel;
        std::unique_ptr<World> pendingSnapshot;
    };
}
