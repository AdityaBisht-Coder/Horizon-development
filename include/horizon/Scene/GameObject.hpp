/**
 * @file GameObject.hpp
 * @brief Scene entity holding unique ID, hierarchy parent, and attached components.
 */
#pragma once

#include "horizon/Scene/AudioSource.hpp"
#include "horizon/Scene/Light.hpp"
#include "horizon/Scene/Material.hpp"
#include "horizon/Scene/Mesh.hpp"
#include "horizon/Scene/PhysicsBody.hpp"
#include "horizon/Scene/ScriptComponent.hpp"
#include "horizon/Scene/Transform.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace horizon
{
    /// @brief Public class GameObject declared in GameObject.hpp.
    class GameObject
    {
    public:
        GameObject(
            const std::string& name,
            std::uint64_t id
        );

        const std::string& getName() const;
        void setName(const std::string& newName);

        std::uint64_t getId() const;

        const std::string& getTag() const;
        void setTag(const std::string& newTag);

        bool isVisible() const noexcept;
        void setVisible(bool isVisible) noexcept;

        std::uint64_t getParentId() const noexcept;
        void setParentId(std::uint64_t newParentId) noexcept;

        Transform& getTransform();
        const Transform& getTransform() const;

        Material& getMaterial();
        const Material& getMaterial() const;

        Light& getLight();
        const Light& getLight() const;

        PhysicsBody& getPhysics();
        const PhysicsBody& getPhysics() const;

        AudioSource& getAudioSource();
        const AudioSource& getAudioSource() const;

        std::vector<ScriptComponent>& getScripts();
        const std::vector<ScriptComponent>& getScripts() const;
        ScriptComponent& addScript(const std::string& typeName);
        bool removeScript(std::size_t index);

        void setMesh(std::shared_ptr<Mesh> mesh);
        std::shared_ptr<Mesh> getMesh() const;

    private:
        std::string name;
        std::uint64_t id;
        std::string tag;
        bool visible = true;
        std::uint64_t parentId = 0;

        Transform transform;
        Material material;
        Light light;
        PhysicsBody physics;
        AudioSource audioSource;
        std::vector<ScriptComponent> scripts;

        std::shared_ptr<Mesh> mesh;
    };
}
