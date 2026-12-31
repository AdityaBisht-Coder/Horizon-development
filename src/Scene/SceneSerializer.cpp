#include "horizon/Scene/SceneSerializer.hpp"

#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Assets/AssetRegistry.hpp"
#include "horizon/Assets/GltfLoader.hpp"
#include "horizon/Assets/ObjLoader.hpp"
#include "horizon/Core/Logger.hpp"
#include "horizon/Core/Version.hpp"
#include "horizon/Scene/Mesh.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <memory>
#include <sstream>
#include <string>
#include <system_error>
#include <unordered_map>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace
{
    class TemporaryFileCleanup
    {
    public:
        explicit TemporaryFileCleanup(const std::filesystem::path& filePath)
            : path(filePath)
        {
        }

        ~TemporaryFileCleanup()
        {
            if (!keepFile)
            {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        }

        void release()
        {
            keepFile = true;
        }

    private:
        std::filesystem::path path;
        bool keepFile = false;
    };

    std::filesystem::path makeTemporaryPath(const std::filesystem::path& destination)
    {
        static std::atomic<std::uint64_t> counter{ 0 };

        const auto timestamp =
            std::chrono::steady_clock::now().time_since_epoch().count();

        std::filesystem::path temporary = destination;
        temporary += ".tmp-" + std::to_string(timestamp) + "-" +
                     std::to_string(counter.fetch_add(1, std::memory_order_relaxed));
        return temporary;
    }

    bool replaceFileAtomically(
        const std::filesystem::path& temporary,
        const std::filesystem::path& destination,
        std::string& errorMessage
    )
    {
#ifdef _WIN32
        if (MoveFileExW(
                temporary.c_str(),
                destination.c_str(),
                MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        {
            return true;
        }

        const DWORD errorCode = GetLastError();
        errorMessage = "Could not replace scene file: " +
                       std::system_category().message(static_cast<int>(errorCode));
        return false;
#else
        if (std::rename(temporary.string().c_str(), destination.string().c_str()) == 0)
        {
            return true;
        }

        errorMessage = "Could not replace scene file: " +
                       std::string(std::strerror(errno));
        return false;
#endif
    }

    bool allFinite(std::initializer_list<float> values)
    {
        for (float value : values)
        {
            if (!std::isfinite(value))
            {
                return false;
            }
        }
        return true;
    }

    std::string lightTypeToString(horizon::LightType type)
    {
        return type == horizon::LightType::Directional ? "directional" : "point";
    }

    bool stringToLightType(const std::string& s, horizon::LightType& out)
    {
        if (s == "directional") { out = horizon::LightType::Directional; return true; }
        if (s == "point") { out = horizon::LightType::Point; return true; }
        return false;
    }

    std::string bodyTypeToString(horizon::BodyType type)
    {
        switch (type)
        {
        case horizon::BodyType::Static: return "static";
        case horizon::BodyType::Dynamic: return "dynamic";
        case horizon::BodyType::Kinematic: return "kinematic";
        }
        return "static";
    }

    bool stringToBodyType(const std::string& s, horizon::BodyType& out)
    {
        if (s == "static") { out = horizon::BodyType::Static; return true; }
        if (s == "dynamic") { out = horizon::BodyType::Dynamic; return true; }
        if (s == "kinematic") { out = horizon::BodyType::Kinematic; return true; }
        return false;
    }
}

namespace horizon
{
    // =============================================================
    // SAVE SCENE (HORIZON_SCENE 2)
    // =============================================================

    bool SceneSerializer::save(
        const World& world,
        const std::string& filepath,
        std::string* errorMessage,
        const std::filesystem::path& projectRoot
    )
    {
        const auto fail = [errorMessage](const std::string& message)
        {
            if (errorMessage)
            {
                *errorMessage = message;
            }
            return false;
        };

        if (filepath.empty())
        {
            return fail("Scene filepath is empty.");
        }

        const std::filesystem::path destination(filepath);
        const std::filesystem::path temporary = makeTemporaryPath(destination);
        TemporaryFileCleanup cleanup(temporary);

        std::ofstream file(temporary, std::ios::out | std::ios::trunc);
        if (!file.is_open())
        {
            return fail("Could not open temporary scene file for writing.");
        }

        file << std::setprecision(std::numeric_limits<float>::max_digits10);

        const auto& lighting = world.getLightingSettings();
        if (!allFinite({
                lighting.ambientColor.x, lighting.ambientColor.y, lighting.ambientColor.z,
                lighting.ambientIntensity }))
        {
            return fail("Scene lighting contains an invalid numeric value.");
        }

        file << "HORIZON_SCENE " << kSceneFormatVersion << "\n";
        file << "AMBIENT "
             << lighting.ambientColor.x << " "
             << lighting.ambientColor.y << " "
             << lighting.ambientColor.z << " "
             << lighting.ambientIntensity << "\n";
        file << "OBJECT_COUNT " << world.getObjectCount() << "\n\n";

        for (const auto& object : world.getObjects())
        {
            if (!object)
            {
                return fail("World contains an invalid GameObject.");
            }

            const auto& transform = object->getTransform();
            const auto& material = object->getMaterial();
            const auto& light = object->getLight();
            const auto& physics = object->getPhysics();
            const auto& audio = object->getAudioSource();

            if (!allFinite({
                    transform.position.x, transform.position.y, transform.position.z,
                    transform.rotation.x, transform.rotation.y, transform.rotation.z,
                    transform.scale.x, transform.scale.y, transform.scale.z,
                    material.color.x, material.color.y, material.color.z,
                    material.ambientStrength, material.diffuseStrength,
                    material.specularStrength, material.shininess }))
            {
                return fail("GameObject contains an invalid numeric value.");
            }

            file << "OBJECT " << object->getId() << " "
                 << std::quoted(object->getName()) << "\n";

            if (!object->getTag().empty())
            {
                file << "TAG " << std::quoted(object->getTag()) << "\n";
            }

            if (!object->isVisible())
            {
                file << "VISIBLE 0\n";
            }

            if (object->getParentId() != 0)
            {
                file << "PARENT " << object->getParentId() << "\n";
            }

            file << "POSITION "
                 << transform.position.x << " "
                 << transform.position.y << " "
                 << transform.position.z << "\n";

            file << "ROTATION "
                 << transform.rotation.x << " "
                 << transform.rotation.y << " "
                 << transform.rotation.z << "\n";

            file << "SCALE "
                 << transform.scale.x << " "
                 << transform.scale.y << " "
                 << transform.scale.z << "\n";

            file << "COLOR "
                 << material.color.x << " "
                 << material.color.y << " "
                 << material.color.z << "\n";

            file << "MATERIAL "
                 << material.ambientStrength << " "
                 << material.diffuseStrength << " "
                 << material.specularStrength << " "
                 << material.shininess << " "
                 << (material.unlit ? 1 : 0) << "\n";

            if (material.usePBR || material.metallic > 0.0f || material.emissiveIntensity > 0.0f ||
                material.emissionEnabled || material.transparent ||
                !material.albedoMap.empty() || !material.normalMap.empty() ||
                !material.metallicMap.empty() || !material.roughnessMap.empty())
            {
                file << "PBR "
                     << (material.usePBR ? 1 : 0) << " "
                     << material.metallic << " "
                     << material.roughness << " "
                     << material.ao << " "
                     << material.emissiveColor.x << " "
                     << material.emissiveColor.y << " "
                     << material.emissiveColor.z << " "
                     << material.emissiveIntensity << " "
                     << material.alpha << " "
                     << (material.transparent ? 1 : 0) << "\n";

                if (!material.albedoMap.empty() || !material.normalMap.empty() ||
                    !material.metallicMap.empty() || !material.roughnessMap.empty())
                {
                    file << "TEXTURES "
                         << std::quoted(material.albedoMap) << " "
                         << std::quoted(material.normalMap) << " "
                         << std::quoted(material.metallicMap) << " "
                         << std::quoted(material.roughnessMap) << "\n";
                }
            }

            if (material.alphaMode != AlphaMode::Opaque || material.doubleSided ||
                !material.emissiveMap.empty() || !material.occlusionMap.empty() ||
                std::fabs(material.alphaCutoff - 0.5f) > 1e-4f ||
                std::fabs(material.occlusionStrength - 1.0f) > 1e-4f)
            {
                file << "ALPHA_STATE "
                     << static_cast<int>(material.alphaMode) << " "
                     << material.alphaCutoff << " "
                     << (material.doubleSided ? 1 : 0) << " "
                     << material.occlusionStrength << "\n";
                if (!material.emissiveMap.empty() || !material.occlusionMap.empty())
                {
                    file << "EXTRA_TEXTURES "
                         << std::quoted(material.emissiveMap) << " "
                         << std::quoted(material.occlusionMap) << "\n";
                }
            }

            if (material.emissionEnabled)
            {
                file << "EMISSION_ENABLED 1\n";
            }

            if (std::fabs(material.uvScaleX - 1.0f) > 1e-5f || std::fabs(material.uvScaleY - 1.0f) > 1e-5f ||
                std::fabs(material.uvOffsetX) > 1e-5f || std::fabs(material.uvOffsetY) > 1e-5f)
            {
                file << "UV_TRANSFORM "
                     << material.uvScaleX << " " << material.uvScaleY << " "
                     << material.uvOffsetX << " " << material.uvOffsetY << "\n";
            }

            if (!material.materialAssetPath.empty())
            {
                std::string savedMatPath = PathResolver::normalizeSlashes(material.materialAssetPath);
                if (!projectRoot.empty())
                {
                    std::filesystem::path resolved;
                    std::string migrated;
                    if (PathResolver::resolveInProject(projectRoot, savedMatPath, resolved, &migrated, nullptr))
                    {
                        savedMatPath = migrated;
                    }
                }
                file << "MAT_REF " << std::quoted(savedMatPath) << "\n";
            }

            const auto mesh = object->getMesh();
            if (!mesh)
            {
                file << "MESH none\n";
            }
            else if (mesh->getType() == MeshType::CustomObj)
            {
                std::string savedPath = mesh->getAssetPath();
                std::string nodeSuffix;
                const std::size_t hashPos = savedPath.find("#node:");
                if (hashPos != std::string::npos)
                {
                    nodeSuffix = savedPath.substr(hashPos);
                    savedPath = savedPath.substr(0, hashPos);
                }
                if (!projectRoot.empty() && !savedPath.empty())
                {
                    std::filesystem::path resolved;
                    std::string migrated;
                    if (PathResolver::resolveInProject(projectRoot, savedPath, resolved, &migrated, nullptr))
                    {
                        savedPath = migrated;
                    }
                }
                file << "MESH obj " << std::quoted(savedPath + nodeSuffix) << "\n";
            }
            else
            {
                file << "MESH " << meshTypeToString(mesh->getType()) << "\n";
            }

            if (light.enabled)
            {
                if (!allFinite({
                        light.color.x, light.color.y, light.color.z,
                        light.intensity, light.range,
                        light.direction.x, light.direction.y, light.direction.z }))
                {
                    return fail("GameObject light contains an invalid numeric value.");
                }

                file << "LIGHT "
                     << lightTypeToString(light.type) << " "
                     << light.color.x << " "
                     << light.color.y << " "
                     << light.color.z << " "
                     << light.intensity << " "
                     << light.range << " "
                     << light.direction.x << " "
                     << light.direction.y << " "
                     << light.direction.z << "\n";
            }

            if (physics.enabled)
            {
                if (!allFinite({
                        physics.mass, physics.gravityScale,
                        physics.restitution, physics.friction,
                        physics.velocity.x, physics.velocity.y, physics.velocity.z,
                        physics.halfExtents.x, physics.halfExtents.y, physics.halfExtents.z }))
                {
                    return fail("GameObject physics body contains an invalid numeric value.");
                }

                file << "PHYSICS "
                     << bodyTypeToString(physics.type) << " "
                     << physics.mass << " "
                     << physics.gravityScale << " "
                     << physics.restitution << " "
                     << physics.friction << " "
                     << physics.velocity.x << " "
                     << physics.velocity.y << " "
                     << physics.velocity.z << " "
                     << physics.halfExtents.x << " "
                     << physics.halfExtents.y << " "
                     << physics.halfExtents.z << " "
                     << (physics.autoBounds ? 1 : 0) << " "
                     << (physics.isTrigger ? 1 : 0) << "\n";

                if (physics.shape != ColliderShape::Box || physics.layer != 1u ||
                    physics.mask != 0xFFFFFFFFu || physics.isCharacterController)
                {
                    const char* shapeStr =
                        physics.shape == ColliderShape::Sphere ? "sphere" :
                        (physics.shape == ColliderShape::Capsule ? "capsule" : "box");
                    file << "COLLIDER "
                         << shapeStr << " "
                         << physics.radius << " "
                         << physics.height << " "
                         << physics.layer << " "
                         << physics.mask << " "
                         << (physics.isCharacterController ? 1 : 0) << "\n";
                }
            }

            if (audio.enabled)
            {
                if (!allFinite({ audio.volume, audio.pitch }))
                {
                    return fail("GameObject audio source contains an invalid numeric value.");
                }

                file << "AUDIO "
                     << std::quoted(audio.clipName) << " "
                     << audio.volume << " "
                     << audio.pitch << " "
                     << (audio.loop ? 1 : 0) << " "
                     << (audio.playOnStart ? 1 : 0) << "\n";
            }

            for (const auto& script : object->getScripts())
            {
                if (script.typeName.empty()) continue;

                file << "SCRIPT "
                     << std::quoted(script.typeName) << " "
                     << (script.enabled ? 1 : 0) << " "
                     << script.fields.size() << "\n";

                for (const auto& field : script.fields)
                {
                    file << "SCRIPT_FIELD " << std::quoted(field.name) << " ";
                    switch (field.type)
                    {
                    case ScriptFieldType::Float:
                        if (!std::isfinite(field.floatValue))
                        {
                            return fail("Script field contains non-finite float value.");
                        }
                        file << "float " << field.floatValue << "\n";
                        break;
                    case ScriptFieldType::Int:
                        file << "int " << field.intValue << "\n";
                        break;
                    case ScriptFieldType::Bool:
                        file << "bool " << (field.boolValue ? 1 : 0) << "\n";
                        break;
                    case ScriptFieldType::String:
                        file << "string " << std::quoted(field.stringValue) << "\n";
                        break;
                    case ScriptFieldType::Vec3:
                        if (!allFinite({ field.vec3Value.x, field.vec3Value.y, field.vec3Value.z }))
                        {
                            return fail("Script field contains non-finite Vec3 value.");
                        }
                        file << "vec3 "
                             << field.vec3Value.x << " "
                             << field.vec3Value.y << " "
                             << field.vec3Value.z << "\n";
                        break;
                    }
                }
            }

            file << "END_OBJECT\n\n";

            if (!file.good())
            {
                return fail("Error while writing GameObject data.");
            }
        }

        file << "END_SCENE\n";
        file.flush();

        if (!file.good())
        {
            return fail("Failed to finish writing the scene file.");
        }

        file.close();
        if (file.fail())
        {
            return fail("Failed to close the temporary scene file.");
        }

        std::string replacementError;
        if (!replaceFileAtomically(temporary, destination, replacementError))
        {
            return fail(replacementError);
        }

        cleanup.release();

        if (errorMessage)
        {
            errorMessage->clear();
        }
        return true;
    }

    // =============================================================
    // LOAD SCENE (HORIZON_SCENE 1 & 2)
    // =============================================================

    bool SceneSerializer::load(
        const std::string& filepath,
        World& world,
        std::string* errorMessage,
        const std::filesystem::path& projectRoot,
        AssetManager* assets
    )
    {
        const auto fail = [errorMessage](const std::string& message)
        {
            if (errorMessage)
            {
                *errorMessage = message;
            }
            return false;
        };

        if (filepath.empty())
        {
            return fail("Scene filepath is empty.");
        }

        std::ifstream file(filepath);
        if (!file.is_open())
        {
            return fail("Could not open scene file for reading.");
        }

        std::string header;
        int version = 0;
        if (!(file >> header >> version))
        {
            return fail("Scene file header is missing or invalid.");
        }

        if (header != "HORIZON_SCENE")
        {
            return fail("Invalid Horizon scene file.");
        }

        if (version != 1 && version != 2)
        {
            return fail("Unsupported scene file version: " + std::to_string(version));
        }

        World loadedWorld;

        std::string token;
        if (!(file >> token))
        {
            return fail("Scene metadata is missing.");
        }

        if (version == 2 && token == "AMBIENT")
        {
            auto& lighting = loadedWorld.getLightingSettings();
            if (!(file >> lighting.ambientColor.x
                       >> lighting.ambientColor.y
                       >> lighting.ambientColor.z
                       >> lighting.ambientIntensity))
            {
                return fail("Failed to read scene AMBIENT settings.");
            }
            if (!allFinite({
                    lighting.ambientColor.x, lighting.ambientColor.y,
                    lighting.ambientColor.z, lighting.ambientIntensity }))
            {
                return fail("Scene AMBIENT contains invalid numeric values.");
            }

            if (!(file >> token))
            {
                return fail("Scene object count is missing.");
            }
        }

        if (token != "OBJECT_COUNT")
        {
            return fail("Expected OBJECT_COUNT.");
        }

        std::uint64_t objectCount = 0;
        if (!(file >> objectCount))
        {
            return fail("Scene object count value is missing.");
        }

        constexpr std::uint64_t MAX_OBJECTS = 1000000;
        if (objectCount > MAX_OBJECTS)
        {
            return fail("Scene contains too many GameObjects.");
        }

        std::unordered_map<MeshType, std::shared_ptr<Mesh>> primitiveCache;
        auto getPrimitive = [&primitiveCache](MeshType type) -> std::shared_ptr<Mesh>
        {
            auto it = primitiveCache.find(type);
            if (it != primitiveCache.end())
            {
                return it->second;
            }
            std::shared_ptr<Mesh> mesh = Mesh::createPrimitive(type);
            if (mesh)
            {
                primitiveCache[type] = mesh;
            }
            return mesh;
        };

        std::unordered_map<std::string, std::shared_ptr<Mesh>> objCache;

        for (std::uint64_t i = 0; i < objectCount; ++i)
        {
            std::uint64_t objectId = 0;
            std::string objectName;

            if (!(file >> token >> objectId >> std::quoted(objectName)))
            {
                return fail("Failed to read GameObject header.");
            }

            if (token != "OBJECT")
            {
                return fail("Expected OBJECT in scene file.");
            }

            if (objectId == 0 ||
                objectId == std::numeric_limits<std::uint64_t>::max())
            {
                return fail("Scene contains an invalid GameObject ID.");
            }

            std::string tag;
            bool visible = true;
            std::uint64_t parentId = 0;
            Vec3 position;
            Vec3 rotation;
            Vec3 scale(1.0f, 1.0f, 1.0f);
            Material material;
            Light light;
            PhysicsBody physics;
            AudioSource audio;
            std::vector<ScriptComponent> scripts;
            std::shared_ptr<Mesh> mesh;

            bool hasPosition = false;
            bool hasRotation = false;
            bool hasScale = false;
            bool hasColor = false;
            bool hasMesh = false;
            bool endedObject = false;

            while (file >> token)
            {
                if (token == "END_OBJECT")
                {
                    endedObject = true;
                    break;
                }
                else if (version == 2 && token == "TAG")
                {
                    if (!(file >> std::quoted(tag)))
                    {
                        return fail("Failed to read GameObject TAG.");
                    }
                }
                else if (version == 2 && token == "VISIBLE")
                {
                    int visFlag = 1;
                    if (!(file >> visFlag) || (visFlag != 0 && visFlag != 1))
                    {
                        return fail("Failed to read GameObject VISIBLE flag.");
                    }
                    visible = (visFlag != 0);
                }
                else if (version == 2 && token == "PARENT")
                {
                    if (!(file >> parentId))
                    {
                        return fail("Failed to read GameObject PARENT.");
                    }
                }
                else if (token == "POSITION")
                {
                    if (!(file >> position.x >> position.y >> position.z))
                    {
                        return fail("Failed to read GameObject POSITION.");
                    }
                    hasPosition = true;
                }
                else if (token == "ROTATION")
                {
                    if (!(file >> rotation.x >> rotation.y >> rotation.z))
                    {
                        return fail("Failed to read GameObject ROTATION.");
                    }
                    hasRotation = true;
                }
                else if (token == "SCALE")
                {
                    if (!(file >> scale.x >> scale.y >> scale.z))
                    {
                        return fail("Failed to read GameObject SCALE.");
                    }
                    hasScale = true;
                }
                else if (token == "COLOR")
                {
                    if (!(file >> material.color.x >> material.color.y >> material.color.z))
                    {
                        return fail("Failed to read GameObject COLOR.");
                    }
                    hasColor = true;
                }
                else if (version == 2 && token == "MATERIAL")
                {
                    int unlitFlag = 0;
                    if (!(file >> material.ambientStrength
                               >> material.diffuseStrength
                               >> material.specularStrength
                               >> material.shininess
                               >> unlitFlag))
                    {
                        return fail("Failed to read GameObject MATERIAL.");
                    }
                    if (!allFinite({
                            material.ambientStrength, material.diffuseStrength,
                            material.specularStrength, material.shininess }))
                    {
                        return fail("GameObject MATERIAL contains invalid numeric values.");
                    }
                    material.unlit = (unlitFlag != 0);
                }
                else if (version == 2 && token == "PBR")
                {
                    int pbrFlag = 1, transFlag = 0;
                    if (!(file >> pbrFlag
                               >> material.metallic >> material.roughness >> material.ao
                               >> material.emissiveColor.x >> material.emissiveColor.y >> material.emissiveColor.z
                               >> material.emissiveIntensity
                               >> material.alpha >> transFlag))
                    {
                        return fail("Failed to read GameObject PBR properties.");
                    }
                    material.usePBR = (pbrFlag != 0);
                    material.transparent = (transFlag != 0);
                }
                else if (version == 2 && token == "TEXTURES")
                {
                    if (!(file >> std::quoted(material.albedoMap)
                               >> std::quoted(material.normalMap)
                               >> std::quoted(material.metallicMap)
                               >> std::quoted(material.roughnessMap)))
                    {
                        return fail("Failed to read GameObject TEXTURES.");
                    }
                }
                else if (version == 2 && token == "ALPHA_STATE")
                {
                    int am = 0, ds = 0;
                    if (!(file >> am >> material.alphaCutoff >> ds >> material.occlusionStrength) ||
                        am < 0 || am > 2 || (ds != 0 && ds != 1) ||
                        !allFinite({ material.alphaCutoff, material.occlusionStrength }))
                    {
                        return fail("Failed to read GameObject ALPHA_STATE.");
                    }
                    material.alphaMode = static_cast<AlphaMode>(am);
                    material.doubleSided = (ds != 0);
                }
                else if (version == 2 && token == "EXTRA_TEXTURES")
                {
                    if (!(file >> std::quoted(material.emissiveMap)
                               >> std::quoted(material.occlusionMap)))
                    {
                        return fail("Failed to read GameObject EXTRA_TEXTURES.");
                    }
                }
                else if (version == 2 && token == "EMISSION_ENABLED")
                {
                    int emFlag = 0;
                    if (!(file >> emFlag) || (emFlag != 0 && emFlag != 1))
                    {
                        return fail("Failed to read GameObject EMISSION_ENABLED.");
                    }
                    material.emissionEnabled = (emFlag != 0);
                }
                else if (version == 2 && token == "UV_TRANSFORM")
                {
                    if (!(file >> material.uvScaleX >> material.uvScaleY
                               >> material.uvOffsetX >> material.uvOffsetY) ||
                        !allFinite({ material.uvScaleX, material.uvScaleY,
                                     material.uvOffsetX, material.uvOffsetY }))
                    {
                        return fail("Failed to read GameObject UV_TRANSFORM.");
                    }
                }
                else if (version == 2 && token == "MAT_REF")
                {
                    std::string matRefPath;
                    if (!(file >> std::quoted(matRefPath)))
                    {
                        return fail("Failed to read GameObject MAT_REF.");
                    }
                    material.materialAssetPath = PathResolver::normalizeSlashes(matRefPath);
                }
                else if (version == 2 && token == "COLLIDER")
                {
                    std::string shapeStr;
                    int charFlag = 0;
                    if (!(file >> shapeStr >> physics.radius >> physics.height
                               >> physics.layer >> physics.mask >> charFlag))
                    {
                        return fail("Failed to read GameObject COLLIDER.");
                    }
                    if (shapeStr == "sphere") physics.shape = ColliderShape::Sphere;
                    else if (shapeStr == "capsule") physics.shape = ColliderShape::Capsule;
                    else physics.shape = ColliderShape::Box;
                    physics.isCharacterController = (charFlag != 0);
                }
                else if (token == "MESH")
                {
                    std::string meshTypeStr;
                    if (!(file >> meshTypeStr))
                    {
                        return fail("Failed to read GameObject MESH.");
                    }

                    MeshType meshType = MeshType::None;
                    if (!stringToMeshType(meshTypeStr, meshType))
                    {
                        return fail("Unsupported mesh type: " + meshTypeStr);
                    }

                    if (version == 1 &&
                        meshType != MeshType::Cube &&
                        meshType != MeshType::None)
                    {
                        return fail("Unsupported mesh type: " + meshTypeStr);
                    }

                    if (meshType == MeshType::CustomObj)
                    {
                        std::string objPath;
                        if (!(file >> std::quoted(objPath)))
                        {
                            return fail("Failed to read custom OBJ path.");
                        }

                        auto cached = objCache.find(objPath);
                        if (cached != objCache.end())
                        {
                            mesh = cached->second;
                        }
                        else
                        {
                            std::string baseObjPath = objPath;
                            std::string nodeSuffix;
                            const std::size_t hashPos = objPath.find("#node:");
                            if (hashPos != std::string::npos)
                            {
                                baseObjPath = objPath.substr(0, hashPos);
                                nodeSuffix = objPath.substr(hashPos);
                            }

                            std::string loadPath = baseObjPath;
                            std::string storedAssetPath = baseObjPath;
                            if (!projectRoot.empty())
                            {
                                std::filesystem::path resolved;
                                std::string migrated;
                                std::string pathErr;
                                if (PathResolver::resolveInProject(projectRoot, baseObjPath, resolved, &migrated, &pathErr))
                                {
                                    loadPath = resolved.string();
                                    storedAssetPath = migrated;
                                }
                            }

                            std::string objErr;
                            if (assets != nullptr)
                            {
                                mesh = assets->loadModel(storedAssetPath + nodeSuffix, &objErr);
                            }
                            else
                            {
                                std::string ext = std::filesystem::path(loadPath).extension().string();
                                std::transform(ext.begin(), ext.end(), ext.begin(),
                                    [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
                                if (ext == ".gltf" || ext == ".glb")
                                {
                                    GltfImportData gData;
                                    if (GltfLoader::loadScene(loadPath, gData, &objErr, storedAssetPath))
                                    {
                                        if (!nodeSuffix.empty())
                                        {
                                            const std::size_t idx = static_cast<std::size_t>(std::strtoull(nodeSuffix.c_str() + 6, nullptr, 10));
                                            if (idx < gData.nodes.size()) mesh = gData.nodes[idx].mesh;
                                        }
                                        else
                                        {
                                            mesh = gData.combinedMesh;
                                        }
                                    }
                                }
                                else
                                {
                                    mesh = ObjLoader::loadFromFile(loadPath, &objErr);
                                }
                            }

                            if (!mesh)
                            {
                                // Keep scene load informative without crashing on missing asset.
                                if (assets != nullptr)
                                {
                                    Logger::instance().error(
                                        "Missing model mesh '" + storedAssetPath + "': " + objErr
                                    );
                                    mesh.reset();
                                }
                                else
                                {
                                    return fail("Failed to load model mesh '" + objPath + "': " + objErr);
                                }
                            }
                            else
                            {
                                objCache[objPath] = mesh;
                            }
                        }
                    }
                    else if (meshType != MeshType::None)
                    {
                        mesh = getPrimitive(meshType);
                        if (!mesh)
                        {
                            return fail("Failed to create primitive mesh.");
                        }
                    }
                    else
                    {
                        mesh.reset();
                    }
                    hasMesh = true;
                }
                else if (version == 2 && token == "LIGHT")
                {
                    std::string typeStr;
                    if (!(file >> typeStr
                               >> light.color.x >> light.color.y >> light.color.z
                               >> light.intensity >> light.range
                               >> light.direction.x >> light.direction.y >> light.direction.z))
                    {
                        return fail("Failed to read GameObject LIGHT.");
                    }
                    if (!stringToLightType(typeStr, light.type))
                    {
                        return fail("Invalid light type: " + typeStr);
                    }
                    if (!allFinite({
                            light.color.x, light.color.y, light.color.z,
                            light.intensity, light.range,
                            light.direction.x, light.direction.y, light.direction.z }))
                    {
                        return fail("GameObject LIGHT contains invalid numeric values.");
                    }
                    light.enabled = true;
                }
                else if (version == 2 && token == "PHYSICS")
                {
                    std::string typeStr;
                    int autoBoundsFlag = 1;
                    int triggerFlag = 0;
                    if (!(file >> typeStr
                               >> physics.mass >> physics.gravityScale
                               >> physics.restitution >> physics.friction
                               >> physics.velocity.x >> physics.velocity.y >> physics.velocity.z
                               >> physics.halfExtents.x >> physics.halfExtents.y >> physics.halfExtents.z
                               >> autoBoundsFlag >> triggerFlag))
                    {
                        return fail("Failed to read GameObject PHYSICS.");
                    }
                    if (!stringToBodyType(typeStr, physics.type))
                    {
                        return fail("Invalid physics body type: " + typeStr);
                    }
                    if (!allFinite({
                            physics.mass, physics.gravityScale,
                            physics.restitution, physics.friction,
                            physics.velocity.x, physics.velocity.y, physics.velocity.z,
                            physics.halfExtents.x, physics.halfExtents.y, physics.halfExtents.z }))
                    {
                        return fail("GameObject PHYSICS contains invalid numeric values.");
                    }
                    physics.autoBounds = (autoBoundsFlag != 0);
                    physics.isTrigger = (triggerFlag != 0);
                    physics.enabled = true;
                }
                else if (version == 2 && token == "AUDIO")
                {
                    int loopFlag = 0;
                    int playOnStartFlag = 0;
                    if (!(file >> std::quoted(audio.clipName)
                               >> audio.volume >> audio.pitch
                               >> loopFlag >> playOnStartFlag))
                    {
                        return fail("Failed to read GameObject AUDIO.");
                    }
                    if (!allFinite({ audio.volume, audio.pitch }))
                    {
                        return fail("GameObject AUDIO contains invalid numeric values.");
                    }
                    audio.loop = (loopFlag != 0);
                    audio.playOnStart = (playOnStartFlag != 0);
                    audio.enabled = true;
                }
                else if (version == 2 && token == "SCRIPT")
                {
                    ScriptComponent sc;
                    int enabledFlag = 1;
                    std::size_t fieldCount = 0;
                    if (!(file >> std::quoted(sc.typeName) >> enabledFlag >> fieldCount))
                    {
                        return fail("Failed to read GameObject SCRIPT.");
                    }
                    if (fieldCount > 256)
                    {
                        return fail("GameObject SCRIPT exceeds max serialized field count.");
                    }
                    sc.enabled = (enabledFlag != 0);

                    for (std::size_t fi = 0; fi < fieldCount; ++fi)
                    {
                        std::string fTok;
                        SerializedScriptField f;
                        std::string fType;
                        if (!(file >> fTok >> std::quoted(f.name) >> fType) || fTok != "SCRIPT_FIELD")
                        {
                            return fail("Failed to read SCRIPT_FIELD entry.");
                        }

                        if (fType == "float")
                        {
                            f.type = ScriptFieldType::Float;
                            if (!(file >> f.floatValue) || !std::isfinite(f.floatValue))
                                return fail("Invalid float SCRIPT_FIELD value.");
                        }
                        else if (fType == "int")
                        {
                            f.type = ScriptFieldType::Int;
                            if (!(file >> f.intValue))
                                return fail("Invalid int SCRIPT_FIELD value.");
                        }
                        else if (fType == "bool")
                        {
                            f.type = ScriptFieldType::Bool;
                            int bv = 0;
                            if (!(file >> bv) || (bv != 0 && bv != 1))
                                return fail("Invalid bool SCRIPT_FIELD value.");
                            f.boolValue = (bv != 0);
                        }
                        else if (fType == "string")
                        {
                            f.type = ScriptFieldType::String;
                            if (!(file >> std::quoted(f.stringValue)))
                                return fail("Invalid string SCRIPT_FIELD value.");
                        }
                        else if (fType == "vec3")
                        {
                            f.type = ScriptFieldType::Vec3;
                            if (!(file >> f.vec3Value.x >> f.vec3Value.y >> f.vec3Value.z) ||
                                !allFinite({ f.vec3Value.x, f.vec3Value.y, f.vec3Value.z }))
                            {
                                return fail("Invalid vec3 SCRIPT_FIELD value.");
                            }
                        }
                        else
                        {
                            return fail("Unsupported SCRIPT_FIELD type: " + fType);
                        }

                        sc.fields.push_back(std::move(f));
                    }

                    scripts.push_back(std::move(sc));
                }
                else
                {
                    return fail("Unexpected token in GameObject record: " + token);
                }
            }

            if (!endedObject)
            {
                return fail("GameObject END_OBJECT is missing.");
            }

            if (!hasPosition || !hasRotation || !hasScale || !hasColor || !hasMesh)
            {
                return fail("GameObject is missing required transform, color, or mesh fields.");
            }

            if (!allFinite({
                    position.x, position.y, position.z,
                    rotation.x, rotation.y, rotation.z,
                    scale.x, scale.y, scale.z,
                    material.color.x, material.color.y, material.color.z }))
            {
                return fail("Scene contains invalid numeric values.");
            }

            try
            {
                GameObject& object = loadedWorld.createObject(objectName, objectId);
                object.setTag(tag);
                object.setVisible(visible);
                object.setParentId(parentId);
                object.getTransform().position = position;
                object.getTransform().rotation = rotation;
                object.getTransform().scale = scale;

                // Resolve reusable .hmat reference if present; preserve inline fallback on error.
                if (!material.materialAssetPath.empty())
                {
                    std::shared_ptr<MaterialAsset> resolvedMat;
                    std::string matErr;
                    if (assets != nullptr)
                    {
                        resolvedMat = assets->getMaterialAsset(material.materialAssetPath);
                        if (!resolvedMat)
                        {
                            resolvedMat = assets->loadMaterialAsset(material.materialAssetPath, &matErr);
                        }
                    }
                    else
                    {
                        std::filesystem::path matAbs(material.materialAssetPath);
                        std::string migrated = material.materialAssetPath;
                        if (!projectRoot.empty())
                        {
                            PathResolver::resolveInProject(projectRoot, material.materialAssetPath, matAbs, &migrated, &matErr);
                        }
                        auto tmpMat = std::make_shared<MaterialAsset>();
                        if (tmpMat->loadFromFile(matAbs, projectRoot, &matErr))
                        {
                            tmpMat->relativePath = migrated;
                            resolvedMat = tmpMat;
                        }
                    }

                    if (resolvedMat)
                    {
                        resolvedMat->applyTo(material, material.materialAssetPath);
                    }
                    else
                    {
                        Logger::instance().warn(
                            "Missing or invalid material asset '" + material.materialAssetPath +
                            "' on object '" + objectName + "' (using inline fallback): " + matErr
                        );
                    }
                }

                object.getMaterial() = material;
                object.getLight() = light;
                object.getPhysics() = physics;
                object.getAudioSource() = audio;
                for (auto& sc : scripts)
                {
                    object.getScripts().push_back(std::move(sc));
                }
                object.setMesh(mesh);
            }
            catch (const std::exception& exception)
            {
                return fail(std::string("Failed to create GameObject: ") + exception.what());
            }
            catch (...)
            {
                return fail("Unknown error while creating GameObject.");
            }
        }

        if (!(file >> token))
        {
            return fail("END_SCENE is missing.");
        }

        if (token != "END_SCENE")
        {
            return fail("Expected END_SCENE.");
        }

        std::string extraToken;
        if (file >> extraToken)
        {
            return fail("Unexpected data after END_SCENE.");
        }

        if (file.bad())
        {
            return fail("Error occurred while reading scene file.");
        }

        world.swap(loadedWorld);

        if (errorMessage)
        {
            errorMessage->clear();
        }
        return true;
    }
}
