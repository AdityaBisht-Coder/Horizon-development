#include "horizon/Scripting/ScriptEngine.hpp"

#include "horizon/Core/Logger.hpp"
#include "horizon/Core/Version.hpp"
#ifdef HORIZON_ENABLE_JOLT
#include "horizon/Physics/Jolt/JoltPhysicsBackend.hpp"
#endif

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <unordered_set>

namespace horizon
{
    ScriptEngine::ScriptCallbackContext ScriptEngine::callbackCtx{};

    struct ScriptEngine::JoltRuntimeState
    {
#ifdef HORIZON_ENABLE_JOLT
        jolt::JoltPhysicsBackend backend;
        std::unique_ptr<jolt::JoltPhysicsWorld> world;
        std::unordered_map<std::uint64_t, jolt::JoltVehicle*> vehicles;
        std::unordered_map<std::uint64_t, bool> autoTransmission;
        std::vector<jolt::JoltRigidBodyHandle> staticHandles;
        bool staticWorldPopulated = false;

        bool ensureInitialized(float fixedDt, std::string* outError)
        {
            if (!backend.isInitialized())
            {
                if (!backend.initialize({}, outError))
                {
                    return false;
                }
            }
            if (!world)
            {
                world = std::make_unique<jolt::JoltPhysicsWorld>(backend);
                if (!world->initialize(outError))
                {
                    world.reset();
                    return false;
                }
                world->setFixedTimeStep(fixedDt);
            }
            return true;
        }

        void clearStaticBodies() noexcept
        {
            if (world && world->isInitialized())
            {
                for (auto& h : staticHandles)
                {
                    if (h.isValid()) world->removeBody(h);
                }
            }
            staticHandles.clear();
            staticWorldPopulated = false;
        }

        void clearVehicles() noexcept
        {
            if (world && world->isInitialized())
            {
                for (auto& kv : vehicles)
                {
                    if (kv.second) world->destroyVehicle(kv.second);
                }
            }
            vehicles.clear();
            autoTransmission.clear();
            clearStaticBodies();
        }

        void shutdown() noexcept
        {
            clearVehicles();
            if (world)
            {
                world->shutdown();
                world.reset();
            }
            backend.shutdown();
        }
#endif
    };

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

#ifdef HORIZON_ENABLE_JOLT
        std::string toLowerAscii(std::string s)
        {
            std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
                return static_cast<char>(std::tolower(c));
            });
            return s;
        }

        bool isDescendantOfAny(const World& world, const GameObject& obj, const std::unordered_set<std::uint64_t>& roots)
        {
            std::uint64_t cur = obj.getId();
            for (int depth = 0; depth < 32 && cur != 0; ++depth)
            {
                if (roots.count(cur) > 0) return true;
                const GameObject* node = world.findObjectById(cur);
                if (!node) break;
                cur = node->getParentId();
            }
            return false;
        }
#endif
    }

    ScriptEngine::ScriptEngine() = default;

    ScriptEngine::~ScriptEngine()
    {
        shutdown();
        clearVehicles();
#ifdef HORIZON_ENABLE_JOLT
        if (joltState)
        {
            joltState->shutdown();
            joltState.reset();
        }
#endif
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

        // Camera API (ABI v3)
        api.getCameraPosition = [](ScriptVec3* outPos) -> std::uint8_t {
            if (!callbackCtx.camera || !outPos) return 0;
            const float* p = callbackCtx.camera->getPosition();
            *outPos = ScriptVec3{ p[0], p[1], p[2] };
            return 1;
        };
        api.setCameraPosition = [](ScriptVec3 pos) -> std::uint8_t {
            if (!callbackCtx.camera) return 0;
            callbackCtx.camera->setPosition(pos.x, pos.y, pos.z);
            return 1;
        };
        api.getCameraRotation = [](ScriptVec3* outRot) -> std::uint8_t {
            if (!callbackCtx.camera || !outRot) return 0;
            *outRot = ScriptVec3{ callbackCtx.camera->getPitch(), callbackCtx.camera->getYaw(), 0.0f };
            return 1;
        };
        api.setCameraRotation = [](ScriptVec3 rot) -> std::uint8_t {
            if (!callbackCtx.camera) return 0;
            callbackCtx.camera->setYawPitch(rot.y, rot.x);
            return 1;
        };
        api.cameraLookAt = [](ScriptVec3 target) -> std::uint8_t {
            if (!callbackCtx.camera) return 0;
            callbackCtx.camera->lookAt(target.x, target.y, target.z);
            return 1;
        };
        api.getCameraFov = []() -> float {
            return callbackCtx.camera ? callbackCtx.camera->getZoom() : 45.0f;
        };
        api.setCameraFov = [](float fov) -> std::uint8_t {
            if (!callbackCtx.camera) return 0;
            callbackCtx.camera->setZoom(std::clamp(fov, 15.0f, 120.0f));
            return 1;
        };
        api.getCameraForward = [](ScriptVec3* outF) -> std::uint8_t {
            if (!callbackCtx.camera || !outF) return 0;
            const float* f = callbackCtx.camera->getFront();
            *outF = ScriptVec3{ f[0], f[1], f[2] };
            return 1;
        };
        api.getCameraRight = [](ScriptVec3* outR) -> std::uint8_t {
            if (!callbackCtx.camera || !outR) return 0;
            const float* r = callbackCtx.camera->getRight();
            *outR = ScriptVec3{ r[0], r[1], r[2] };
            return 1;
        };
        api.getCameraProjectionMode = []() -> std::int32_t {
            return callbackCtx.camera ? static_cast<std::int32_t>(callbackCtx.camera->getProjectionMode()) : 0;
        };
        api.setCameraProjectionMode = [](std::int32_t mode) -> std::uint8_t {
            if (!callbackCtx.camera || (mode != 0 && mode != 1)) return 0;
            callbackCtx.camera->setProjectionMode(static_cast<ProjectionMode>(mode));
            return 1;
        };
        api.getCameraOrthoSize = []() -> float {
            return callbackCtx.camera ? callbackCtx.camera->getOrthoSize() : 10.0f;
        };
        api.setCameraOrthoSize = [](float size) -> std::uint8_t {
            if (!callbackCtx.camera) return 0;
            callbackCtx.camera->setOrthoSize(std::max(0.5f, size));
            return 1;
        };

        // Extended Input API (ABI v3)
        api.getMouseButton = [](std::int32_t button) -> std::uint8_t {
            return (callbackCtx.input && callbackCtx.input->getMouseButton(button)) ? 1 : 0;
        };
        api.getMousePosition = [](ScriptVec3* outPos) {
            if (!outPos) return;
            if (!callbackCtx.input) { *outPos = ScriptVec3{}; return; }
            *outPos = ScriptVec3{ callbackCtx.input->mouseX, callbackCtx.input->mouseY, 0.0f };
        };
        api.getMouseDelta = [](ScriptVec3* outDelta) {
            if (!outDelta) return;
            if (!callbackCtx.input) { *outDelta = ScriptVec3{}; return; }
            *outDelta = ScriptVec3{ callbackCtx.input->mouseDeltaX, callbackCtx.input->mouseDeltaY, 0.0f };
        };
        api.getMouseScroll = []() -> float {
            return callbackCtx.input ? callbackCtx.input->mouseScrollY : 0.0f;
        };
        api.getAxis = [](const char* axisName) -> float {
            return (callbackCtx.input && axisName) ? callbackCtx.input->getAxis(axisName) : 0.0f;
        };

        // Extended Transform & Hierarchy API (ABI v3)
        api.getWorldPosition = [](std::uint64_t id, ScriptVec3* outPos) -> std::uint8_t {
            if (!callbackCtx.world || !outPos || !callbackCtx.world->isEntityAlive(id)) return 0;
            const GameObject* obj = callbackCtx.world->findObjectById(id);
            if (!obj) return 0;
            const Vec3 wp = callbackCtx.world->getWorldPosition(*obj);
            *outPos = ScriptVec3{ wp.x, wp.y, wp.z };
            return 1;
        };
        api.getParent = [](std::uint64_t id) -> std::uint64_t {
            if (!callbackCtx.world || !callbackCtx.world->isEntityAlive(id)) return 0;
            const GameObject* obj = callbackCtx.world->findObjectById(id);
            return obj ? obj->getParentId() : 0;
        };
        api.setParent = [](std::uint64_t id, std::uint64_t parentId) -> std::uint8_t {
            if (!callbackCtx.world || !callbackCtx.world->isEntityAlive(id)) return 0;
            return callbackCtx.world->reparentObject(id, parentId) ? 1 : 0;
        };
        api.findChildByName = [](std::uint64_t id, const char* name) -> std::uint64_t {
            if (!callbackCtx.world || !name || !callbackCtx.world->isEntityAlive(id)) return 0;
            for (const auto& obj : callbackCtx.world->getObjects())
            {
                if (obj && obj->getParentId() == id && obj->getName() == name) return obj->getId();
            }
            return 0;
        };

        // Vehicle Physics API (ABI v4 — backend-dispatched between Horizon and Jolt without exposing Jolt types)
        api.vehicleCreate = [](std::uint64_t id, const char* cfgPath) -> std::uint8_t {
            if (!callbackCtx.engine || !callbackCtx.world || !callbackCtx.world->isEntityAlive(id)) return 0;
            VehicleConfig cfg = VehicleConfig::defaultRoadCarConfig();
            if (cfgPath && cfgPath[0] != '\0')
            {
                std::string err;
                if (!cfg.loadFromFile(cfgPath, &err))
                {
                    Logger::instance().warn(std::string("[Vehicle] Config load failed, using default: ") + err);
                    cfg = VehicleConfig::defaultRoadCarConfig();
                }
            }
            std::string createErr;
            if (!callbackCtx.engine->createVehicleForBackend(id, cfg, &createErr))
            {
                Logger::instance().error(std::string("[Vehicle] Create failed: ") + createErr);
                return 0;
            }
            if (GameObject* obj = callbackCtx.world->findObjectById(id))
            {
                callbackCtx.engine->resetVehicle(
                    id,
                    obj->getTransform().position,
                    Quat::fromEulerDeg(obj->getTransform().rotation));
            }
            return 1;
        };
        api.vehicleDestroy = [](std::uint64_t id) -> std::uint8_t {
            if (!callbackCtx.engine) return 0;
            return callbackCtx.engine->destroyVehicle(id) ? 1 : 0;
        };
        api.vehicleSetInputs = [](std::uint64_t id, float throttle, float brake, float steer, std::uint8_t hb) -> std::uint8_t {
            if (!callbackCtx.engine) return 0;
            return callbackCtx.engine->setVehicleInputs(id, VehicleInputs{ throttle, brake, steer, hb != 0 }) ? 1 : 0;
        };
        api.vehicleReset = [](std::uint64_t id, ScriptVec3 pos, ScriptVec3 rotDeg) -> std::uint8_t {
            if (!callbackCtx.engine) return 0;
            if (!callbackCtx.engine->resetVehicle(
                    id,
                    Vec3(pos.x, pos.y, pos.z),
                    Quat::fromEulerDeg(Vec3(rotDeg.x, rotDeg.y, rotDeg.z))))
            {
                return 0;
            }
            if (callbackCtx.world)
            {
                if (GameObject* obj = callbackCtx.world->findObjectById(id))
                {
                    obj->getTransform().position = Vec3(pos.x, pos.y, pos.z);
                    obj->getTransform().rotation = Vec3(rotDeg.x, rotDeg.y, rotDeg.z);
                }
            }
            return 1;
        };
        api.vehicleGetTelemetry = [](std::uint64_t id, ScriptVehicleTelemetry* outTel) -> std::uint8_t {
            if (!callbackCtx.engine || !outTel) return 0;
            VehicleTelemetry t{};
            bool autoTrans = true;
            if (!callbackCtx.engine->getVehicleTelemetry(id, t, &autoTrans)) return 0;
            const Vec3 euler = t.orientation.toEulerDeg();
            outTel->position = ScriptVec3{ t.position.x, t.position.y, t.position.z };
            outTel->eulerDeg = ScriptVec3{ euler.x, euler.y, euler.z };
            outTel->linearVelocity = ScriptVec3{ t.linearVelocity.x, t.linearVelocity.y, t.linearVelocity.z };
            outTel->angularVelocity = ScriptVec3{ t.angularVelocity.x, t.angularVelocity.y, t.angularVelocity.z };
            outTel->speedMs = t.speedMs;
            outTel->forwardSpeedMs = t.forwardSpeedMs;
            outTel->speedKmh = t.speedKmh;
            outTel->engineRpm = t.engineRpm;
            outTel->currentGear = t.currentGear;
            outTel->throttle = t.throttle;
            outTel->brake = t.brake;
            outTel->steerAngleDeg = t.steerAngleDeg;
            outTel->fixedTimeStep = t.fixedTimeStep;
            outTel->simulationTime = static_cast<float>(t.simulationTime);
            outTel->lastStepCpuMs = static_cast<float>(t.lastStepCpuMs);
            outTel->groundedWheelCount = t.groundedWheelCount;
            outTel->handbrake = t.handbrake ? 1 : 0;
            outTel->collisionOccurred = t.collisionOccurred ? 1 : 0;
            outTel->autoTransmission = autoTrans ? 1 : 0;
            for (int i = 0; i < 4; ++i)
            {
                const auto& w = t.wheels[i];
                auto& ow = outTel->wheels[i];
                ow.compression = w.compression;
                ow.suspensionLength = w.suspensionLength;
                ow.suspensionForce = w.suspensionForce;
                ow.normalLoad = w.normalLoad;
                ow.steerAngleDeg = toDegrees(w.steerAngleRad);
                ow.angularVelocity = w.angularVelocity;
                ow.spinAngleDeg = toDegrees(w.spinAngleRad);
                ow.slipRatio = w.slipRatio;
                ow.slipAngleDeg = toDegrees(w.slipAngleRad);
                ow.longForce = w.longForce;
                ow.latForce = w.latForce;
                ow.grounded = w.grounded ? 1 : 0;
                ow.isLocked = w.isLocked ? 1 : 0;
                ow.absActive = w.absActive ? 1 : 0;
                ow.worldHubPosition = ScriptVec3{ w.worldHubPosition.x, w.worldHubPosition.y, w.worldHubPosition.z };
                ow.contactPoint = ScriptVec3{ w.contactPoint.x, w.contactPoint.y, w.contactPoint.z };
                ow.contactNormal = ScriptVec3{ w.contactNormal.x, w.contactNormal.y, w.contactNormal.z };
            }
            return 1;
        };
        api.vehicleSetAutoTransmission = [](std::uint64_t id, std::uint8_t autoMode) -> std::uint8_t {
            if (!callbackCtx.engine) return 0;
            return callbackCtx.engine->setVehicleAutoTransmission(id, autoMode != 0) ? 1 : 0;
        };
        api.vehicleSetGear = [](std::uint64_t id, std::int32_t gearIdx) -> std::uint8_t {
            if (!callbackCtx.engine) return 0;
            return callbackCtx.engine->setVehicleGearIndex(id, gearIdx) ? 1 : 0;
        };
        api.vehicleSyncToTransform = [](std::uint64_t id) -> std::uint8_t {
            if (!callbackCtx.engine || !callbackCtx.world) return 0;
            return callbackCtx.engine->syncVehicleToTransform(*callbackCtx.world, id) ? 1 : 0;
        };
        api.vehicleStep = [](std::uint64_t id, float frameDt) -> std::uint8_t {
            if (!callbackCtx.engine || !callbackCtx.world) return 0;
            if (callbackCtx.engine->getPhysicsBackend() == PhysicsBackendType::Jolt)
            {
                if (!callbackCtx.engine->hasVehicle(id)) return 0;
                PhysicsWorld dummy;
                callbackCtx.engine->stepAllVehicles(*callbackCtx.world, callbackCtx.physics ? *callbackCtx.physics : dummy, frameDt);
                return 1;
            }
            if (!callbackCtx.physics) return 0;
            VehiclePhysics* vp = callbackCtx.engine->getVehicle(id);
            if (!vp) return 0;
            PhysicsWorldSurfaceQuery query(*callbackCtx.world, *callbackCtx.physics, true);
            vp->update(frameDt, query);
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
        const ScriptInputSnapshot* input,
        Camera* camera,
        PhysicsWorld* physics
    ) noexcept
    {
        callbackCtx.engine = this;
        callbackCtx.world = world;
        callbackCtx.audio = audio;
        callbackCtx.input = input;
        callbackCtx.camera = camera;
        callbackCtx.physics = physics;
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
        clearVehicles();
    }

    bool ScriptEngine::setPhysicsBackend(PhysicsBackendType backend, std::string* outError)
    {
        if (backend == PhysicsBackendType::Jolt)
        {
#ifdef HORIZON_ENABLE_JOLT
            if (activePhysicsBackend == PhysicsBackendType::Jolt && joltState && joltState->world && joltState->world->isInitialized())
            {
                lastPhysicsBackendError.clear();
                return true;
            }
            if (!joltState) joltState = std::make_unique<JoltRuntimeState>();
            std::string initErr;
            if (!joltState->ensureInitialized(currentFixedDeltaTime, &initErr))
            {
                joltState->shutdown();
                joltState.reset();
                lastPhysicsBackendError = "Jolt Physics initialization failed (active backend remains " +
                    std::string(physicsBackendToString(activePhysicsBackend)) + "): " + initErr;
                if (outError) *outError = lastPhysicsBackendError;
                Logger::instance().error(lastPhysicsBackendError);
                return false;
            }
            // Clear vehicles belonging to the previous backend to prevent double simulation or stale handles.
            vehicles.clear();
            activePhysicsBackend = PhysicsBackendType::Jolt;
            lastPhysicsBackendError.clear();
            Logger::instance().info(std::string("Physics backend switched to Jolt v") + jolt::JoltPhysicsBackend::getPinnedVersion());
            return true;
#else
            lastPhysicsBackendError = "Experimental Jolt Physics backend was not compiled in (rebuild with -DHORIZON_ENABLE_JOLT=ON). Active backend remains " +
                std::string(physicsBackendToString(activePhysicsBackend)) + ".";
            if (outError) *outError = lastPhysicsBackendError;
            Logger::instance().error(lastPhysicsBackendError);
            return false;
#endif
        }
#ifdef HORIZON_ENABLE_JOLT
        if (joltState)
        {
            joltState->shutdown();
            joltState.reset();
        }
#endif
        vehicles.clear();
        activePhysicsBackend = PhysicsBackendType::Horizon;
        lastPhysicsBackendError.clear();
        Logger::instance().info("Physics backend switched to Horizon Physics (default).");
        return true;
    }

    bool ScriptEngine::createVehicleForBackend(std::uint64_t entityId, const VehicleConfig& cfg, std::string* outError)
    {
        // Prevent duplicate creation across either backend.
        destroyVehicle(entityId);

        if (activePhysicsBackend == PhysicsBackendType::Jolt)
        {
#ifdef HORIZON_ENABLE_JOLT
            if (!joltState) joltState = std::make_unique<JoltRuntimeState>();
            if (!joltState->ensureInitialized(currentFixedDeltaTime, outError))
            {
                return false;
            }
            jolt::JoltVehicleExtraConfig extra = (cfg.name == "ValiantGT_1982_MuscleCar")
                ? jolt::JoltVehicleExtraConfig::valiantGT1982MuscleCar()
                : jolt::JoltVehicleExtraConfig{};
            extra.useRwdSportsCar = (cfg.drivetrain.layout == DrivetrainLayout::RWD);
            extra.enableAbs = cfg.brakes.enableAbs;
            extra.absSlipThreshold = cfg.brakes.absSlipThreshold;
            extra.absReleaseThreshold = cfg.brakes.absReleaseThreshold;
            extra.absMinPressure = cfg.brakes.absMinPressure;
            extra.absMinSpeedMs = cfg.brakes.absMinSpeedMs;
            extra.absPressureReleaseRate = cfg.brakes.absPressureReleaseRate;
            extra.absPressureApplyRate = cfg.brakes.absPressureApplyRate;
            extra.brakeRiseRate = cfg.brakes.brakeRiseRate;
            extra.brakeFallRate = cfg.brakes.brakeFallRate;
            extra.debugName = cfg.name.empty() ? "JoltVehicle" : cfg.name;
            jolt::JoltVehicle* jv = joltState->world->createVehicle(cfg, extra, entityId, outError);
            if (!jv)
            {
                if (outError && outError->empty()) *outError = "JoltPhysicsWorld::createVehicle returned null.";
                return false;
            }
            joltState->vehicles[entityId] = jv;
            joltState->autoTransmission[entityId] = cfg.drivetrain.automaticTransmission;
            return true;
#else
            if (outError) *outError = "Jolt Physics backend is not compiled into this build.";
            return false;
#endif
        }

        auto vp = std::make_unique<VehiclePhysics>(cfg, entityId);
        if (!sharedGuardrails.empty()) vp->setGuardrailSegments(sharedGuardrails);
        if (!sharedStaticBoxes.empty()) vp->setStaticBoxes(sharedStaticBoxes);
        vehicles[entityId] = std::move(vp);
        return true;
    }

    VehiclePhysics* ScriptEngine::createVehicle(std::uint64_t entityId, const VehicleConfig& cfg)
    {
        std::string err;
        if (activePhysicsBackend == PhysicsBackendType::Jolt)
        {
            createVehicleForBackend(entityId, cfg, &err);
            return nullptr;
        }
        if (!createVehicleForBackend(entityId, cfg, &err)) return nullptr;
        return getVehicle(entityId);
    }

    bool ScriptEngine::destroyVehicle(std::uint64_t entityId)
    {
        bool removed = (vehicles.erase(entityId) > 0);
#ifdef HORIZON_ENABLE_JOLT
        if (joltState)
        {
            auto it = joltState->vehicles.find(entityId);
            if (it != joltState->vehicles.end())
            {
                if (joltState->world && it->second)
                {
                    joltState->world->destroyVehicle(it->second);
                }
                joltState->vehicles.erase(it);
                joltState->autoTransmission.erase(entityId);
                removed = true;
            }
        }
#endif
        return removed;
    }

    bool ScriptEngine::hasVehicle(std::uint64_t entityId) const noexcept
    {
        if (vehicles.find(entityId) != vehicles.end()) return true;
#ifdef HORIZON_ENABLE_JOLT
        if (joltState && joltState->vehicles.find(entityId) != joltState->vehicles.end()) return true;
#endif
        return false;
    }

    std::size_t ScriptEngine::getActiveVehicleCount() const noexcept
    {
#ifdef HORIZON_ENABLE_JOLT
        if (activePhysicsBackend == PhysicsBackendType::Jolt)
        {
            return joltState ? joltState->vehicles.size() : 0u;
        }
#endif
        return vehicles.size();
    }

    std::vector<std::uint64_t> ScriptEngine::getVehicleEntityIds() const
    {
        std::vector<std::uint64_t> ids;
#ifdef HORIZON_ENABLE_JOLT
        if (activePhysicsBackend == PhysicsBackendType::Jolt && joltState)
        {
            ids.reserve(joltState->vehicles.size());
            for (const auto& kv : joltState->vehicles) ids.push_back(kv.first);
            std::sort(ids.begin(), ids.end());
            return ids;
        }
#endif
        ids.reserve(vehicles.size());
        for (const auto& kv : vehicles) ids.push_back(kv.first);
        std::sort(ids.begin(), ids.end());
        return ids;
    }

    bool ScriptEngine::setVehicleInputs(std::uint64_t entityId, const VehicleInputs& inputs)
    {
#ifdef HORIZON_ENABLE_JOLT
        if (activePhysicsBackend == PhysicsBackendType::Jolt)
        {
            if (!joltState) return false;
            auto it = joltState->vehicles.find(entityId);
            if (it == joltState->vehicles.end() || !it->second) return false;
            it->second->setInputs(inputs);
            return true;
        }
#endif
        VehiclePhysics* vp = getVehicle(entityId);
        if (!vp) return false;
        vp->setInputs(inputs);
        return true;
    }

    bool ScriptEngine::resetVehicle(std::uint64_t entityId, const Vec3& worldPos, const Quat& worldRot)
    {
#ifdef HORIZON_ENABLE_JOLT
        if (activePhysicsBackend == PhysicsBackendType::Jolt)
        {
            if (!joltState) return false;
            auto it = joltState->vehicles.find(entityId);
            if (it == joltState->vehicles.end() || !it->second) return false;
            it->second->reset(worldPos, worldRot);
            return true;
        }
#endif
        VehiclePhysics* vp = getVehicle(entityId);
        if (!vp) return false;
        vp->reset(worldPos, worldRot);
        return true;
    }

    bool ScriptEngine::setVehicleAutoTransmission(std::uint64_t entityId, bool autoMode)
    {
#ifdef HORIZON_ENABLE_JOLT
        if (activePhysicsBackend == PhysicsBackendType::Jolt)
        {
            if (!joltState) return false;
            auto it = joltState->vehicles.find(entityId);
            if (it == joltState->vehicles.end() || !it->second) return false;
            it->second->setAutomaticTransmission(autoMode);
            joltState->autoTransmission[entityId] = autoMode;
            return true;
        }
#endif
        VehiclePhysics* vp = getVehicle(entityId);
        if (!vp) return false;
        vp->setAutomaticTransmission(autoMode);
        return true;
    }

    bool ScriptEngine::setVehicleGearIndex(std::uint64_t entityId, int gearIdx)
    {
#ifdef HORIZON_ENABLE_JOLT
        if (activePhysicsBackend == PhysicsBackendType::Jolt)
        {
            if (!joltState) return false;
            auto it = joltState->vehicles.find(entityId);
            if (it == joltState->vehicles.end() || !it->second) return false;
            // Horizon gearIndex: 0=R, 1=N, 2=1st... -> Jolt displayGear: -1=R, 0=N, 1=1st...
            const int displayGear = (gearIdx <= 0) ? -1 : (gearIdx - 1);
            it->second->setGear(displayGear);
            return true;
        }
#endif
        VehiclePhysics* vp = getVehicle(entityId);
        if (!vp) return false;
        vp->setGearIndex(gearIdx);
        return true;
    }

    bool ScriptEngine::getVehicleTelemetry(std::uint64_t entityId, VehicleTelemetry& outTelemetry, bool* outAutoTrans) const
    {
#ifdef HORIZON_ENABLE_JOLT
        if (activePhysicsBackend == PhysicsBackendType::Jolt)
        {
            if (!joltState) return false;
            auto it = joltState->vehicles.find(entityId);
            if (it == joltState->vehicles.end() || !it->second) return false;
            outTelemetry = it->second->getTelemetry().toHorizonTelemetry();
            if (outAutoTrans)
            {
                auto ait = joltState->autoTransmission.find(entityId);
                *outAutoTrans = (ait != joltState->autoTransmission.end()) ? ait->second : true;
            }
            return true;
        }
#endif
        const VehiclePhysics* vp = getVehicle(entityId);
        if (!vp) return false;
        outTelemetry = vp->getTelemetry();
        if (outAutoTrans) *outAutoTrans = vp->isAutomaticTransmission();
        return true;
    }

    bool ScriptEngine::syncVehicleToTransform(World& world, std::uint64_t entityId) const
    {
        GameObject* obj = world.findObjectById(entityId);
        if (!obj) return false;
#ifdef HORIZON_ENABLE_JOLT
        if (activePhysicsBackend == PhysicsBackendType::Jolt)
        {
            if (!joltState) return false;
            auto it = joltState->vehicles.find(entityId);
            if (it == joltState->vehicles.end() || !it->second) return false;
            const auto t = it->second->getTelemetry();
            obj->getTransform().position = t.position;
            obj->getTransform().rotation = t.orientation.toEulerDeg();
            return true;
        }
#endif
        const VehiclePhysics* vp = getVehicle(entityId);
        if (!vp) return false;
        obj->getTransform().position = vp->getInterpolatedPosition();
        obj->getTransform().rotation = vp->getInterpolatedOrientation().toEulerDeg();
        return true;
    }

    void ScriptEngine::rebuildJoltStaticWorld(World& world)
    {
#ifdef HORIZON_ENABLE_JOLT
        if (!joltState || !joltState->world || !joltState->world->isInitialized()) return;
        joltState->clearStaticBodies();

        std::unordered_set<std::uint64_t> vehicleRoots;
        for (const auto& kv : joltState->vehicles) vehicleRoots.insert(kv.first);

        for (const auto& obj : world.getObjects())
        {
            if (!obj || !obj->getMesh()) continue;
            if (isDescendantOfAny(world, *obj, vehicleRoots)) continue;
            SurfaceMaterialType mat = SurfaceMaterialType::DryAsphalt;
            if (!classifySurfaceFromName(obj->getName(), mat)) continue;
            const auto h = jolt::JoltPhysicsAdapter::addStaticMeshFromObject(*joltState->world, world, *obj, mat);
            if (h.isValid()) joltState->staticHandles.push_back(h);
        }

        if (!sharedGuardrails.empty())
        {
            auto walls = jolt::JoltPhysicsAdapter::addGuardrailWalls(*joltState->world, sharedGuardrails, SurfaceMaterialType::DryAsphalt);
            joltState->staticHandles.insert(joltState->staticHandles.end(), walls.begin(), walls.end());
        }
        for (const auto& box : sharedStaticBoxes)
        {
            const Vec3 center = (box.box.min + box.box.max) * 0.5f;
            const Vec3 halfExt = (box.box.max - box.box.min) * 0.5f;
            if (halfExt.x > 0.01f && halfExt.y > 0.01f && halfExt.z > 0.01f)
            {
                const auto h = joltState->world->addStaticBox(center, halfExt, Quat{}, SurfaceMaterialType::DryAsphalt, box.entityId);
                if (h.isValid()) joltState->staticHandles.push_back(h);
            }
        }
        joltState->world->optimizeBroadPhase();
        joltState->staticWorldPopulated = true;
#else
        (void)world;
#endif
    }

    bool ScriptEngine::isJoltWorldPopulated() const noexcept
    {
#ifdef HORIZON_ENABLE_JOLT
        return joltState && joltState->staticWorldPopulated;
#else
        return false;
#endif
    }

    std::uint32_t ScriptEngine::addJoltStaticMesh(const std::vector<Vec3>& triangleVerts, SurfaceMaterialType surface, std::uint64_t entityId)
    {
#ifdef HORIZON_ENABLE_JOLT
        if (!joltState || !joltState->world || !joltState->world->isInitialized() || triangleVerts.size() < 3)
            return 0xFFFFFFFFu;
        const auto h = joltState->world->addStaticMesh(triangleVerts, surface, entityId);
        if (h.isValid()) joltState->staticWorldPopulated = true;
        return h.rawId;
#else
        (void)triangleVerts; (void)surface; (void)entityId;
        return 0xFFFFFFFFu;
#endif
    }

    bool ScriptEngine::removeJoltBody(std::uint32_t rawBodyId)
    {
#ifdef HORIZON_ENABLE_JOLT
        if (!joltState || !joltState->world || !joltState->world->isInitialized() || rawBodyId == 0xFFFFFFFFu)
            return false;
        jolt::JoltRigidBodyHandle h{};
        h.rawId = rawBodyId;
        return joltState->world->removeBody(h);
#else
        (void)rawBodyId;
        return false;
#endif
    }

    void ScriptEngine::optimizeJoltBroadPhase()
    {
#ifdef HORIZON_ENABLE_JOLT
        if (joltState && joltState->world && joltState->world->isInitialized())
            joltState->world->optimizeBroadPhase();
#endif
    }

    VehiclePhysics* ScriptEngine::getVehicle(std::uint64_t entityId)
    {
        auto it = vehicles.find(entityId);
        return (it != vehicles.end()) ? it->second.get() : nullptr;
    }

    const VehiclePhysics* ScriptEngine::getVehicle(std::uint64_t entityId) const
    {
        auto it = vehicles.find(entityId);
        return (it != vehicles.end()) ? it->second.get() : nullptr;
    }

    void ScriptEngine::clearVehicles() noexcept
    {
        vehicles.clear();
#ifdef HORIZON_ENABLE_JOLT
        if (joltState)
        {
            joltState->clearVehicles();
        }
#endif
    }

    void ScriptEngine::stepAllVehicles(World& world, const PhysicsWorld& physics, float fixedDt)
    {
        if (activePhysicsBackend == PhysicsBackendType::Jolt)
        {
#ifdef HORIZON_ENABLE_JOLT
            if (!joltState || !joltState->world || joltState->vehicles.empty()) return;
            if (!joltState->staticWorldPopulated)
            {
                rebuildJoltStaticWorld(world);
            }
            joltState->world->stepFixed(fixedDt);
#endif
            return;
        }
        if (vehicles.empty()) return;
        PhysicsWorldSurfaceQuery query(world, physics, true);
        std::vector<VehiclePhysics*> activeList;
        activeList.reserve(vehicles.size());
        for (auto& kv : vehicles)
        {
            if (kv.second && kv.second->getActive())
            {
                kv.second->stepFixed(fixedDt, query);
                activeList.push_back(kv.second.get());
            }
        }
        for (std::size_t i = 0; i < activeList.size(); ++i)
        {
            for (std::size_t j = i + 1; j < activeList.size(); ++j)
            {
                VehiclePhysics::resolveVehiclePairCollision(*activeList[i], *activeList[j]);
            }
        }
    }

    void ScriptEngine::syncAllVehiclesToTransforms(World& world) const
    {
#ifdef HORIZON_ENABLE_JOLT
        if (activePhysicsBackend == PhysicsBackendType::Jolt)
        {
            if (!joltState) return;
            for (const auto& kv : joltState->vehicles)
            {
                if (!kv.second) continue;
                if (GameObject* obj = world.findObjectById(kv.first))
                {
                    const auto t = kv.second->getTelemetry();
                    obj->getTransform().position = t.position;
                    obj->getTransform().rotation = t.orientation.toEulerDeg();
                }
            }
            return;
        }
#endif
        for (const auto& kv : vehicles)
        {
            if (!kv.second) continue;
            if (GameObject* obj = world.findObjectById(kv.first))
            {
                obj->getTransform().position = kv.second->getBody().getPosition();
                obj->getTransform().rotation = kv.second->getBody().getOrientation().toEulerDeg();
            }
        }
    }

    void ScriptEngine::collectAllVehicleDebugLines(std::vector<VehicleDebugLine>& outLines) const
    {
#ifdef HORIZON_ENABLE_JOLT
        if (activePhysicsBackend == PhysicsBackendType::Jolt)
        {
            if (!joltState) return;
            for (const auto& kv : joltState->vehicles)
            {
                if (kv.second) kv.second->collectDebugLines(outLines);
            }
            return;
        }
#endif
        for (const auto& kv : vehicles)
        {
            if (kv.second) kv.second->collectDebugLines(outLines);
        }
    }

    void ScriptEngine::setSharedGuardrails(std::vector<VehicleWallSegment> segments)
    {
        sharedGuardrails = std::move(segments);
        for (auto& kv : vehicles)
        {
            if (kv.second) kv.second->setGuardrailSegments(sharedGuardrails);
        }
#ifdef HORIZON_ENABLE_JOLT
        if (joltState) joltState->staticWorldPopulated = false;
#endif
    }

    void ScriptEngine::setSharedStaticBoxes(std::vector<VehicleStaticBox> boxes)
    {
        sharedStaticBoxes = std::move(boxes);
        for (auto& kv : vehicles)
        {
            if (kv.second) kv.second->setStaticBoxes(sharedStaticBoxes);
        }
#ifdef HORIZON_ENABLE_JOLT
        if (joltState) joltState->staticWorldPopulated = false;
#endif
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
