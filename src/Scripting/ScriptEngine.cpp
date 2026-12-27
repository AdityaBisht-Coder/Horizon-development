#include "horizon/Scripting/ScriptEngine.hpp"

#include "horizon/Core/Logger.hpp"
#include "horizon/Core/Version.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace horizon
{
    ScriptEngine::ScriptCallbackContext ScriptEngine::callbackCtx{};

    namespace
    {
        std::int32_t copyStringToBuffer(const std::string& src, char* dst, std::int32_t dstSize)
        {
            if (!dst || dstSize <= 0) return 0;
            const std::size_t maxCopy = static_cast<std::size_t>(dstSize - 1);
            const std::size_t n = std::min(src.size(), maxCopy);
            if (n > 0) std::memcpy(dst, src.data(), n);
            dst[n] = '\0';
            return static_cast<std::int32_t>(n);
        }
    }

    ScriptEngine::~ScriptEngine()
    {
        shutdown();
    }

    HorizonNativeApi ScriptEngine::buildNativeApi()
    {
        HorizonNativeApi api{};
        api.abiVersion = kScriptingAbiVersion;

        api.logInfo = [](const char* msg) {
            if (msg) Logger::instance().info(std::string("[C#] ") + msg);
        };
        api.logWarning = [](const char* msg) {
            if (msg) Logger::instance().warn(std::string("[C#] ") + msg);
        };
        api.logError = [](const char* msg) {
            if (msg) Logger::instance().error(std::string("[C#] ") + msg);
        };

        api.entityExists = [](std::uint64_t id) -> std::uint8_t {
            return (callbackCtx.world && callbackCtx.world->isEntityAlive(id)) ? 1 : 0;
        };
        api.findEntityByName = [](const char* name) -> std::uint64_t {
            if (!callbackCtx.world || !name) return 0;
            const GameObject* obj = callbackCtx.world->findObjectByName(name);
            return obj ? obj->getId() : 0;
        };
        api.findEntityByTag = [](const char* tag) -> std::uint64_t {
            if (!callbackCtx.world || !tag) return 0;
            for (const auto& obj : callbackCtx.world->getObjects())
            {
                if (obj && obj->getTag() == tag) return obj->getId();
            }
            return 0;
        };
        api.findEntitiesByTag = [](const char* tag, std::uint64_t* outIds, std::int32_t maxCount) -> std::int32_t {
            if (!callbackCtx.world || !tag || !outIds || maxCount <= 0) return 0;
            std::int32_t count = 0;
            for (const auto& obj : callbackCtx.world->getObjects())
            {
                if (obj && obj->getTag() == tag && count < maxCount)
                {
                    outIds[count++] = obj->getId();
                }
            }
            return count;
        };
        api.createEntity = [](const char* name) -> std::uint64_t {
            if (!callbackCtx.world) return 0;
            return callbackCtx.world->createObject(name ? name : "Object").getId();
        };
        api.destroyEntity = [](std::uint64_t id) -> std::uint8_t {
            if (!callbackCtx.world || !callbackCtx.world->isEntityAlive(id)) return 0;
            return callbackCtx.world->removeObject(id) ? 1 : 0;
        };
        api.getEntityCount = []() -> std::int32_t {
            return callbackCtx.world ? static_cast<std::int32_t>(callbackCtx.world->getObjectCount()) : 0;
        };

        api.getEntityName = [](std::uint64_t id, char* buf, std::int32_t size) -> std::int32_t {
            if (!callbackCtx.world || !callbackCtx.world->isEntityAlive(id)) return 0;
            const GameObject* obj = callbackCtx.world->findObjectById(id);
            return obj ? copyStringToBuffer(obj->getName(), buf, size) : 0;
        };
        api.setEntityName = [](std::uint64_t id, const char* name) -> std::uint8_t {
            if (!callbackCtx.world || !name || !callbackCtx.world->isEntityAlive(id)) return 0;
            GameObject* obj = callbackCtx.world->findObjectById(id);
            if (!obj) return 0;
            obj->setName(name);
            callbackCtx.world->markModified();
            return 1;
        };
        api.getEntityTag = [](std::uint64_t id, char* buf, std::int32_t size) -> std::int32_t {
            if (!callbackCtx.world || !callbackCtx.world->isEntityAlive(id)) return 0;
            const GameObject* obj = callbackCtx.world->findObjectById(id);
            return obj ? copyStringToBuffer(obj->getTag(), buf, size) : 0;
        };
        api.setEntityTag = [](std::uint64_t id, const char* tag) -> std::uint8_t {
            if (!callbackCtx.world || !tag || !callbackCtx.world->isEntityAlive(id)) return 0;
            GameObject* obj = callbackCtx.world->findObjectById(id);
            if (!obj) return 0;
            obj->setTag(tag);
            callbackCtx.world->markModified();
            return 1;
        };
        api.getEntityVisible = [](std::uint64_t id) -> std::uint8_t {
            if (!callbackCtx.world || !callbackCtx.world->isEntityAlive(id)) return 0;
            const GameObject* obj = callbackCtx.world->findObjectById(id);
            return (obj && obj->isVisible()) ? 1 : 0;
        };
        api.setEntityVisible = [](std::uint64_t id, std::uint8_t visible) -> std::uint8_t {
            if (!callbackCtx.world || !callbackCtx.world->isEntityAlive(id)) return 0;
            GameObject* obj = callbackCtx.world->findObjectById(id);
            if (!obj) return 0;
            obj->setVisible(visible != 0);
            callbackCtx.world->markModified();
            return 1;
        };

        api.getPosition = [](std::uint64_t id, ScriptVec3* out) -> std::uint8_t {
            if (!callbackCtx.world || !out || !callbackCtx.world->isEntityAlive(id)) return 0;
            const GameObject* obj = callbackCtx.world->findObjectById(id);
            if (!obj) return 0;
            const Vec3& p = obj->getTransform().position;
            *out = ScriptVec3{ p.x, p.y, p.z };
            return 1;
        };
        api.setPosition = [](std::uint64_t id, ScriptVec3 v) -> std::uint8_t {
            if (!callbackCtx.world || !callbackCtx.world->isEntityAlive(id)) return 0;
            GameObject* obj = callbackCtx.world->findObjectById(id);
            if (!obj) return 0;
            obj->getTransform().position = Vec3(v.x, v.y, v.z);
            return 1;
        };
        api.getRotation = [](std::uint64_t id, ScriptVec3* out) -> std::uint8_t {
            if (!callbackCtx.world || !out || !callbackCtx.world->isEntityAlive(id)) return 0;
            const GameObject* obj = callbackCtx.world->findObjectById(id);
            if (!obj) return 0;
            const Vec3& r = obj->getTransform().rotation;
            *out = ScriptVec3{ r.x, r.y, r.z };
            return 1;
        };
        api.setRotation = [](std::uint64_t id, ScriptVec3 v) -> std::uint8_t {
            if (!callbackCtx.world || !callbackCtx.world->isEntityAlive(id)) return 0;
            GameObject* obj = callbackCtx.world->findObjectById(id);
            if (!obj) return 0;
            obj->getTransform().rotation = Vec3(v.x, v.y, v.z);
            return 1;
        };
        api.getScale = [](std::uint64_t id, ScriptVec3* out) -> std::uint8_t {
            if (!callbackCtx.world || !out || !callbackCtx.world->isEntityAlive(id)) return 0;
            const GameObject* obj = callbackCtx.world->findObjectById(id);
            if (!obj) return 0;
            const Vec3& s = obj->getTransform().scale;
            *out = ScriptVec3{ s.x, s.y, s.z };
            return 1;
        };
        api.setScale = [](std::uint64_t id, ScriptVec3 v) -> std::uint8_t {
            if (!callbackCtx.world || !callbackCtx.world->isEntityAlive(id)) return 0;
            GameObject* obj = callbackCtx.world->findObjectById(id);
            if (!obj) return 0;
            obj->getTransform().scale = Vec3(v.x, v.y, v.z);
            return 1;
        };

        api.getMaterialColor = [](std::uint64_t id, ScriptVec3* out) -> std::uint8_t {
            if (!callbackCtx.world || !out || !callbackCtx.world->isEntityAlive(id)) return 0;
            const GameObject* obj = callbackCtx.world->findObjectById(id);
            if (!obj) return 0;
            const Vec3& c = obj->getMaterial().color;
            *out = ScriptVec3{ c.x, c.y, c.z };
            return 1;
        };
        api.setMaterialColor = [](std::uint64_t id, ScriptVec3 v) -> std::uint8_t {
            if (!callbackCtx.world || !callbackCtx.world->isEntityAlive(id)) return 0;
            GameObject* obj = callbackCtx.world->findObjectById(id);
            if (!obj) return 0;
            obj->getMaterial().color = Vec3(v.x, v.y, v.z);
            return 1;
        };

        api.getVelocity = [](std::uint64_t id, ScriptVec3* out) -> std::uint8_t {
            if (!callbackCtx.world || !out || !callbackCtx.world->isEntityAlive(id)) return 0;
            const GameObject* obj = callbackCtx.world->findObjectById(id);
            if (!obj) return 0;
            const Vec3& v = obj->getPhysics().velocity;
            *out = ScriptVec3{ v.x, v.y, v.z };
            return 1;
        };
        api.setVelocity = [](std::uint64_t id, ScriptVec3 v) -> std::uint8_t {
            if (!callbackCtx.world || !callbackCtx.world->isEntityAlive(id)) return 0;
            GameObject* obj = callbackCtx.world->findObjectById(id);
            if (!obj) return 0;
            obj->getPhysics().velocity = Vec3(v.x, v.y, v.z);
            return 1;
        };
        api.isGrounded = [](std::uint64_t id) -> std::uint8_t {
            if (!callbackCtx.world || !callbackCtx.world->isEntityAlive(id)) return 0;
            const GameObject* obj = callbackCtx.world->findObjectById(id);
            return (obj && obj->getPhysics().isGrounded) ? 1 : 0;
        };

        api.getKey = [](std::int32_t key) -> std::uint8_t {
            return (callbackCtx.input && callbackCtx.input->getKey(key)) ? 1 : 0;
        };
        api.getKeyDown = [](std::int32_t key) -> std::uint8_t {
            return (callbackCtx.input && callbackCtx.input->getKeyDown(key)) ? 1 : 0;
        };
        api.getKeyUp = [](std::int32_t key) -> std::uint8_t {
            return (callbackCtx.input && callbackCtx.input->getKeyUp(key)) ? 1 : 0;
        };

        api.getDeltaTime = []() -> float {
            return callbackCtx.engine ? callbackCtx.engine->getDeltaTime() : 0.0f;
        };
        api.getFixedDeltaTime = []() -> float {
            return callbackCtx.engine ? callbackCtx.engine->getFixedDeltaTime() : (1.0f / 60.0f);
        };
        api.getElapsedTime = []() -> float {
            return callbackCtx.engine ? callbackCtx.engine->getElapsedTime() : 0.0f;
        };
        api.getFrameCount = []() -> std::int32_t {
            return callbackCtx.engine ? callbackCtx.engine->getFrameCount() : 0;
        };

        api.playAudio = [](const char* clip, float vol) -> std::uint8_t {
            if (!callbackCtx.audio || !clip) return 0;
            return callbackCtx.audio->playClip(clip, vol, AudioChannel::SFX) ? 1 : 0;
        };
        api.playAudioChannel = [](const char* clip, float vol, std::int32_t ch) -> std::uint8_t {
            if (!callbackCtx.audio || !clip) return 0;
            const auto channel = (ch >= 0 && ch <= 2) ? static_cast<AudioChannel>(ch) : AudioChannel::SFX;
            return callbackCtx.audio->playClip(clip, vol, channel) ? 1 : 0;
        };
        api.getMaterialMetallic = [](std::uint64_t id, float* outVal) -> std::uint8_t {
            if (!callbackCtx.world || !outVal || !callbackCtx.world->isEntityAlive(id)) return 0;
            const GameObject* obj = callbackCtx.world->findObjectById(id);
            if (!obj) return 0;
            *outVal = obj->getMaterial().metallic;
            return 1;
        };
        api.setMaterialMetallic = [](std::uint64_t id, float val) -> std::uint8_t {
            if (!callbackCtx.world || !callbackCtx.world->isEntityAlive(id)) return 0;
            GameObject* obj = callbackCtx.world->findObjectById(id);
            if (!obj) return 0;
            obj->getMaterial().metallic = std::clamp(val, 0.0f, 1.0f);
            return 1;
        };
        api.getMaterialRoughness = [](std::uint64_t id, float* outVal) -> std::uint8_t {
            if (!callbackCtx.world || !outVal || !callbackCtx.world->isEntityAlive(id)) return 0;
            const GameObject* obj = callbackCtx.world->findObjectById(id);
            if (!obj) return 0;
            *outVal = obj->getMaterial().roughness;
            return 1;
        };
        api.setMaterialRoughness = [](std::uint64_t id, float val) -> std::uint8_t {
            if (!callbackCtx.world || !callbackCtx.world->isEntityAlive(id)) return 0;
            GameObject* obj = callbackCtx.world->findObjectById(id);
            if (!obj) return 0;
            obj->getMaterial().roughness = std::clamp(val, 0.05f, 1.0f);
            return 1;
        };
        api.raycast = [](
            ScriptVec3 origin, ScriptVec3 direction, float maxDist,
            std::uint64_t ignoreId, std::uint32_t layerMask,
            std::uint64_t* outEntityId, float* outDist, ScriptVec3* outPoint
        ) -> std::uint8_t {
            if (!callbackCtx.world) return 0;
            PhysicsWorld tempPhys;
            RaycastHit hit;
            if (!tempPhys.raycast(
                    *callbackCtx.world,
                    Ray(Vec3(origin.x, origin.y, origin.z), Vec3(direction.x, direction.y, direction.z)),
                    hit, ignoreId, maxDist, layerMask))
            {
                return 0;
            }
            if (outEntityId) *outEntityId = hit.objectId;
            if (outDist) *outDist = hit.distance;
            if (outPoint) *outPoint = ScriptVec3{ hit.point.x, hit.point.y, hit.point.z };
            return 1;
        };

        return api;
    }

    std::filesystem::path ScriptEngine::findManagedFile(const std::string& relativeName)
    {
        std::error_code ec;
        const std::filesystem::path candidates[] = {
            std::filesystem::current_path() / relativeName,
            std::filesystem::current_path() / "managed" / relativeName,
            std::filesystem::current_path() / "out" / "build" / "managed" / relativeName,
            std::filesystem::current_path() / "build" / "managed" / relativeName
        };
        for (const auto& c : candidates)
        {
            if (std::filesystem::exists(c, ec))
            {
                return std::filesystem::weakly_canonical(c, ec);
            }
        }
        return {};
    }

    bool ScriptEngine::initialize(
        const std::filesystem::path& runtimeConfigPath,
        const std::filesystem::path& runtimeAssemblyPath,
        std::string* errorMessage
    )
    {
        if (initialized)
        {
            return true;
        }

        if (!host.initialize(runtimeConfigPath, runtimeAssemblyPath, errorMessage))
        {
            return false;
        }

        callbackCtx.engine = this;
        const HorizonNativeApi api = buildNativeApi();
        if (host.getFunctions().initialize(&api) == 0)
        {
            if (errorMessage) *errorMessage = "Horizon.Runtime.ScriptHost.Initialize rejected native API.";
            return false;
        }

        initialized = true;
        Logger::instance().info(
            "C# Scripting Runtime initialized (.NET " + getRuntimeVersion() + ")."
        );
        return true;
    }

    void ScriptEngine::shutdown()
    {
        if (!initialized)
        {
            return;
        }
        unloadAssembly();
        if (callbackCtx.engine == this) callbackCtx = ScriptCallbackContext{};
        initialized = false;
    }

    bool ScriptEngine::isInitialized() const noexcept { return initialized; }

    std::string ScriptEngine::getRuntimeVersion() const
    {
        if (!initialized || !host.getFunctions().getRuntimeVersion)
        {
            return {};
        }
        char buf[64]{};
        host.getFunctions().getRuntimeVersion(buf, sizeof(buf));
        return buf;
    }

    bool ScriptEngine::loadAssembly(
        const std::filesystem::path& dllPath,
        std::string* errorMessage
    )
    {
        if (!initialized)
        {
            if (errorMessage) *errorMessage = "ScriptEngine is not initialized.";
            return false;
        }

        const std::string utf8 = dllPath.string();
        if (host.getFunctions().loadScriptAssembly(utf8.c_str()) == 0)
        {
            // Keep assemblyLoaded unchanged when a hot-reload fails so active scripts keep running.
            if (errorMessage) *errorMessage = getLastError();
            return false;
        }

        loadedAssemblyPath = dllPath;
        assemblyLoaded = true;
        Logger::instance().info("Loaded C# script assembly: " + dllPath.filename().string());
        if (errorMessage) errorMessage->clear();
        return true;
    }

    void ScriptEngine::unloadAssembly()
    {
        if (!initialized || !host.getFunctions().unloadScriptAssembly) return;
        host.getFunctions().unloadScriptAssembly();
        assemblyLoaded = false;
    }

    bool ScriptEngine::isAssemblyLoaded() const noexcept { return assemblyLoaded; }
    const std::filesystem::path& ScriptEngine::getLoadedAssemblyPath() const noexcept { return loadedAssemblyPath; }

    bool ScriptEngine::reloadAssembly(World& world, std::string* errorMessage)
    {
        if (loadedAssemblyPath.empty())
        {
            if (errorMessage) *errorMessage = "No script assembly loaded to reload.";
            return false;
        }

        // Preserve live field values BEFORE attempting reload.
        for (const auto& obj : world.getObjects())
        {
            if (!obj) continue;
            for (auto& comp : obj->getScripts())
            {
                if (comp.instanceId != 0)
                {
                    reflectFieldsIntoComponent(comp);
                }
            }
        }

        // ScriptHost.LoadScriptAssembly validates the new DLL BEFORE unloading the working ALC!
        // If loading fails, keep existing live scripts running untouched.
        if (!loadAssembly(loadedAssemblyPath, errorMessage))
        {
            return false;
        }

        // Clear stale native instance handles (managed side already called OnDestroy during swap).
        for (const auto& obj : world.getObjects())
        {
            if (!obj) continue;
            for (auto& comp : obj->getScripts())
            {
                comp.instanceId = 0;
                comp.awakeCalled = false;
                comp.startCalled = false;
            }
        }

        startScripts(world);
        Logger::instance().info("C# scripts hot-reloaded successfully.");
        return true;
    }

    std::vector<std::string> ScriptEngine::getAvailableScriptTypes() const
    {
        std::vector<std::string> result;
        if (!initialized || !assemblyLoaded) return result;
        const int count = host.getFunctions().getScriptTypeCount();
        char buf[256]{};
        for (int i = 0; i < count; ++i)
        {
            if (host.getFunctions().getScriptTypeName(i, buf, sizeof(buf)) > 0)
            {
                result.emplace_back(buf);
            }
        }
        std::sort(result.begin(), result.end());
        return result;
    }

    void ScriptEngine::bindContext(
        World* world,
        AudioEngine* audio,
        const ScriptInputSnapshot* input
    ) noexcept
    {
        callbackCtx.engine = this;
        callbackCtx.world = world;
        callbackCtx.audio = audio;
        callbackCtx.input = input;
    }

    bool ScriptEngine::instantiateForObject(GameObject& obj, ScriptComponent& comp)
    {
        if (!initialized || !assemblyLoaded || comp.typeName.empty())
        {
            return false;
        }

        const std::uint64_t inst = host.getFunctions().createInstance(obj.getId(), comp.typeName.c_str());
        if (inst == 0)
        {
            comp.lastError = getLastError();
            return false;
        }

        comp.instanceId = inst;
        comp.awakeCalled = false;
        comp.startCalled = false;
        comp.lastError.clear();

        // Apply any saved/edited field overrides, then sync full field metadata.
        applyComponentFieldsToManaged(comp);
        reflectFieldsIntoComponent(comp);
        return true;
    }

    void ScriptEngine::startScripts(World& world)
    {
        if (!initialized || !assemblyLoaded) return;
        callbackCtx.engine = this;
        callbackCtx.world = &world;
        elapsedTime = 0.0f;
        frameCount = 0;

        // Pass 1: Instantiate & restore serialized fields for all objects.
        for (const auto& obj : world.getObjects())
        {
            if (!obj) continue;
            for (auto& comp : obj->getScripts())
            {
                if (!comp.enabled) continue;
                if (comp.instanceId == 0)
                {
                    instantiateForObject(*obj, comp);
                }
            }
        }

        // Pass 2: Awake on all instances.
        for (const auto& obj : world.getObjects())
        {
            if (!obj) continue;
            for (auto& comp : obj->getScripts())
            {
                if (comp.enabled && comp.instanceId != 0 && !comp.awakeCalled)
                {
                    host.getFunctions().invokeAwake(comp.instanceId);
                    comp.awakeCalled = true;
                }
            }
        }

        // Pass 3: Start on all instances.
        for (const auto& obj : world.getObjects())
        {
            if (!obj) continue;
            for (auto& comp : obj->getScripts())
            {
                if (comp.enabled && comp.instanceId != 0 && !comp.startCalled)
                {
                    host.getFunctions().invokeStart(comp.instanceId);
                    comp.startCalled = true;
                }
            }
        }
    }

    void ScriptEngine::stopScripts(World& world)
    {
        if (!initialized) return;
        for (const auto& obj : world.getObjects())
        {
            if (!obj) continue;
            for (auto& comp : obj->getScripts())
            {
                if (comp.instanceId != 0)
                {
                    host.getFunctions().destroyInstance(comp.instanceId);
                    comp.instanceId = 0;
                    comp.awakeCalled = false;
                    comp.startCalled = false;
                }
            }
        }
    }

    void ScriptEngine::updateScripts(World& world, float deltaTime)
    {
        if (!initialized || !assemblyLoaded) return;
        callbackCtx.engine = this;
        callbackCtx.world = &world;
        currentDeltaTime = deltaTime;
        elapsedTime += deltaTime;
        ++frameCount;

        for (const auto& obj : world.getObjects())
        {
            if (!obj) continue;
            for (auto& comp : obj->getScripts())
            {
                if (!comp.enabled) continue;
                if (comp.instanceId == 0)
                {
                    if (instantiateForObject(*obj, comp))
                    {
                        host.getFunctions().invokeAwake(comp.instanceId);
                        comp.awakeCalled = true;
                        host.getFunctions().invokeStart(comp.instanceId);
                        comp.startCalled = true;
                    }
                }
                if (comp.instanceId != 0)
                {
                    host.getFunctions().invokeUpdate(comp.instanceId, deltaTime);
                }
            }
        }
    }

    void ScriptEngine::fixedUpdateScripts(World& world, float fixedDt)
    {
        if (!initialized || !assemblyLoaded) return;
        callbackCtx.engine = this;
        callbackCtx.world = &world;
        currentFixedDeltaTime = fixedDt;

        for (const auto& obj : world.getObjects())
        {
            if (!obj) continue;
            for (auto& comp : obj->getScripts())
            {
                if (comp.enabled && comp.instanceId != 0)
                {
                    host.getFunctions().invokeFixedUpdate(comp.instanceId, fixedDt);
                }
            }
        }
    }

    void ScriptEngine::dispatchPhysicsEvents(
        World& world,
        const std::vector<CollisionEvent>& events
    )
    {
        if (!initialized || !assemblyLoaded || events.empty()) return;
        callbackCtx.engine = this;
        callbackCtx.world = &world;

        for (const auto& ev : events)
        {
            GameObject* a = world.findObjectById(ev.bodyA);
            GameObject* b = world.findObjectById(ev.bodyB);
            if (!a || !b) continue;

            for (auto& comp : a->getScripts())
            {
                if (comp.enabled && comp.instanceId != 0)
                {
                    if (ev.isTrigger) host.getFunctions().invokeOnTrigger(comp.instanceId, ev.bodyB);
                    else host.getFunctions().invokeOnCollision(comp.instanceId, ev.bodyB);
                }
            }
            for (auto& comp : b->getScripts())
            {
                if (comp.enabled && comp.instanceId != 0)
                {
                    if (ev.isTrigger) host.getFunctions().invokeOnTrigger(comp.instanceId, ev.bodyA);
                    else host.getFunctions().invokeOnCollision(comp.instanceId, ev.bodyA);
                }
            }
        }
    }

    void ScriptEngine::reflectFieldsIntoComponent(ScriptComponent& component)
    {
        if (!initialized || component.instanceId == 0) return;

        const auto& fn = host.getFunctions();
        const int count = fn.getFieldCount(component.instanceId);
        std::vector<SerializedScriptField> refreshed;
        refreshed.reserve(static_cast<std::size_t>(std::max(0, count)));

        for (int i = 0; i < count; ++i)
        {
            ScriptFieldInfo info{};
            if (fn.getFieldInfo(component.instanceId, i, &info) == 0) continue;

            SerializedScriptField field;
            field.name = info.name;
            field.type = static_cast<ScriptFieldType>(info.type);

            switch (field.type)
            {
            case ScriptFieldType::Float:
                fn.getFieldFloat(component.instanceId, info.name, &field.floatValue);
                break;
            case ScriptFieldType::Int:
                fn.getFieldInt(component.instanceId, info.name, &field.intValue);
                break;
            case ScriptFieldType::Bool:
            {
                std::uint8_t v = 0;
                fn.getFieldBool(component.instanceId, info.name, &v);
                field.boolValue = (v != 0);
                break;
            }
            case ScriptFieldType::String:
            {
                char buf[512]{};
                fn.getFieldString(component.instanceId, info.name, buf, sizeof(buf));
                field.stringValue = buf;
                break;
            }
            case ScriptFieldType::Vec3:
            {
                ScriptVec3 v{};
                fn.getFieldVec3(component.instanceId, info.name, &v);
                field.vec3Value = Vec3(v.x, v.y, v.z);
                break;
            }
            }
            refreshed.push_back(std::move(field));
        }

        component.fields = std::move(refreshed);
    }

    void ScriptEngine::applyComponentFieldsToManaged(const ScriptComponent& component)
    {
        if (!initialized || component.instanceId == 0) return;

        const auto& fn = host.getFunctions();
        for (const auto& f : component.fields)
        {
            switch (f.type)
            {
            case ScriptFieldType::Float:
                fn.setFieldFloat(component.instanceId, f.name.c_str(), f.floatValue);
                break;
            case ScriptFieldType::Int:
                fn.setFieldInt(component.instanceId, f.name.c_str(), f.intValue);
                break;
            case ScriptFieldType::Bool:
                fn.setFieldBool(component.instanceId, f.name.c_str(), f.boolValue ? 1 : 0);
                break;
            case ScriptFieldType::String:
                fn.setFieldString(component.instanceId, f.name.c_str(), f.stringValue.c_str());
                break;
            case ScriptFieldType::Vec3:
                fn.setFieldVec3(component.instanceId, f.name.c_str(), ScriptVec3{ f.vec3Value.x, f.vec3Value.y, f.vec3Value.z });
                break;
            }
        }
    }

    std::string ScriptEngine::getLastError() const
    {
        if (!initialized || !host.getFunctions().getLastError) return {};
        char buf[1024]{};
        host.getFunctions().getLastError(buf, sizeof(buf));
        return buf;
    }

    int ScriptEngine::getExceptionCount() const
    {
        if (!initialized || !host.getFunctions().getExceptionCount) return 0;
        return host.getFunctions().getExceptionCount();
    }

    void ScriptEngine::clearLastError()
    {
        if (initialized && host.getFunctions().clearLastError)
        {
            host.getFunctions().clearLastError();
        }
    }
}
