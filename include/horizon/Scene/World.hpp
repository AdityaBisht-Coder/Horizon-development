/**
 * @file World.hpp
 * @brief Scene entity owner with non-reusable tombstone IDs, lighting settings, and reparent checks.
 */
#pragma once

#include "horizon/Core/Math.hpp"
#include "horizon/Renderer/EnvironmentSystems.hpp"
#include "horizon/Scene/GameObject.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

namespace horizon
{
    /// @brief Public struct SceneLightingSettings declared in World.hpp.
    struct SceneLightingSettings
    {
        Vec3 ambientColor = Vec3(0.45f, 0.55f, 0.72f);
        float ambientIntensity = 0.28f;
    };

    /// @brief Public class World declared in World.hpp.
    class World
    {
    public:
        World() = default;
        ~World() = default;

        World(const World&) = delete;
        World& operator=(const World&) = delete;

        GameObject& createObject(const std::string& name);

        // Create an object with a specific ID.
        // This is used when loading saved scenes.
        GameObject& createObject(
            const std::string& name,
            std::uint64_t id
        );

        bool removeObject(const std::string& name);
        bool removeObject(std::uint64_t id);

        bool isEntityAlive(std::uint64_t id) const noexcept;
        bool wasEntityDestroyed(std::uint64_t id) const noexcept;
        std::uint64_t getRevision() const noexcept;
        void markModified() noexcept;

        GameObject* findObjectById(std::uint64_t id);
        const GameObject* findObjectById(std::uint64_t id) const;

        GameObject* findObjectByName(const std::string& name);
        const GameObject* findObjectByName(const std::string& name) const;

        GameObject* duplicateObject(std::uint64_t id);

        // Scene graph & safe hierarchy operations (v0.33+).
        bool isDescendantOf(std::uint64_t candidateId, std::uint64_t ancestorId) const;
        bool canReparent(std::uint64_t childId, std::uint64_t newParentId) const;
        bool reparentObject(std::uint64_t childId, std::uint64_t newParentId);
        std::vector<const GameObject*> getRootObjects() const;
        std::vector<const GameObject*> getChildren(std::uint64_t parentId) const;

        Mat4 getWorldModelMatrix(const GameObject& object) const;
        Vec3 getWorldPosition(const GameObject& object) const;

        void clear();

        // Exchange contents with another World.
        void swap(World& other) noexcept;

        // Deep-copy all objects and lighting settings into target.
        void cloneInto(World& target) const;

        const std::vector<std::unique_ptr<GameObject>>& getObjects() const;
        std::size_t getObjectCount() const;
        std::uint64_t getNextObjectId() const noexcept;

        SceneLightingSettings& getLightingSettings() noexcept;
        const SceneLightingSettings& getLightingSettings() const noexcept;

        // v0.38+: GPU-instanced static/dynamic environmental batches.
        InstancedGroup& createInstancedGroup(const std::string& name);
        bool removeInstancedGroup(const std::string& name);
        InstancedGroup* findInstancedGroupByName(const std::string& name);
        const InstancedGroup* findInstancedGroupByName(const std::string& name) const;
        const std::vector<std::unique_ptr<InstancedGroup>>& getInstancedGroups() const noexcept;
        std::size_t getInstancedGroupCount() const noexcept;

        std::string generateUniqueName(const std::string& baseName) const;

    private:
        std::vector<std::unique_ptr<GameObject>> objects;
        std::vector<std::unique_ptr<InstancedGroup>> instancedGroups;
        std::unordered_set<std::uint64_t> destroyedIds;
        SceneLightingSettings lightingSettings;
        std::uint64_t nextObjectId = 1;
        std::uint64_t nextInstancedGroupId = 1;
        std::uint64_t revision = 1;
    };
}
