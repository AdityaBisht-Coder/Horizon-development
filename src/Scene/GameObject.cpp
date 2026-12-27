#include "horizon/Scene/GameObject.hpp"

#include <utility>

namespace horizon
{
    GameObject::GameObject(
        const std::string& objectName,
        std::uint64_t objectId
    )
        : name(objectName),
          id(objectId)
    {
    }

    const std::string& GameObject::getName() const
    {
        return name;
    }

    void GameObject::setName(const std::string& newName)
    {
        if (!newName.empty())
        {
            name = newName;
        }
    }

    std::uint64_t GameObject::getId() const
    {
        return id;
    }

    const std::string& GameObject::getTag() const
    {
        return tag;
    }

    void GameObject::setTag(const std::string& newTag)
    {
        tag = newTag;
    }

    bool GameObject::isVisible() const noexcept
    {
        return visible;
    }

    void GameObject::setVisible(bool isVisible) noexcept
    {
        visible = isVisible;
    }

    std::uint64_t GameObject::getParentId() const noexcept
    {
        return parentId;
    }

    void GameObject::setParentId(std::uint64_t newParentId) noexcept
    {
        if (newParentId != id)
        {
            parentId = newParentId;
        }
    }

    Transform& GameObject::getTransform()
    {
        return transform;
    }

    const Transform& GameObject::getTransform() const
    {
        return transform;
    }

    Material& GameObject::getMaterial()
    {
        return material;
    }

    const Material& GameObject::getMaterial() const
    {
        return material;
    }

    Light& GameObject::getLight()
    {
        return light;
    }

    const Light& GameObject::getLight() const
    {
        return light;
    }

    PhysicsBody& GameObject::getPhysics()
    {
        return physics;
    }

    const PhysicsBody& GameObject::getPhysics() const
    {
        return physics;
    }

    AudioSource& GameObject::getAudioSource()
    {
        return audioSource;
    }

    const AudioSource& GameObject::getAudioSource() const
    {
        return audioSource;
    }

    std::vector<ScriptComponent>& GameObject::getScripts()
    {
        return scripts;
    }

    const std::vector<ScriptComponent>& GameObject::getScripts() const
    {
        return scripts;
    }

    ScriptComponent& GameObject::addScript(const std::string& typeName)
    {
        ScriptComponent comp;
        comp.typeName = typeName;
        comp.enabled = true;
        scripts.push_back(std::move(comp));
        return scripts.back();
    }

    bool GameObject::removeScript(std::size_t index)
    {
        if (index >= scripts.size())
        {
            return false;
        }
        scripts.erase(scripts.begin() + static_cast<std::ptrdiff_t>(index));
        return true;
    }

    void GameObject::setMesh(std::shared_ptr<Mesh> newMesh)
    {
        mesh = std::move(newMesh);
    }

    std::shared_ptr<Mesh> GameObject::getMesh() const
    {
        return mesh;
    }
}
