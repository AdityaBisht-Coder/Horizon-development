#include "horizon/Editor/EditorHistory.hpp"

namespace horizon
{
    EditorHistory::EditorHistory(std::size_t maxSnapshots)
        : limit(maxSnapshots > 0 ? maxSnapshots : 16)
    {
    }

    void EditorHistory::pushSnapshot(const World& world, const std::string& label)
    {
        transactionActive = false;
        pendingSnapshot.reset();
        pendingLabel.clear();

        auto snapshot = std::make_unique<World>();
        world.cloneInto(*snapshot);
        undoStack.push_back(Entry{ label, std::move(snapshot), false, {} });
        if (undoStack.size() > limit)
        {
            undoStack.erase(undoStack.begin());
        }
        redoStack.clear();
    }

    void EditorHistory::pushMaterialSnapshot(
        const World& world,
        const std::string& label,
        const MaterialUndoPatch& patch
    )
    {
        transactionActive = false;
        pendingSnapshot.reset();
        pendingLabel.clear();

        auto snapshot = std::make_unique<World>();
        world.cloneInto(*snapshot);
        undoStack.push_back(Entry{ label, std::move(snapshot), true, patch });
        if (undoStack.size() > limit)
        {
            undoStack.erase(undoStack.begin());
        }
        redoStack.clear();
    }

    bool EditorHistory::updateLastMaterialPatchAfter(const std::string& afterFileContents)
    {
        if (undoStack.empty() || !undoStack.back().hasMaterialPatch)
            return false;
        undoStack.back().materialPatch.afterFileContents = afterFileContents;
        return true;
    }

    void EditorHistory::beginTransaction(const World& world, const std::string& label)
    {
        if (transactionActive) return;
        pendingSnapshot = std::make_unique<World>();
        world.cloneInto(*pendingSnapshot);
        pendingLabel = label;
        transactionActive = true;
    }

    bool EditorHistory::commitTransaction(bool changed)
    {
        if (!transactionActive) return false;
        transactionActive = false;
        if (!changed || !pendingSnapshot)
        {
            pendingSnapshot.reset();
            pendingLabel.clear();
            return false;
        }

        undoStack.push_back(Entry{ std::move(pendingLabel), std::move(pendingSnapshot), false, {} });
        if (undoStack.size() > limit)
        {
            undoStack.erase(undoStack.begin());
        }
        redoStack.clear();
        pendingLabel.clear();
        return true;
    }

    void EditorHistory::cancelTransaction()
    {
        transactionActive = false;
        pendingSnapshot.reset();
        pendingLabel.clear();
    }

    bool EditorHistory::isTransactionActive() const noexcept { return transactionActive; }
    const std::string& EditorHistory::getTransactionLabel() const noexcept { return pendingLabel; }
    bool EditorHistory::canUndo() const noexcept { return !undoStack.empty(); }
    bool EditorHistory::canRedo() const noexcept { return !redoStack.empty(); }

    bool EditorHistory::undo(World& world, MaterialUndoPatch* outPatch)
    {
        cancelTransaction();
        if (undoStack.empty()) return false;

        Entry entry = std::move(undoStack.back());
        undoStack.pop_back();

        auto current = std::make_unique<World>();
        world.cloneInto(*current);

        if (outPatch && entry.hasMaterialPatch)
        {
            *outPatch = entry.materialPatch;
        }

        redoStack.push_back(Entry{ entry.label, std::move(current), entry.hasMaterialPatch, entry.materialPatch });
        world.swap(*entry.snapshot);
        return true;
    }

    bool EditorHistory::redo(World& world, MaterialUndoPatch* outPatch)
    {
        cancelTransaction();
        if (redoStack.empty()) return false;

        Entry entry = std::move(redoStack.back());
        redoStack.pop_back();

        auto current = std::make_unique<World>();
        world.cloneInto(*current);

        if (outPatch && entry.hasMaterialPatch)
        {
            *outPatch = entry.materialPatch;
        }

        undoStack.push_back(Entry{ entry.label, std::move(current), entry.hasMaterialPatch, entry.materialPatch });
        world.swap(*entry.snapshot);
        return true;
    }

    void EditorHistory::clear()
    {
        cancelTransaction();
        undoStack.clear();
        redoStack.clear();
    }

    std::size_t EditorHistory::getUndoCount() const noexcept { return undoStack.size(); }
    std::size_t EditorHistory::getRedoCount() const noexcept { return redoStack.size(); }
    std::string EditorHistory::getLastUndoLabel() const { return undoStack.empty() ? "" : undoStack.back().label; }
    std::string EditorHistory::getLastRedoLabel() const { return redoStack.empty() ? "" : redoStack.back().label; }
}
