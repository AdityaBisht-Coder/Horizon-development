/**
 * @file ScriptEngine.hpp
 * @brief Managed assembly lifecycle, hot-reload, ABI v4 callbacks, and backend dispatch.
 */
#pragma once

#include "horizon/Audio/AudioEngine.hpp"
#include "horizon/Camera.hpp"
#include "horizon/Input.hpp"
#include "horizon/Physics/PhysicsBackend.hpp"
#include "horizon/Physics/PhysicsWorld.hpp"
#include "horizon/Physics/VehiclePhysics/VehiclePhysics.hpp"
#include "horizon/Scene/ScriptComponent.hpp"
#include "horizon/Scene/World.hpp"
#include "horizon/Scripting/DotNetHost.hpp"
#include "horizon/Scripting/ScriptInterop.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace horizon
{
    /// @brief Public struct ScriptInputSnapshot declared in ScriptEngine.hpp.
    struct ScriptInputSnapshot
    {
        bool keyStates[512]{};
        bool prevKeyStates[512]{};
        bool mouseButtons[8]{};
        float mouseX = 0.0f;
        float mouseY = 0.0f;
        float mouseDeltaX = 0.0f;
        float mouseDeltaY = 0.0f;
        float mouseScrollY = 0.0f;

        void setKey(int keyCode, bool pressed) noexcept
        {
            if (keyCode >= 0 && keyCode < 512)
            {
                keyStates[keyCode] = pressed;
            }
        }

        void setMouseButton(int button, bool pressed) noexcept
        {
            if (button >= 0 && button < 8) mouseButtons[button] = pressed;
        }

        void setMouseState(float x, float y, float dx, float dy, float scrollY) noexcept
        {
            mouseX = x;
            mouseY = y;
            mouseDeltaX = dx;
            mouseDeltaY = dy;
            mouseScrollY = scrollY;
        }

        void beginFrame() noexcept
        {
            for (int i = 0; i < 512; ++i) prevKeyStates[i] = keyStates[i];
            mouseDeltaX = 0.0f;
            mouseDeltaY = 0.0f;
            mouseScrollY = 0.0f;
        }

        bool getKey(int keyCode) const noexcept
        {
            return (keyCode >= 0 && keyCode < 512) ? keyStates[keyCode] : false;
        }

        bool getKeyDown(int keyCode) const noexcept
        {
            return (keyCode >= 0 && keyCode < 512) ? (keyStates[keyCode] && !prevKeyStates[keyCode]) : false;
        }

        bool getKeyUp(int keyCode) const noexcept
        {
            return (keyCode >= 0 && keyCode < 512) ? (!keyStates[keyCode] && prevKeyStates[keyCode]) : false;
        }

        bool getMouseButton(int button) const noexcept
        {
            return (button >= 0 && button < 8) ? mouseButtons[button] : false;
        }

        float getAxis(const std::string& name) const noexcept
        {
            if (name == "Horizontal")
            {
                const float pos = (getKey(68 /*D*/) || getKey(262 /*Right*/)) ? 1.0f : 0.0f;
                const float neg = (getKey(65 /*A*/) || getKey(263 /*Left*/)) ? 1.0f : 0.0f;
                return pos - neg;
            }
            if (name == "Vertical")
            {
                const float pos = (getKey(87 /*W*/) || getKey(265 /*Up*/)) ? 1.0f : 0.0f;
                const float neg = (getKey(83 /*S*/) || getKey(264 /*Down*/)) ? 1.0f : 0.0f;
                return pos - neg;
            }
            if (name == "Mouse X") return mouseDeltaX;
            if (name == "Mouse Y") return mouseDeltaY;
            if (name == "Mouse ScrollWheel") return mouseScrollY;
            return 0.0f;
        }
    };

    /// @brief Public class ScriptEngine declared in ScriptEngine.hpp.
    class ScriptEngine
    {
    public:
        ScriptEngine();
        ~ScriptEngine();

        ScriptEngine(const ScriptEngine&) = delete;
        ScriptEngine& operator=(const ScriptEngine&) = delete;

        bool initialize(
            const std::filesystem::path& runtimeConfigPath,
            const std::filesystem::path& runtimeAssemblyPath,
            std::string* errorMessage = nullptr
        );

        void shutdown();

        bool isInitialized() const noexcept;
        std::string getRuntimeVersion() const;

        // Loads (or safely reloads) a managed script assembly into a collectible ALC.
        bool loadAssembly(
            const std::filesystem::path& dllPath,
            std::string* errorMessage = nullptr
        );
        void unloadAssembly();
        bool isAssemblyLoaded() const noexcept;
        const std::filesystem::path& getLoadedAssemblyPath() const noexcept;

        // Reloads the assembly on disk while preserving all serialized fields on World entities.
        bool reloadAssembly(World& world, std::string* errorMessage = nullptr);

        // Lists all discovered GameBehaviour subclasses in the loaded assembly.
        std::vector<std::string> getAvailableScriptTypes() const;

        // Binds active engine context for native-managed interop calls.
        void bindContext(
            World* world,
            AudioEngine* audio = nullptr,
            const ScriptInputSnapshot* input = nullptr,
            Camera* camera = nullptr,
            PhysicsWorld* physics = nullptr
        ) noexcept;

        // Instantiates scripts attached to objects in World, restores serialized fields, and fires Awake/Start.
        void startScripts(World& world);

        // Destroys all live managed instances (firing OnDestroy).
        void stopScripts(World& world);

        void updateScripts(World& world, float deltaTime);
        void fixedUpdateScripts(World& world, float fixedDt);
        void dispatchPhysicsEvents(World& world, const std::vector<CollisionEvent>& events);

        // Selectable physics backend (defaults strictly to Horizon; never silently falls back).
        bool setPhysicsBackend(PhysicsBackendType backend, std::string* outError = nullptr);
        PhysicsBackendType getPhysicsBackend() const noexcept { return activePhysicsBackend; }
        const std::string& getPhysicsBackendError() const noexcept { return lastPhysicsBackendError; }

        // Vehicle Physics registry (v0.39.0 / v0.39.2 — backend-dispatched between Horizon and Jolt, stepped at 120 Hz).
        bool createVehicleForBackend(std::uint64_t entityId, const VehicleConfig& cfg, std::string* outError = nullptr);
        VehiclePhysics* createVehicle(std::uint64_t entityId, const VehicleConfig& cfg);
        bool destroyVehicle(std::uint64_t entityId);
        bool hasVehicle(std::uint64_t entityId) const noexcept;
        std::size_t getActiveVehicleCount() const noexcept;
        std::vector<std::uint64_t> getVehicleEntityIds() const;
        bool setVehicleInputs(std::uint64_t entityId, const VehicleInputs& inputs);
        bool resetVehicle(std::uint64_t entityId, const Vec3& worldPos, const Quat& worldRot);
        bool setVehicleAutoTransmission(std::uint64_t entityId, bool autoMode);
        bool setVehicleGearIndex(std::uint64_t entityId, int gearIdx);
        bool getVehicleTelemetry(std::uint64_t entityId, VehicleTelemetry& outTelemetry, bool* outAutoTrans = nullptr) const;
        bool syncVehicleToTransform(World& world, std::uint64_t entityId) const;
        void rebuildJoltStaticWorld(World& world);
        bool isJoltWorldPopulated() const noexcept;
        // Phase 8: Incremental per-chunk static collision management (never leaks Jolt headers).
        std::uint32_t addJoltStaticMesh(const std::vector<Vec3>& triangleVerts, SurfaceMaterialType surface, std::uint64_t entityId = 0);
        bool removeJoltBody(std::uint32_t rawBodyId);
        void optimizeJoltBroadPhase();
        VehiclePhysics* getVehicle(std::uint64_t entityId);
        const VehiclePhysics* getVehicle(std::uint64_t entityId) const;
        void clearVehicles() noexcept;
        void stepAllVehicles(World& world, const PhysicsWorld& physics, float frameDt);
        void syncAllVehiclesToTransforms(World& world) const;
        const std::unordered_map<std::uint64_t, std::unique_ptr<VehiclePhysics>>& getVehicles() const noexcept { return vehicles; }
        void collectAllVehicleDebugLines(std::vector<VehicleDebugLine>& outLines) const;
        void setSharedGuardrails(std::vector<VehicleWallSegment> segments);
        void setSharedStaticBoxes(std::vector<VehicleStaticBox> boxes);
        void setFixedDeltaTime(float dt) noexcept { if (dt > 1e-4f && dt <= 0.1f) currentFixedDeltaTime = dt; }

        // Syncs serialized field metadata & live values between managed instance and ScriptComponent.
        void reflectFieldsIntoComponent(ScriptComponent& component);
        void applyComponentFieldsToManaged(const ScriptComponent& component);

        std::string getLastError() const;
        int getExceptionCount() const;
        void clearLastError();

        static std::filesystem::path findManagedFile(const std::string& relativeName);

        float getDeltaTime() const noexcept { return currentDeltaTime; }
        float getFixedDeltaTime() const noexcept { return currentFixedDeltaTime; }
        float getElapsedTime() const noexcept { return elapsedTime; }
        int getFrameCount() const noexcept { return frameCount; }

    private:
        bool instantiateForObject(GameObject& obj, ScriptComponent& comp);

        DotNetHost host;
        std::filesystem::path loadedAssemblyPath;
        bool initialized = false;
        bool assemblyLoaded = false;

        float currentDeltaTime = 0.0f;
        float currentFixedDeltaTime = 1.0f / 120.0f;
        float elapsedTime = 0.0f;
        int frameCount = 0;

        PhysicsBackendType activePhysicsBackend = PhysicsBackendType::Horizon;
        std::string lastPhysicsBackendError;
        std::unordered_map<std::uint64_t, std::unique_ptr<VehiclePhysics>> vehicles;
        std::vector<VehicleWallSegment> sharedGuardrails;
        std::vector<VehicleStaticBox> sharedStaticBoxes;
        struct JoltRuntimeState;
        std::unique_ptr<JoltRuntimeState> joltState;

        struct ScriptCallbackContext
        {
            ScriptEngine* engine = nullptr;
            World* world = nullptr;
            AudioEngine* audio = nullptr;
            const ScriptInputSnapshot* input = nullptr;
            Camera* camera = nullptr;
            PhysicsWorld* physics = nullptr;
        };

        static ScriptCallbackContext callbackCtx;

        static HorizonNativeApi buildNativeApi();
    };
}
