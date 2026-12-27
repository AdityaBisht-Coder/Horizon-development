#pragma once

#include "horizon/Scene/World.hpp"

#include <cstddef>
#include <memory>
#include <vector>

namespace horizon
{
    class EditorHistory
    {
    public:
        explicit EditorHistory(std::size_t maxSnapshots = 32)
            : limit(maxSnapshots > 0 ? maxSnapshots : 16)
        {
        }

        void pushSnapshot(const World& world)
        {
            auto snapshot = std::make_unique<World>();
            world.cloneInto(*snapshot);
            undoStack.push_back(std::move(snapshot));
            if (undoStack.size() > limit)
            {
                undoStack.erase(undoStack.begin());
            }
            redoStack.clear();
        }

        bool canUndo() const noexcept { return !undoStack.empty(); }
        bool canRedo() const noexcept { return !redoStack.empty(); }

        bool undo(World& world)
        {
            if (undoStack.empty())
            {
                return false;
            }
            auto current = std::make_unique<World>();
            world.cloneInto(*current);
            redoStack.push_back(std::move(current));

            std::unique_ptr<World> previous = std::move(undoStack.back());
            undoStack.pop_back();
            world.swap(*previous);
            return true;
        }

        bool redo(World& world)
        {
            if (redoStack.empty())
            {
                return false;
            }
            auto current = std::make_unique<World>();
            world.cloneInto(*current);
            undoStack.push_back(std::move(current));

            std::unique_ptr<World> next = std::move(redoStack.back());
            redoStack.pop_back();
            world.swap(*next);
            return true;
        }

        void clear()
        {
            undoStack.clear();
            redoStack.clear();
        }

        std::size_t getUndoCount() const noexcept { return undoStack.size(); }
        std::size_t getRedoCount() const noexcept { return redoStack.size(); }

    private:
        std::size_t limit;
        std::vector<std::unique_ptr<World>> undoStack;
        std::vector<std::unique_ptr<World>> redoStack;
    };
}
