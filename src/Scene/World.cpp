#include "horizon/Scene/World.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

namespace horizon
{
    GameObject& World::createObject(const std::string& name)
    {
        while (nextObjectId == 0 ||
               destroyedIds.count(nextObjectId) > 0 ||
               findObjectById(nextObjectId) != nullptr)
        {
            if (nextObjectId >= std::numeric_limits<std::uint64_t>::max() - 1)
            {
                throw std::overflow_error("World: GameObject ID limit reached.");
            }
            ++nextObjectId;
        }
        return createObject(name, nextObjectId);
    }

    GameObject& World::createObject(const std::string& name, std::uint64_t id)
    {
        if (id == 0 || id == std::numeric_limits<std::uint64_t>::max())
        {
            throw std::invalid_argument("World: Invalid GameObject ID.");
        }

        for (const auto& object : objects)
        {
            if (object && object->getId() == id)
            {
                throw std::invalid_argument("World: Duplicate GameObject ID.");
            }
        }

        // Explicit creation with an ID (e.g., scene load or undo restore) removes it from retired set.
        destroyedIds.erase(id);

        auto object = std::make_unique<GameObject>(name, id);
        GameObject& reference = *object;
        objects.push_back(std::move(object));
        nextObjectId = std::max(nextObjectId, id + 1);
        ++revision;
        return reference;
    }

    bool World::removeObject(const std::string& name)
    {
        for (auto iterator = objects.begin(); iterator != objects.end(); ++iterator)
        {
            if (*iterator && (*iterator)->getName() == name)
            {
                const std::uint64_t removedId = (*iterator)->getId();
                objects.erase(iterator);
                destroyedIds.insert(removedId);
                for (auto& child : objects)
                {
                    if (child && child->getParentId() == removedId)
                    {
                        child->setParentId(0);
                    }
                }
                ++revision;
                return true;
            }
        }
        return false;
    }

    bool World::removeObject(std::uint64_t id)
    {
        for (auto iterator = objects.begin(); iterator != objects.end(); ++iterator)
        {
            if (*iterator && (*iterator)->getId() == id)
            {
                objects.erase(iterator);
                destroyedIds.insert(id);
                for (auto& child : objects)
                {
                    if (child && child->getParentId() == id)
                    {
                        child->setParentId(0);
                    }
                }
                ++revision;
                return true;
            }
        }
        return false;
    }

    bool World::isEntityAlive(std::uint64_t id) const noexcept
    {
        if (id == 0 || destroyedIds.count(id) > 0)
        {
            return false;
        }
        return findObjectById(id) != nullptr;
    }

    bool World::wasEntityDestroyed(std::uint64_t id) const noexcept
    {
        return id != 0 && destroyedIds.count(id) > 0;
    }

    std::uint64_t World::getRevision() const noexcept
    {
        return revision;
    }

    void World::markModified() noexcept
    {
        ++revision;
    }

    GameObject* World::findObjectById(std::uint64_t id)
    {
        for (auto& object : objects)
        {
            if (object && object->getId() == id)
            {
                return object.get();
            }
        }
        return nullptr;
    }

    const GameObject* World::findObjectById(std::uint64_t id) const
    {
        for (const auto& object : objects)
        {
            if (object && object->getId() == id)
            {
                return object.get();
            }
        }
        return nullptr;
    }

    GameObject* World::findObjectByName(const std::string& name)
    {
        for (auto& object : objects)
        {
            if (object && object->getName() == name)
            {
                return object.get();
            }
        }
        return nullptr;
    }

    const GameObject* World::findObjectByName(const std::string& name) const
    {
        for (const auto& object : objects)
        {
            if (object && object->getName() == name)
            {
                return object.get();
            }
        }
        return nullptr;
    }

    std::string World::generateUniqueName(const std::string& baseName) const
    {
        const std::string prefix = baseName.empty() ? "Object" : baseName;
        if (findObjectByName(prefix) == nullptr)
        {
            return prefix;
        }

        unsigned int suffix = 1;
        while (true)
        {
            const std::string candidate = prefix + "_" + std::to_string(suffix);
            if (findObjectByName(candidate) == nullptr)
            {
                return candidate;
            }
            ++suffix;
        }
    }

    GameObject* World::duplicateObject(std::uint64_t id)
    {
        const GameObject* source = findObjectById(id);
        if (source == nullptr)
        {
            return nullptr;
        }

        const std::string newName = generateUniqueName(source->getName());
        const std::string tag = source->getTag();
        const bool visible = source->isVisible();
        const std::uint64_t parentId = source->getParentId();
        const Transform transform = source->getTransform();
        const Material material = source->getMaterial();
        const Light light = source->getLight();
        const PhysicsBody physics = source->getPhysics();
        const AudioSource audio = source->getAudioSource();
        const std::vector<ScriptComponent> scripts = source->getScripts();
        const std::shared_ptr<Mesh> mesh = source->getMesh();

        GameObject& copy = createObject(newName);
        copy.setTag(tag);
        copy.setVisible(visible);
        copy.setParentId(parentId);
        copy.getTransform() = transform;
        copy.getTransform().position.x += 0.75f;
        copy.getMaterial() = material;
        copy.getLight() = light;
        copy.getPhysics() = physics;
        copy.getAudioSource() = audio;
        for (const auto& s : scripts)
        {
            ScriptComponent cloned = s;
            cloned.instanceId = 0;
            cloned.awakeCalled = false;
            cloned.startCalled = false;
            cloned.lastError.clear();
            copy.getScripts().push_back(std::move(cloned));
        }
        copy.setMesh(mesh);
        ++revision;
        return &copy;
    }

    bool World::isDescendantOf(std::uint64_t candidateId, std::uint64_t ancestorId) const
    {
        if (candidateId == 0 || ancestorId == 0 || candidateId == ancestorId)
        {
            return false;
        }
        const GameObject* cur = findObjectById(candidateId);
        constexpr int kMaxDepth = 64;
        int depth = 0;
        while (cur && cur->getParentId() != 0 && depth < kMaxDepth)
        {
            if (cur->getParentId() == ancestorId)
            {
                return true;
            }
            cur = findObjectById(cur->getParentId());
            ++depth;
        }
        return false;
    }

    bool World::canReparent(std::uint64_t childId, std::uint64_t newParentId) const
    {
        const GameObject* child = findObjectById(childId);
        if (!child)
        {
            return false;
        }
        if (newParentId == 0)
        {
            return true; // Unparenting to scene root is always valid
        }
        if (childId == newParentId)
        {
            return false; // Cannot parent to self
        }
        if (!isEntityAlive(newParentId))
        {
            return false; // Parent must exist and be alive
        }
        if (isDescendantOf(newParentId, childId))
        {
            return false; // Would create a circular hierarchy cycle
        }
        return true;
    }

    bool World::reparentObject(std::uint64_t childId, std::uint64_t newParentId)
    {
        if (!canReparent(childId, newParentId))
        {
            return false;
        }
        GameObject* child = findObjectById(childId);
        if (!child)
        {
            return false;
        }
        if (child->getParentId() == newParentId)
        {
            return true;
        }
        child->setParentId(newParentId);
        ++revision;
        return true;
    }

    std::vector<const GameObject*> World::getRootObjects() const
    {
        std::vector<const GameObject*> roots;
        for (const auto& obj : objects)
        {
            if (!obj) continue;
            const std::uint64_t pid = obj->getParentId();
            if (pid == 0 || !isEntityAlive(pid))
            {
                roots.push_back(obj.get());
            }
        }
        return roots;
    }

    std::vector<const GameObject*> World::getChildren(std::uint64_t parentId) const
    {
        std::vector<const GameObject*> children;
        if (parentId == 0) return children;
        for (const auto& obj : objects)
        {
            if (obj && obj->getParentId() == parentId)
            {
                children.push_back(obj.get());
            }
        }
        return children;
    }

    Mat4 World::getWorldModelMatrix(const GameObject& object) const
    {
        Mat4 result = object.getTransform().toMatrix();
        std::uint64_t currentParent = object.getParentId();

        constexpr int kMaxDepth = 32;
        int depth = 0;
        while (currentParent != 0 && depth < kMaxDepth)
        {
            const GameObject* parent = findObjectById(currentParent);
            if (parent == nullptr || parent->getId() == object.getId())
            {
                break;
            }
            result = Mat4::multiply(parent->getTransform().toMatrix(), result);
            currentParent = parent->getParentId();
            ++depth;
        }
        return result;
    }

    Vec3 World::getWorldPosition(const GameObject& object) const
    {
        const Mat4 m = getWorldModelMatrix(object);
        return Vec3(m[12], m[13], m[14]);
    }

    void World::clear()
    {
        objects.clear();
        instancedGroups.clear();
        destroyedIds.clear();
        lightingSettings = SceneLightingSettings{};
        nextObjectId = 1;
        nextInstancedGroupId = 1;
        ++revision;
    }

    void World::swap(World& other) noexcept
    {
        objects.swap(other.objects);
        instancedGroups.swap(other.instancedGroups);
        destroyedIds.swap(other.destroyedIds);
        std::swap(lightingSettings, other.lightingSettings);
        std::swap(nextObjectId, other.nextObjectId);
        std::swap(nextInstancedGroupId, other.nextInstancedGroupId);
        std::swap(revision, other.revision);
    }

    void World::cloneInto(World& target) const
    {
        World temp;
        temp.lightingSettings = lightingSettings;
        temp.destroyedIds = destroyedIds;
        temp.revision = revision;

        for (const auto& obj : objects)
        {
            if (!obj) continue;
            GameObject& copy = temp.createObject(obj->getName(), obj->getId());
            copy.setTag(obj->getTag());
            copy.setVisible(obj->isVisible());
            copy.setParentId(obj->getParentId());
            copy.getTransform() = obj->getTransform();
            copy.getMaterial() = obj->getMaterial();
            copy.getLight() = obj->getLight();
            copy.getPhysics() = obj->getPhysics();
            copy.getAudioSource() = obj->getAudioSource();
            for (const auto& s : obj->getScripts())
            {
                ScriptComponent cloned = s;
                cloned.instanceId = 0;
                cloned.awakeCalled = false;
                cloned.startCalled = false;
                cloned.lastError.clear();
                copy.getScripts().push_back(std::move(cloned));
            }
            copy.setMesh(obj->getMesh());
        }

        // Preserve retired IDs and high-water mark so cloned/restored worlds never alias destroyed IDs.
        temp.destroyedIds = destroyedIds;
        temp.nextObjectId = std::max(temp.nextObjectId, nextObjectId);
        temp.revision = revision;
        target.swap(temp);
    }

    const std::vector<std::unique_ptr<GameObject>>& World::getObjects() const { return objects; }
    std::size_t World::getObjectCount() const { return objects.size(); }
    std::uint64_t World::getNextObjectId() const noexcept { return nextObjectId; }
    SceneLightingSettings& World::getLightingSettings() noexcept { return lightingSettings; }
    const SceneLightingSettings& World::getLightingSettings() const noexcept { return lightingSettings; }

    InstancedGroup& World::createInstancedGroup(const std::string& name)
    {
        const std::uint64_t gid = nextInstancedGroupId++;
        auto grp = std::make_unique<InstancedGroup>(name, gid);
        InstancedGroup& ref = *grp;
        instancedGroups.push_back(std::move(grp));
        ++revision;
        return ref;
    }

    bool World::removeInstancedGroup(const std::string& name)
    {
        for (auto it = instancedGroups.begin(); it != instancedGroups.end(); ++it)
        {
            if (*it && (*it)->getName() == name)
            {
                instancedGroups.erase(it);
                ++revision;
                return true;
            }
        }
        return false;
    }

    InstancedGroup* World::findInstancedGroupByName(const std::string& name)
    {
        for (const auto& g : instancedGroups)
        {
            if (g && g->getName() == name) return g.get();
        }
        return nullptr;
    }

    const InstancedGroup* World::findInstancedGroupByName(const std::string& name) const
    {
        for (const auto& g : instancedGroups)
        {
            if (g && g->getName() == name) return g.get();
        }
        return nullptr;
    }

    const std::vector<std::unique_ptr<InstancedGroup>>& World::getInstancedGroups() const noexcept
    {
        return instancedGroups;
    }

    std::size_t World::getInstancedGroupCount() const noexcept
    {
        return instancedGroups.size();
    }
}
