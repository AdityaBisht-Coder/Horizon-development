#pragma once

#include "horizon/Scene/World.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace horizon
{
    class EditorHistory
    {
    public:
        explicit EditorHistory(std::size_t maxSnapshots = 48);

        // Immediate single-step snapshot (captured BEFORE mutating world).
        void pushSnapshot(const World& world, const std::string& label = {});

        // Multi-frame edit transaction API (used by sliders, text edits, gizmo drags).
        // Captures pre-edit state once when editing begins; commits exactly ONE undo
        // entry when editing ends so drags never spam full-world snapshots.
        void beginTransaction(const World& world, const std::string& label = {});
        bool commitTransaction(bool changed);
        void cancelTransaction();
        bool isTransactionActive() const noexcept;
        const std::string& getTransactionLabel() const noexcept;

        bool canUndo() const noexcept;
        bool canRedo() const noexcept;

        bool undo(World& world);
        bool redo(World& world);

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
        };

        std::size_t limit;
        std::vector<Entry> undoStack;
        std::vector<Entry> redoStack;

        bool transactionActive = false;
        std::string pendingLabel;
        std::unique_ptr<World> pendingSnapshot;
    };
}
