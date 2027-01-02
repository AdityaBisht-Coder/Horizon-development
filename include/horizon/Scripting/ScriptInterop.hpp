/**
 * @file ScriptInterop.hpp
 * @brief Stable C-ABI v4 native function table and compile-time layout-checked POD structs.
 */
#pragma once

#include <cstdint>

#ifdef _WIN32
#define HORIZON_SCRIPT_CALL __cdecl
#else
#define HORIZON_SCRIPT_CALL
#endif

namespace horizon
{
    /// @brief Public enumeration ScriptFieldType declared in ScriptInterop.hpp.
    enum class ScriptFieldType : std::int32_t
    {
        Float = 0,
        Int = 1,
        Bool = 2,
        String = 3,
        Vec3 = 4
    };

    /// @brief Public struct ScriptVec3 declared in ScriptInterop.hpp.
    struct ScriptVec3
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    /// @brief Public struct ScriptFieldInfo declared in ScriptInterop.hpp.
    struct ScriptFieldInfo
    {
        char name[64]{};
        std::int32_t type = 0;
    };

    // Vehicle Physics telemetry (ABI v4 — tightly packed 4-byte aligned PODs)
    /// @brief Public struct ScriptVehicleWheelTelemetry declared in ScriptInterop.hpp.
    struct ScriptVehicleWheelTelemetry
    {
        float compression = 0.0f;
        float suspensionLength = 0.32f;
        float suspensionForce = 0.0f;
        float normalLoad = 0.0f;
        float steerAngleDeg = 0.0f;
        float angularVelocity = 0.0f;
        float spinAngleDeg = 0.0f;
        float slipRatio = 0.0f;
        float slipAngleDeg = 0.0f;
        float longForce = 0.0f;
        float latForce = 0.0f;
        std::int32_t grounded = 0;
        std::int32_t isLocked = 0;
        std::int32_t absActive = 0;
        ScriptVec3 worldHubPosition{};
        ScriptVec3 contactPoint{};
        ScriptVec3 contactNormal{};
    };

    /// @brief Public struct ScriptVehicleTelemetry declared in ScriptInterop.hpp.
    struct ScriptVehicleTelemetry
    {
        ScriptVec3 position{};
        ScriptVec3 eulerDeg{};
        ScriptVec3 linearVelocity{};
        ScriptVec3 angularVelocity{};
        float speedMs = 0.0f;
        float forwardSpeedMs = 0.0f;
        float speedKmh = 0.0f;
        float engineRpm = 900.0f;
        std::int32_t currentGear = 1;
        float throttle = 0.0f;
        float brake = 0.0f;
        float steerAngleDeg = 0.0f;
        float fixedTimeStep = 1.0f / 120.0f;
        float simulationTime = 0.0f;
        float lastStepCpuMs = 0.0f;
        std::int32_t groundedWheelCount = 0;
        std::int32_t handbrake = 0;
        std::int32_t collisionOccurred = 0;
        std::int32_t autoTransmission = 1;
        ScriptVehicleWheelTelemetry wheels[4]{};
    };

    // Stable C-ABI native callback table passed from C++20 to Horizon.Runtime.dll.
    // All entity references use stable uint64_t GameObject IDs (never raw pointers).
    /// @brief Public struct HorizonNativeApi declared in ScriptInterop.hpp.
    struct HorizonNativeApi
    {
        std::uint32_t abiVersion;

        // Logging
        void (HORIZON_SCRIPT_CALL* logInfo)(const char* utf8Message);
        void (HORIZON_SCRIPT_CALL* logWarning)(const char* utf8Message);
        void (HORIZON_SCRIPT_CALL* logError)(const char* utf8Message);

        // Entity queries & lifecycle
        std::uint8_t (HORIZON_SCRIPT_CALL* entityExists)(std::uint64_t entityId);
        std::uint64_t (HORIZON_SCRIPT_CALL* findEntityByName)(const char* utf8Name);
        std::uint64_t (HORIZON_SCRIPT_CALL* findEntityByTag)(const char* utf8Tag);
        std::int32_t (HORIZON_SCRIPT_CALL* findEntitiesByTag)(
            const char* utf8Tag,
            std::uint64_t* outIds,
            std::int32_t maxCount
        );
        std::uint64_t (HORIZON_SCRIPT_CALL* createEntity)(const char* utf8Name);
        std::uint8_t (HORIZON_SCRIPT_CALL* destroyEntity)(std::uint64_t entityId);
        std::int32_t (HORIZON_SCRIPT_CALL* getEntityCount)();

        std::int32_t (HORIZON_SCRIPT_CALL* getEntityName)(
            std::uint64_t entityId, char* outUtf8, std::int32_t bufferSize
        );
        std::uint8_t (HORIZON_SCRIPT_CALL* setEntityName)(
            std::uint64_t entityId, const char* utf8Name
        );
        std::int32_t (HORIZON_SCRIPT_CALL* getEntityTag)(
            std::uint64_t entityId, char* outUtf8, std::int32_t bufferSize
        );
        std::uint8_t (HORIZON_SCRIPT_CALL* setEntityTag)(
            std::uint64_t entityId, const char* utf8Tag
        );
        std::uint8_t (HORIZON_SCRIPT_CALL* getEntityVisible)(std::uint64_t entityId);
        std::uint8_t (HORIZON_SCRIPT_CALL* setEntityVisible)(
            std::uint64_t entityId, std::uint8_t visible
        );

        // Transform
        std::uint8_t (HORIZON_SCRIPT_CALL* getPosition)(
            std::uint64_t entityId, ScriptVec3* outPos
        );
        std::uint8_t (HORIZON_SCRIPT_CALL* setPosition)(
            std::uint64_t entityId, ScriptVec3 pos
        );
        std::uint8_t (HORIZON_SCRIPT_CALL* getRotation)(
            std::uint64_t entityId, ScriptVec3* outRot
        );
        std::uint8_t (HORIZON_SCRIPT_CALL* setRotation)(
            std::uint64_t entityId, ScriptVec3 rot
        );
        std::uint8_t (HORIZON_SCRIPT_CALL* getScale)(
            std::uint64_t entityId, ScriptVec3* outScale
        );
        std::uint8_t (HORIZON_SCRIPT_CALL* setScale)(
            std::uint64_t entityId, ScriptVec3 scale
        );

        // Material
        std::uint8_t (HORIZON_SCRIPT_CALL* getMaterialColor)(
            std::uint64_t entityId, ScriptVec3* outColor
        );
        std::uint8_t (HORIZON_SCRIPT_CALL* setMaterialColor)(
            std::uint64_t entityId, ScriptVec3 color
        );

        // Physics
        std::uint8_t (HORIZON_SCRIPT_CALL* getVelocity)(
            std::uint64_t entityId, ScriptVec3* outVel
        );
        std::uint8_t (HORIZON_SCRIPT_CALL* setVelocity)(
            std::uint64_t entityId, ScriptVec3 vel
        );
        std::uint8_t (HORIZON_SCRIPT_CALL* isGrounded)(std::uint64_t entityId);

        // Input
        std::uint8_t (HORIZON_SCRIPT_CALL* getKey)(std::int32_t keyCode);
        std::uint8_t (HORIZON_SCRIPT_CALL* getKeyDown)(std::int32_t keyCode);
        std::uint8_t (HORIZON_SCRIPT_CALL* getKeyUp)(std::int32_t keyCode);

        // Time
        float (HORIZON_SCRIPT_CALL* getDeltaTime)();
        float (HORIZON_SCRIPT_CALL* getFixedDeltaTime)();
        float (HORIZON_SCRIPT_CALL* getElapsedTime)();
        std::int32_t (HORIZON_SCRIPT_CALL* getFrameCount)();

        // Audio
        std::uint8_t (HORIZON_SCRIPT_CALL* playAudio)(
            const char* utf8ClipName, float volume
        );
        std::uint8_t (HORIZON_SCRIPT_CALL* playAudioChannel)(
            const char* utf8ClipName, float volume, std::int32_t channel
        );

        // Material PBR (ABI v2)
        std::uint8_t (HORIZON_SCRIPT_CALL* getMaterialMetallic)(
            std::uint64_t entityId, float* outVal
        );
        std::uint8_t (HORIZON_SCRIPT_CALL* setMaterialMetallic)(
            std::uint64_t entityId, float val
        );
        std::uint8_t (HORIZON_SCRIPT_CALL* getMaterialRoughness)(
            std::uint64_t entityId, float* outVal
        );
        std::uint8_t (HORIZON_SCRIPT_CALL* setMaterialRoughness)(
            std::uint64_t entityId, float val
        );

        // Physics queries (ABI v2)
        std::uint8_t (HORIZON_SCRIPT_CALL* raycast)(
            ScriptVec3 origin, ScriptVec3 direction, float maxDist,
            std::uint64_t ignoreId, std::uint32_t layerMask,
            std::uint64_t* outEntityId, float* outDist, ScriptVec3* outPoint
        );

        // Camera API (ABI v3)
        std::uint8_t (HORIZON_SCRIPT_CALL* getCameraPosition)(ScriptVec3* outPos);
        std::uint8_t (HORIZON_SCRIPT_CALL* setCameraPosition)(ScriptVec3 pos);
        std::uint8_t (HORIZON_SCRIPT_CALL* getCameraRotation)(ScriptVec3* outPitchYawRoll);
        std::uint8_t (HORIZON_SCRIPT_CALL* setCameraRotation)(ScriptVec3 pitchYawRoll);
        std::uint8_t (HORIZON_SCRIPT_CALL* cameraLookAt)(ScriptVec3 target);
        float (HORIZON_SCRIPT_CALL* getCameraFov)();
        std::uint8_t (HORIZON_SCRIPT_CALL* setCameraFov)(float fovDegrees);
        std::uint8_t (HORIZON_SCRIPT_CALL* getCameraForward)(ScriptVec3* outForward);
        std::uint8_t (HORIZON_SCRIPT_CALL* getCameraRight)(ScriptVec3* outRight);
        std::int32_t (HORIZON_SCRIPT_CALL* getCameraProjectionMode)();
        std::uint8_t (HORIZON_SCRIPT_CALL* setCameraProjectionMode)(std::int32_t mode);
        float (HORIZON_SCRIPT_CALL* getCameraOrthoSize)();
        std::uint8_t (HORIZON_SCRIPT_CALL* setCameraOrthoSize)(float size);

        // Extended Input API (ABI v3)
        std::uint8_t (HORIZON_SCRIPT_CALL* getMouseButton)(std::int32_t button);
        void (HORIZON_SCRIPT_CALL* getMousePosition)(ScriptVec3* outPos);
        void (HORIZON_SCRIPT_CALL* getMouseDelta)(ScriptVec3* outDelta);
        float (HORIZON_SCRIPT_CALL* getMouseScroll)();
        float (HORIZON_SCRIPT_CALL* getAxis)(const char* utf8AxisName);

        // Extended Transform & Hierarchy API (ABI v3)
        std::uint8_t (HORIZON_SCRIPT_CALL* getWorldPosition)(std::uint64_t entityId, ScriptVec3* outPos);
        std::uint64_t (HORIZON_SCRIPT_CALL* getParent)(std::uint64_t entityId);
        std::uint8_t (HORIZON_SCRIPT_CALL* setParent)(std::uint64_t entityId, std::uint64_t parentId);
        std::uint64_t (HORIZON_SCRIPT_CALL* findChildByName)(std::uint64_t entityId, const char* utf8Name);

        // Vehicle Physics API (ABI v4 — append-only, preserves v1–v3 offsets)
        std::uint8_t (HORIZON_SCRIPT_CALL* vehicleCreate)(std::uint64_t entityId, const char* utf8ConfigPath);
        std::uint8_t (HORIZON_SCRIPT_CALL* vehicleDestroy)(std::uint64_t entityId);
        std::uint8_t (HORIZON_SCRIPT_CALL* vehicleSetInputs)(
            std::uint64_t entityId, float throttle, float brake, float steer, std::uint8_t handbrake
        );
        std::uint8_t (HORIZON_SCRIPT_CALL* vehicleReset)(
            std::uint64_t entityId, ScriptVec3 worldPos, ScriptVec3 eulerDeg
        );
        std::uint8_t (HORIZON_SCRIPT_CALL* vehicleGetTelemetry)(
            std::uint64_t entityId, ScriptVehicleTelemetry* outTelemetry
        );
        std::uint8_t (HORIZON_SCRIPT_CALL* vehicleSetAutoTransmission)(
            std::uint64_t entityId, std::uint8_t automaticMode
        );
        std::uint8_t (HORIZON_SCRIPT_CALL* vehicleSetGear)(
            std::uint64_t entityId, std::int32_t gearIndex
        );
        std::uint8_t (HORIZON_SCRIPT_CALL* vehicleSyncToTransform)(
            std::uint64_t entityId
        );
        std::uint8_t (HORIZON_SCRIPT_CALL* vehicleStep)(
            std::uint64_t entityId, float frameDt
        );
    };

    // Managed host entry points exported via [UnmanagedCallersOnly] in Horizon.Runtime.dll.
    /// @brief Public struct ManagedHostFunctions declared in ScriptInterop.hpp.
    struct ManagedHostFunctions
    {
        std::int32_t (HORIZON_SCRIPT_CALL* initialize)(const HorizonNativeApi* api) = nullptr;
        std::int32_t (HORIZON_SCRIPT_CALL* loadScriptAssembly)(const char* utf8DllPath) = nullptr;
        void (HORIZON_SCRIPT_CALL* unloadScriptAssembly)() = nullptr;
        std::int32_t (HORIZON_SCRIPT_CALL* getScriptTypeCount)() = nullptr;
        std::int32_t (HORIZON_SCRIPT_CALL* getScriptTypeName)(
            std::int32_t index, char* outUtf8, std::int32_t bufferSize
        ) = nullptr;

        std::uint64_t (HORIZON_SCRIPT_CALL* createInstance)(
            std::uint64_t entityId, const char* utf8TypeName
        ) = nullptr;
        void (HORIZON_SCRIPT_CALL* destroyInstance)(std::uint64_t instanceId) = nullptr;

        void (HORIZON_SCRIPT_CALL* invokeAwake)(std::uint64_t instanceId) = nullptr;
        void (HORIZON_SCRIPT_CALL* invokeStart)(std::uint64_t instanceId) = nullptr;
        void (HORIZON_SCRIPT_CALL* invokeUpdate)(std::uint64_t instanceId, float deltaTime) = nullptr;
        void (HORIZON_SCRIPT_CALL* invokeFixedUpdate)(std::uint64_t instanceId, float fixedDt) = nullptr;
        void (HORIZON_SCRIPT_CALL* invokeOnCollision)(
            std::uint64_t instanceId, std::uint64_t otherEntityId
        ) = nullptr;
        void (HORIZON_SCRIPT_CALL* invokeOnTrigger)(
            std::uint64_t instanceId, std::uint64_t otherEntityId
        ) = nullptr;
        void (HORIZON_SCRIPT_CALL* invokeOnDestroy)(std::uint64_t instanceId) = nullptr;

        std::int32_t (HORIZON_SCRIPT_CALL* getFieldCount)(std::uint64_t instanceId) = nullptr;
        std::int32_t (HORIZON_SCRIPT_CALL* getFieldInfo)(
            std::uint64_t instanceId, std::int32_t index, ScriptFieldInfo* outInfo
        ) = nullptr;
        std::int32_t (HORIZON_SCRIPT_CALL* getFieldFloat)(
            std::uint64_t instanceId, const char* name, float* outVal
        ) = nullptr;
        std::int32_t (HORIZON_SCRIPT_CALL* setFieldFloat)(
            std::uint64_t instanceId, const char* name, float val
        ) = nullptr;
        std::int32_t (HORIZON_SCRIPT_CALL* getFieldInt)(
            std::uint64_t instanceId, const char* name, std::int32_t* outVal
        ) = nullptr;
        std::int32_t (HORIZON_SCRIPT_CALL* setFieldInt)(
            std::uint64_t instanceId, const char* name, std::int32_t val
        ) = nullptr;
        std::int32_t (HORIZON_SCRIPT_CALL* getFieldBool)(
            std::uint64_t instanceId, const char* name, std::uint8_t* outVal
        ) = nullptr;
        std::int32_t (HORIZON_SCRIPT_CALL* setFieldBool)(
            std::uint64_t instanceId, const char* name, std::uint8_t val
        ) = nullptr;
        std::int32_t (HORIZON_SCRIPT_CALL* getFieldString)(
            std::uint64_t instanceId, const char* name, char* outUtf8, std::int32_t bufferSize
        ) = nullptr;
        std::int32_t (HORIZON_SCRIPT_CALL* setFieldString)(
            std::uint64_t instanceId, const char* name, const char* val
        ) = nullptr;
        std::int32_t (HORIZON_SCRIPT_CALL* getFieldVec3)(
            std::uint64_t instanceId, const char* name, ScriptVec3* outVal
        ) = nullptr;
        std::int32_t (HORIZON_SCRIPT_CALL* setFieldVec3)(
            std::uint64_t instanceId, const char* name, ScriptVec3 val
        ) = nullptr;

        std::int32_t (HORIZON_SCRIPT_CALL* getLastError)(
            char* outUtf8, std::int32_t bufferSize
        ) = nullptr;
        std::int32_t (HORIZON_SCRIPT_CALL* getExceptionCount)() = nullptr;
        void (HORIZON_SCRIPT_CALL* clearLastError)() = nullptr;
        std::int32_t (HORIZON_SCRIPT_CALL* getRuntimeVersion)(
            char* outUtf8, std::int32_t bufferSize
        ) = nullptr;
    };

    // Compile-time C-ABI layout guards matching managed/Horizon.Runtime/ScriptHost.cs.
    static_assert(sizeof(ScriptVec3) == 12, "ScriptVec3 must be 12 tightly packed bytes.");
    static_assert(sizeof(ScriptFieldInfo) == 68, "ScriptFieldInfo must be 64-byte UTF-8 name + int32 type.");
    static_assert(alignof(ScriptVec3) == 4, "ScriptVec3 alignment must be 4.");
    static_assert(sizeof(std::uint64_t) == 8, "Entity handles must be 64-bit.");
    static_assert(sizeof(std::uint8_t) == 1, "ABI booleans must be 1 byte.");
    static_assert(sizeof(HorizonNativeApi::abiVersion) == 4, "ABI version must be uint32.");
    static_assert(sizeof(ScriptVehicleWheelTelemetry) == 92, "ScriptVehicleWheelTelemetry must be 92 tightly packed bytes.");
    static_assert(sizeof(ScriptVehicleTelemetry) == 476, "ScriptVehicleTelemetry must be 476 tightly packed bytes.");
}
