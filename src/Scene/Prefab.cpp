#include "horizon/Scene/Prefab.hpp"

#include "horizon/Scene/SceneSerializer.hpp"

namespace horizon
{
    bool Prefab::saveObjectToFile(
        const World& world,
        std::uint64_t objectId,
        const std::filesystem::path& prefabPath,
        std::string* errorMessage
    )
    {
        const GameObject* src = world.findObjectById(objectId);
        if (!src)
        {
            if (errorMessage) *errorMessage = "Prefab source GameObject not found.";
            return false;
        }

        World temp;
        GameObject& copy = temp.createObject(src->getName());
        copy.setTag(src->getTag());
        copy.setVisible(src->isVisible());
        copy.getTransform() = src->getTransform();
        copy.getMaterial() = src->getMaterial();
        copy.getLight() = src->getLight();
        copy.getPhysics() = src->getPhysics();
        copy.getAudioSource() = src->getAudioSource();
        copy.setMesh(src->getMesh());
        for (const auto& s : src->getScripts())
        {
            ScriptComponent sc = s;
            sc.instanceId = 0;
            sc.awakeCalled = false;
            sc.startCalled = false;
            sc.lastError.clear();
            copy.getScripts().push_back(std::move(sc));
        }

        std::error_code ec;
        if (prefabPath.has_parent_path())
        {
            std::filesystem::create_directories(prefabPath.parent_path(), ec);
        }

        return SceneSerializer::save(temp, prefabPath.string(), errorMessage);
    }

    GameObject* Prefab::spawnFromFile(
        World& world,
        const std::filesystem::path& prefabPath,
        const Vec3& position,
        std::string* errorMessage
    )
    {
        World loaded;
        if (!SceneSerializer::load(prefabPath.string(), loaded, errorMessage))
        {
            return nullptr;
        }
        if (loaded.getObjectCount() == 0)
        {
            if (errorMessage) *errorMessage = "Prefab file contains no objects.";
            return nullptr;
        }

        const auto& src = *loaded.getObjects().front();
        const std::string uniqueName = world.generateUniqueName(src.getName());
        GameObject& spawned = world.createObject(uniqueName);
        spawned.setTag(src.getTag());
        spawned.setVisible(src.isVisible());
        spawned.getTransform() = src.getTransform();
        spawned.getTransform().position = position;
        spawned.getMaterial() = src.getMaterial();
        spawned.getLight() = src.getLight();
        spawned.getPhysics() = src.getPhysics();
        spawned.getAudioSource() = src.getAudioSource();
        spawned.setMesh(src.getMesh());
        for (const auto& s : src.getScripts())
        {
            ScriptComponent sc = s;
            sc.instanceId = 0;
            sc.awakeCalled = false;
            sc.startCalled = false;
            sc.lastError.clear();
            spawned.getScripts().push_back(std::move(sc));
        }
        return &spawned;
    }
}
